#pragma once

#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>

namespace gladllm {

class TaskRegistry
{
public:
    void registerTask(const QString &id, const QString &displayName, const QStringList &formerIds = {});
    void setDefaultTask(const QString &id);

    QStringList taskIds() const;
    QString displayName(const QString &id) const;
    bool contains(const QString &id) const;
    QString canonical(const QString &idOrFormerId) const;
    QString defaultTask() const;

private:
    struct Entry {
        QString id;
        QString displayName;
        QStringList formerIds;
    };

    QList<Entry> m_entries;
    QHash<QString, int> m_indexById;
    QHash<QString, QString> m_formerToCanonical;
    QString m_defaultTask;
};

}  // namespace gladllm
