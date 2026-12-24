#include "gladllm/TaskRegistry.h"

namespace gladllm {

void TaskRegistry::registerTask(const QString &id, const QString &displayName, const QStringList &formerIds)
{
    if (id.isEmpty())
        return;

    const auto existing = m_indexById.constFind(id);
    if (existing != m_indexById.constEnd()) {
        Entry &entry = m_entries[*existing];
        for (const QString &oldFormer : std::as_const(entry.formerIds))
            m_formerToCanonical.remove(oldFormer);
        entry.displayName = displayName;
        entry.formerIds = formerIds;
    } else {
        m_indexById.insert(id, m_entries.size());
        m_entries.append(Entry{id, displayName, formerIds});
    }

    for (const QString &former : formerIds) {
        if (!former.isEmpty() && former != id)
            m_formerToCanonical.insert(former, id);
    }
}

void TaskRegistry::setDefaultTask(const QString &id)
{
    m_defaultTask = id;
}

QStringList TaskRegistry::taskIds() const
{
    QStringList ids;
    ids.reserve(m_entries.size());
    for (const Entry &entry : m_entries)
        ids.append(entry.id);
    return ids;
}

QString TaskRegistry::displayName(const QString &id) const
{
    const QString key = canonical(id);
    const auto it = m_indexById.constFind(key);
    return it == m_indexById.constEnd() ? QString() : m_entries.at(*it).displayName;
}

bool TaskRegistry::contains(const QString &id) const
{
    return m_indexById.contains(id);
}

QString TaskRegistry::canonical(const QString &idOrFormerId) const
{
    if (m_indexById.contains(idOrFormerId))
        return idOrFormerId;
    return m_formerToCanonical.value(idOrFormerId);
}

QString TaskRegistry::defaultTask() const
{
    if (!m_defaultTask.isEmpty())
        return m_defaultTask;
    return m_entries.isEmpty() ? QString() : m_entries.first().id;
}

}  // namespace gladllm
