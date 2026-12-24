#include <QtTest>

#include "gladllm/RuntimeController.h"
#include "runtime/RuntimeHost.h"

class TestRuntimeMessages : public QObject
{
    Q_OBJECT

private slots:
    void allTwelveEnglishMessagesMatchVerbatim()
    {
        using gladllm::TaskMessage;
        using gladocr::taskMessage;
        const QString path = QStringLiteral("/models/m.gguf");

        QCOMPARE(taskMessage(TaskMessage::ModelNotSelected, QStringLiteral("decision"), {}), QStringLiteral("Decision model is not selected — pick a model in Settings → Decision model"));
        QCOMPARE(taskMessage(TaskMessage::ModelFileNotFound, QStringLiteral("decision"), path),
                 QStringLiteral("Decision model file not found: /models/m.gguf — re-select the model in Settings → Decision model"));
        QCOMPARE(taskMessage(TaskMessage::SwitchingToModel, QStringLiteral("decision"), {}), QStringLiteral("Switching to the decision model…"));

        QCOMPARE(taskMessage(TaskMessage::ModelNotSelected, QStringLiteral("layout"), {}), QStringLiteral("Layout model is not selected — pick a model in Settings → Layout model"));
        QCOMPARE(taskMessage(TaskMessage::ModelFileNotFound, QStringLiteral("layout"), path),
                 QStringLiteral("Layout model file not found: /models/m.gguf — re-select the model in Settings → Layout model"));
        QCOMPARE(taskMessage(TaskMessage::SwitchingToModel, QStringLiteral("layout"), {}), QStringLiteral("Switching to the layout model…"));

        QCOMPARE(taskMessage(TaskMessage::ModelNotSelected, QStringLiteral("fix"), {}), QStringLiteral("Fix model is not selected — pick a model in Settings → Models"));
        QCOMPARE(taskMessage(TaskMessage::ModelFileNotFound, QStringLiteral("fix"), path), QStringLiteral("Fix model file not found: /models/m.gguf — re-select the model in Settings → Models"));
        QCOMPARE(taskMessage(TaskMessage::SwitchingToModel, QStringLiteral("fix"), {}), QStringLiteral("Switching to the fix model…"));

        QCOMPARE(taskMessage(TaskMessage::ModelNotSelected, QStringLiteral("blockRecognition"), {}), QStringLiteral("Block OCR model is not selected — pick a model in Settings → Block OCR model"));
        QCOMPARE(taskMessage(TaskMessage::ModelFileNotFound, QStringLiteral("blockRecognition"), path),
                 QStringLiteral("Block OCR model file not found: /models/m.gguf — re-select the model in Settings → Block OCR model"));
        QCOMPARE(taskMessage(TaskMessage::SwitchingToModel, QStringLiteral("blockRecognition"), {}), QStringLiteral("Switching to the block OCR model…"));
    }
};

QTEST_GUILESS_MAIN(TestRuntimeMessages)
#include "test_runtime_messages.moc"
