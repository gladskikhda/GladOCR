#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QProcess>
#include <QTcpServer>
#include <QTcpSocket>
#include <QtTest>

#include <algorithm>

#include "gladllm/LlamaClient.h"
#include "gladllm/RequestJournal.h"

using namespace gladllm;

#ifndef GLADLLM_MOCK_SERVER
#define GLADLLM_MOCK_SERVER "mock_llama_server"
#endif

namespace {
// An address from the TEST-NET/unused range: the TCP connect phase cannot
// complete quickly — it either hangs until the connect timeout or fails with
// unreachable. Both outcomes resolve the future, which is what these tests
// assert; the reason is irrelevant.
constexpr const char *kBlackHoleHost = "10.255.255.1";
constexpr quint16 kBlackHolePort = 81;

class QueueServer : public QObject
{
public:
    QList<QByteArray> replies;
    QList<int> statuses;

    bool start()
    {
        connect(&m_server, &QTcpServer::newConnection, this, [this]() {
            while (QTcpSocket *socket = m_server.nextPendingConnection()) {
                m_buffers.insert(socket, QByteArray());
                connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
                    m_buffers[socket].append(socket->readAll());
                    maybeRespond(socket);
                });
                connect(socket, &QTcpSocket::disconnected, socket, &QTcpSocket::deleteLater);
            }
        });
        return m_server.listen(QHostAddress::LocalHost, 0);
    }

    quint16 port() const { return m_server.serverPort(); }

private:
    void maybeRespond(QTcpSocket *socket)
    {
        const QByteArray &raw = m_buffers.value(socket);
        const int headerEnd = raw.indexOf("\r\n\r\n");
        if (headerEnd < 0)
            return;
        int contentLength = 0;
        const QList<QByteArray> lines = raw.left(headerEnd).split('\n');
        for (const QByteArray &line : lines) {
            if (line.toLower().startsWith("content-length:"))
                contentLength = line.mid(15).trimmed().toInt();
        }
        if (raw.size() < headerEnd + 4 + contentLength)
            return;
        const QByteArray body = replies.isEmpty() ? QByteArrayLiteral("{}") : replies.takeFirst();
        const int status = statuses.isEmpty() ? 200 : statuses.takeFirst();
        const QByteArray reason = status == 401 ? QByteArrayLiteral("Unauthorized") : QByteArrayLiteral("OK");
        socket->write("HTTP/1.1 " + QByteArray::number(status) + " " + reason +
                      "\r\n"
                      "Content-Type: application/json\r\n"
                      "Content-Length: " +
                      QByteArray::number(body.size()) +
                      "\r\n"
                      "Connection: close\r\n\r\n" +
                      body);
        socket->flush();
    }

    QTcpServer m_server;
    QHash<QTcpSocket *, QByteArray> m_buffers;
};
}  // namespace

class TestLlamaClient : public QObject
{
    Q_OBJECT

private slots:
    void cleanup()
    {
        if (m_mock.state() != QProcess::NotRunning) {
            m_mock.kill();
            m_mock.waitForFinished(5000);
        }
    }

    // C++-I4: a second postJson used to overwrite the connect-phase members,
    // so the first future never finished (and its watcher leaked). Both
    // overlapping requests must reach a result.
    void overlappingConnectsBothFinish()
    {
        LlamaClient client;
        const QUrl url(QStringLiteral("http://%1:%2/v1/chat/completions").arg(kBlackHoleHost).arg(kBlackHolePort));
        QFuture<HttpResponse> first = client.postJson(url, "{}", {}, {}, 4000, 4000);
        QFuture<HttpResponse> second = client.postJson(url, "{}", {}, {}, 4000, 4000);

        QTRY_VERIFY_WITH_TIMEOUT(first.isFinished(), 15000);
        QTRY_VERIFY_WITH_TIMEOUT(second.isFinished(), 15000);
        QVERIFY(!first.result().success);
        QVERIFY(!second.result().success);
        QVERIFY(!first.result().error.isEmpty());
        QVERIFY(!second.result().error.isEmpty());
    }

    void abortFinishesConnectPhase()
    {
        LlamaClient client;
        const QUrl url(QStringLiteral("http://%1:%2/v1/chat/completions").arg(kBlackHoleHost).arg(kBlackHolePort));
        QFuture<HttpResponse> future = client.postJson(url, "{}", {}, {}, 8000, 8000);
        // Some environments answer the black-hole connect instantly (no hang
        // to abort); the premise of this test is a connect still in flight.
        if (future.isFinished())
            QSKIP("the connect finished immediately — nothing to abort mid-flight");

        client.abort();
        QTRY_VERIFY_WITH_TIMEOUT(future.isFinished(), 8000);
        QVERIFY(!future.result().success);
        QCOMPARE(future.result().error, QStringLiteral("Operation canceled"));
    }

