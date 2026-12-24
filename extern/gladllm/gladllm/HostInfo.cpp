#include "gladllm/HostInfo.h"

#include <QMutex>
#include <QMutexLocker>

namespace gladllm {

namespace {

struct HostState {
    QMutex mutex;
    QString applicationName;
    QString managedAlias;
};

HostState &hostState()
{
    static HostState state;
    return state;
}

}  // namespace

void setApplicationName(const QString &name)
{
    HostState &state = hostState();
    const QMutexLocker locker(&state.mutex);
    state.applicationName = name;
}

QString applicationName()
{
    HostState &state = hostState();
    const QMutexLocker locker(&state.mutex);
    return state.applicationName;
}

void setManagedAlias(const QString &alias)
{
    HostState &state = hostState();
    const QMutexLocker locker(&state.mutex);
    state.managedAlias = alias;
}

QString managedAlias()
{
    HostState &state = hostState();
    const QMutexLocker locker(&state.mutex);
    return state.managedAlias.isEmpty() ? QStringLiteral("local") : state.managedAlias;
}

}  // namespace gladllm
