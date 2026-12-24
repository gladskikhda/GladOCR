// The check of the shared server: the runtime settings ask an
// OpenAI-compatible server whether it answers, and the probe is what says so
// (the check and the status it shows).
//
// The probe talks to the mock llama-server: the loopback stand-in answers
// /v1/models, can insist on a bearer token, and can be pointed at a port
// nobody listens on.

#include <QCoreApplication>
#include <QHostAddress>
#include <QProcess>
#include <QRegularExpression>
#include <QTcpServer>
#include <QTemporaryDir>
#include <QtTest>

#include <memory>

#include "FakeRuntimeSettings.h"
#include "gladllm/ConnectionProbe.h"
#include "gladllm/SecretProvider.h"

using gladllm::ConnectionProbe;
using gladllm::SecretKind;
using gladllm::SecretStatus;
using gladllm::SecretValue;

#ifndef GLADLLM_MOCK_SERVER
#define GLADLLM_MOCK_SERVER "mock_llama_server"
#endif

class TestConnectionProbe : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void cleanupTestCase();
    void theServerAnswers();
    void theModelListIsCounted();
    void theRightKeyIsAccepted();
    void theWrongKeyIsNamed();
    void aDeadServerIsReported();
    void anEmptyAddressIsReported();
    void aRefusedSecretStopsTheRequest();

private:
    // Starts the mock server and returns the port it bound to.
    int startServer(const QStringList &extraArgs);
    void stopServer();

    std::unique_ptr<FakeRuntimeSettings> m_settings;
    std::unique_ptr<ConnectionProbe> m_probe;
    QProcess m_server;
};

void TestConnectionProbe::initTestCase()
{
    m_settings = std::make_unique<FakeRuntimeSettings>();
    m_probe = std::make_unique<ConnectionProbe>(*m_settings);
}

void TestConnectionProbe::cleanupTestCase()
{
    stopServer();
}

int TestConnectionProbe::startServer(const QStringList &extraArgs)
{
    m_server.setProcessChannelMode(QProcess::MergedChannels);
    QStringList args = {QStringLiteral("--port"), QStringLiteral("0")};
    args.append(extraArgs);
    m_server.start(QLatin1String(GLADLLM_MOCK_SERVER), args);
    if (!m_server.waitForStarted(10000))
        return 0;

    // The mock prints the port it bound to.
    int port = 0;
    QString output;
    const QRegularExpression portPattern(QStringLiteral("127\\.0\\.0\\.1:(\\d+)"));
    for (int waited = 0; waited < 100 && port == 0; ++waited) {
        // The process reads its pipe in the event loop, so the wait has to
        // pump it: a blocking sleep would leave the line in the pipe.
        m_server.waitForReadyRead(100);
        output += QString::fromUtf8(m_server.readAllStandardOutput());
        const QRegularExpressionMatch match = portPattern.match(output);
        if (match.hasMatch())
            port = match.captured(1).toInt();
    }
    return port;
}

void TestConnectionProbe::stopServer()
{
    if (m_server.state() != QProcess::NotRunning) {
        m_server.kill();
        m_server.waitForFinished(5000);
    }
}

void TestConnectionProbe::theServerAnswers()
{
    const int port = startServer({});
    QVERIFY(port > 0);

    m_probe->probe(QStringLiteral("http://127.0.0.1:%1").arg(port), QStringLiteral("test-key"));
    QTRY_VERIFY(!m_probe->running());

    QVERIFY(m_probe->ok());
    QCOMPARE(m_probe->httpStatus(), 200);
    QVERIFY(m_probe->latencyMs() >= 0);
    QVERIFY(m_probe->errorText().isEmpty());
    QVERIFY(!m_probe->running());

    stopServer();
}

void TestConnectionProbe::theModelListIsCounted()
{
    const int port = startServer({});
    QVERIFY(port > 0);

    m_probe->probe(QStringLiteral("http://127.0.0.1:%1").arg(port), QString());
    QTRY_VERIFY(!m_probe->running());

    QVERIFY(m_probe->ok());
    // The mock advertises one model.
    QCOMPARE(m_probe->modelCount(), 1);

    stopServer();
}

void TestConnectionProbe::theRightKeyIsAccepted()
{
    const int port = startServer({QStringLiteral("--api-key"), QStringLiteral("secret")});
    QVERIFY(port > 0);

    m_probe->probe(QStringLiteral("http://127.0.0.1:%1").arg(port), QStringLiteral("secret"));
    QTRY_VERIFY(!m_probe->running());

    QVERIFY(m_probe->ok());
    QCOMPARE(m_probe->httpStatus(), 200);

    stopServer();
}

// The server says the key is wrong: the answer must name that, not a bare
// "no answer".
void TestConnectionProbe::theWrongKeyIsNamed()
{
    const int port = startServer({QStringLiteral("--api-key"), QStringLiteral("secret")});
    QVERIFY(port > 0);

    m_probe->probe(QStringLiteral("http://127.0.0.1:%1").arg(port), QStringLiteral("wrong"));
    QTRY_VERIFY(!m_probe->running());

    QVERIFY(!m_probe->ok());
    QCOMPARE(m_probe->httpStatus(), 401);
    QVERIFY(m_probe->errorText().contains(QStringLiteral("key")));

    stopServer();
}

void TestConnectionProbe::aDeadServerIsReported()
{
    // A port nobody listens on: the loopback answer comes right away.
    m_probe->probe(QStringLiteral("http://127.0.0.1:9"), QString());
    QTRY_VERIFY(!m_probe->running());

    QVERIFY(!m_probe->ok());
    QVERIFY(!m_probe->errorText().isEmpty());
}

void TestConnectionProbe::anEmptyAddressIsReported()
{
    m_probe->probe(QString(), QString());
    QTRY_VERIFY(!m_probe->running());

    QVERIFY(!m_probe->ok());
    QVERIFY(!m_probe->errorText().isEmpty());
}

void TestConnectionProbe::aRefusedSecretStopsTheRequest()
{
    QTcpServer server;
    QVERIFY(server.listen(QHostAddress::LocalHost, 0));
    bool receivedConnection = false;
    connect(&server, &QTcpServer::newConnection, &server, [&receivedConnection]() { receivedConnection = true; });

    ConnectionProbe probe(*m_settings);
    probe.setSecretProvider([](SecretKind, const QString &) {
        SecretValue result;
        result.status = SecretStatus::Refused;
        result.error = QStringLiteral("Keychain denied access");
        return result;
    });

    probe.probe(QStringLiteral("http://127.0.0.1:%1").arg(server.serverPort()), QString());
    QTRY_VERIFY(!probe.running());

    QVERIFY(!probe.ok());
    QCOMPARE(probe.httpStatus(), 0);
    QCOMPARE(probe.errorText(), QStringLiteral("Keychain denied access"));
    QVERIFY(!receivedConnection);
    QVERIFY(!server.hasPendingConnections());
}

int main(int argc, char *argv[])
{
    QCoreApplication app(argc, argv);
    QCoreApplication::setOrganizationName(QStringLiteral("gladllm-tests"));
    QCoreApplication::setApplicationName(QStringLiteral("test_connection_probe"));
    TestConnectionProbe test;
    return QTest::qExec(&test, argc, argv);
}

#include "test_connection_probe.moc"