    // A 3xx is refused outright: with Qt's default policy the redirect would
    // be followed and the Bearer's fate on the next hop would not be ours.
    void redirectIsRefusedWithoutFollowing()
    {
        QVERIFY2(startMock({QStringLiteral("GLADLLM_MOCK_CHAT_REDIRECT=1")}) != 0, "the mock did not report a listening port");
        LlamaClient client;
        const QUrl url(QStringLiteral("http://127.0.0.1:%1/v1/chat/completions").arg(m_mockPort));
        QFuture<HttpResponse> future = client.postJson(url, "{}", QStringLiteral("secret-key"), {}, 5000, 15000);
        QTRY_VERIFY_WITH_TIMEOUT(future.isFinished(), 20000);
        QVERIFY(!future.result().success);
        QVERIFY(future.result().error.contains(QStringLiteral("redirect")));

        const QStringList lines = RequestJournal::instance().lines();
        QVERIFY(std::any_of(lines.cbegin(), lines.cend(), [](const QString &line) { return line.contains(QStringLiteral("HTTP 302")); }));
        QVERIFY(std::none_of(lines.cbegin(), lines.cend(), [](const QString &line) { return line.contains(QStringLiteral("/moved")) || line.contains(QStringLiteral("secret-key")); }));
    }

    // The endpoint's userinfo (user:token@host) is credentials: it reaches
    // neither the journal nor the error texts.
    void userinfoStaysOutOfJournalAndErrors()
    {
        QVERIFY2(startMock() != 0, "the mock did not report a listening port");
        RequestJournal::instance().clear();

        LlamaClient client;
        const QUrl url(QStringLiteral("http://alice:secret-pw@127.0.0.1:%1/v1/chat/completions").arg(m_mockPort));
        QFuture<HttpResponse> future = client.postJson(url, "{}", {}, {}, 5000, 15000);
        QTRY_VERIFY_WITH_TIMEOUT(future.isFinished(), 20000);
        QVERIFY2(future.result().success, qPrintable(future.result().error));

        const QStringList lines = RequestJournal::instance().lines();
        QVERIFY(std::any_of(lines.cbegin(), lines.cend(), [this](const QString &line) { return line.contains(QStringLiteral("127.0.0.1:%1").arg(m_mockPort)); }));
        QVERIFY(std::none_of(lines.cbegin(), lines.cend(), [](const QString &line) { return line.contains(QStringLiteral("alice")) || line.contains(QStringLiteral("secret-pw")); }));

        const QUrl deadUrl(QStringLiteral("http://alice:secret-pw@%1:%2/v1/chat/completions").arg(kBlackHoleHost).arg(kBlackHolePort));
        QFuture<HttpResponse> dead = client.postJson(deadUrl, "{}", {}, {}, 3000, 3000);
        QTRY_VERIFY_WITH_TIMEOUT(dead.isFinished(), 15000);
        QVERIFY(!dead.result().success);
        QVERIFY(dead.result().error.contains(QStringLiteral("10.255.255.1")));
        QVERIFY(!dead.result().error.contains(QStringLiteral("alice")));
        QVERIFY(!dead.result().error.contains(QStringLiteral("secret-pw")));

        // The 404 leg: Qt's transfer-error text embeds the request's raw URL
        // ("Error transferring <url> — server replied: …"), so the userinfo
        // must be stripped from it in the error text and the journal.
        const QUrl missingUrl(QStringLiteral("http://alice:secret-pw@127.0.0.1:%1/v1/nowhere").arg(m_mockPort));
        QFuture<HttpResponse> missing = client.postJson(missingUrl, "{}", {}, {}, 5000, 15000);
        QTRY_VERIFY_WITH_TIMEOUT(missing.isFinished(), 20000);
        QVERIFY(!missing.result().success);
        QVERIFY2(missing.result().error.contains(QStringLiteral("127.0.0.1:%1").arg(m_mockPort)), qPrintable(missing.result().error));
        QVERIFY2(!missing.result().error.contains(QStringLiteral("alice")), qPrintable(missing.result().error));
        QVERIFY2(!missing.result().error.contains(QStringLiteral("secret-pw")), qPrintable(missing.result().error));

        const QStringList journalLines = RequestJournal::instance().lines();
        QVERIFY(std::none_of(journalLines.cbegin(), journalLines.cend(), [](const QString &line) { return line.contains(QStringLiteral("alice")) || line.contains(QStringLiteral("secret-pw")); }));
    }

