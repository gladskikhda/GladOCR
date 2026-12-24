#pragma once

#include <QString>

namespace gladllm {

void setApplicationName(const QString &name);
QString applicationName();

void setManagedAlias(const QString &alias);
QString managedAlias();

}  // namespace gladllm
