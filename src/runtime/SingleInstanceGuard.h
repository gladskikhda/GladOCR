#pragma once

#include <QLockFile>
#include <QObject>
#include <QString>

namespace gladocr {

class SingleInstanceGuard : public QObject
{
    Q_OBJECT

public:
    explicit SingleInstanceGuard(QString lockFilePath, QObject *parent = nullptr);

    bool tryAcquire(QString &errorMessage);
    void release();

private:
    QLockFile m_lockFile;
    bool m_holdsLock = false;
};

}  // namespace gladocr