    void hugeResponseIsCapped()
    {
        QVERIFY2(startMock({QStringLiteral("GLADLLM_MOCK_CHAT_HUGE_BODY=70")}) != 0, "the mock did not report a listening port");
        LlamaClient client;
        const QUrl url(QStringLiteral("http://127.0.0.1:%1/v1/chat/completions").arg(m_mockPort));
        QFuture<HttpResponse> future = client.postJson(url, "{}", {}, {}, 5000, 60000);
        QTRY_VERIFY_WITH_TIMEOUT(future.isFinished(), 90000);
        QVERIFY(!future.result().success);
        QVERIFY(future.result().error.contains(QStringLiteral("64 MB")));
    }

    void journalRecordsTheRequestAndTheReply()
    {
        QueueServer server;
        server.replies << QByteArrayLiteral("{\"choices\":[{\"message\":{\"content\":\"OK\"}}]}");
        QVERIFY(server.start());
        RequestJournal::instance().clear();

        LlamaClient client;
        const QUrl url = LlamaClient::endpointUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.port()));
        const QFuture<HttpResponse> future = client.postJson(url, QByteArrayLiteral("{\"model\":\"m\"}"), QStringLiteral("s3cret"), QStringLiteral("m"), 5000, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(future.isFinished(), 10000);
        QVERIFY(future.result().success);
        QCOMPARE(RequestJournal::instance().count(), 1);

        const QString trace = RequestJournal::instance().lines().join(QLatin1Char('\n'));
        QVERIFY(trace.contains(QStringLiteral("POST http://127.0.0.1:%1/v1/chat/completions").arg(server.port())));
        QVERIFY(trace.contains(QStringLiteral("model m")));
        QVERIFY(trace.contains(QStringLiteral("HTTP 200")));
        QVERIFY(trace.contains(QStringLiteral("reply: OK")));
        QVERIFY(!trace.contains(QStringLiteral("s3cret")));
    }

    void aRefusedRequestIsExplainedByTheApp()
    {
        QueueServer server;
        server.statuses << 401;
        server.replies << QByteArrayLiteral("{\"error\":{\"message\":\"API key required\"}}");
        QVERIFY(server.start());

        LlamaClient client;
        const QUrl url = LlamaClient::endpointUrl(QStringLiteral("http://127.0.0.1:%1").arg(server.port()));
        const QFuture<HttpResponse> future = client.postJson(url, QByteArrayLiteral("{\"model\":\"m\"}"), QString(), QStringLiteral("m"), 5000, 5000);
        QTRY_VERIFY_WITH_TIMEOUT(future.isFinished(), 10000);
        const HttpResponse response = future.result();
        QVERIFY(!response.success);
        QVERIFY2(response.error.contains(QStringLiteral("401")), qPrintable(response.error));
        QVERIFY2(response.error.contains(QStringLiteral("API key")), qPrintable(response.error));
        QVERIFY2(response.error.contains(QStringLiteral("API key required")), qPrintable(response.error));
    }

private:
    // Spawns the mock with extra KEY=VALUE environment entries and returns
    // the port it bound (0 on failure, with its stderr in m_mockStderr).
    int startMock(const QStringList &extraEnv = {})
    {
        m_mockStderr.clear();
        m_mockPort = 0;
        QProcessEnvironment environment = QProcessEnvironment::systemEnvironment();
        for (const QString &entry : extraEnv) {
            const int eq = entry.indexOf(QLatin1Char('='));
            environment.insert(entry.left(eq), entry.mid(eq + 1));
        }
        m_mock.setProcessEnvironment(environment);
        m_mock.start(QString::fromUtf8(GLADLLM_MOCK_SERVER), {QStringLiteral("--port"), QStringLiteral("0")});
        if (!m_mock.waitForStarted())
            return 0;
        const QByteArray listening = QByteArrayLiteral("llama server listening on http://127.0.0.1:");
        QElapsedTimer timer;
        timer.start();
        while (!m_mockStderr.contains(listening) && timer.elapsed() < 10000) {
            m_mockStderr += m_mock.readAllStandardError();
            m_mock.waitForReadyRead(100);
        }
        const int from = m_mockStderr.indexOf(listening);
        if (from < 0)
            return 0;
        const int begin = from + listening.size();
        const int end = m_mockStderr.indexOf('\n', begin);
        m_mockPort = m_mockStderr.mid(begin, end - begin).trimmed().toInt();
        return m_mockPort;
    }

    QProcess m_mock;
    QByteArray m_mockStderr;
    int m_mockPort = 0;
};

QTEST_MAIN(TestLlamaClient)
#include "test_llama_client.moc"
