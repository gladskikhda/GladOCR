#include "gladllm/KnownModels.h"

#include <QRegularExpression>

#include <algorithm>

namespace gladllm {

namespace {

constexpr int kDefaultPageTokens = 4096;
constexpr int kDefaultCropTokens = 512;

QString quantStem(const QString &fileName)
{
    QString stem = fileName.section(QLatin1Char('/'), -1);
    if (stem.endsWith(QLatin1String(".gguf"), Qt::CaseInsensitive))
        stem.chop(5);
    static const QRegularExpression kSplit(QStringLiteral(R"(-\d{3,5}-of-\d{3,5}$)"));
    stem.remove(kSplit);
    return stem;
}

QString quantInName(const QString &name)
{
    if (!name.endsWith(QLatin1String(".gguf"), Qt::CaseInsensitive))
        return QString();
    static const QRegularExpression kQuantRe(QStringLiteral("(?:^|[^A-Za-z0-9])("
                                                            "Q[3456]_K_[SML]|IQ[124][0-9]?_[A-Z_]+|Q[0-9]_[01]|Q[3456]_K|B[2-8]_0|"
                                                            "F16|BF16|FP8|TF32|F8"
                                                            ")(?:[^A-Za-z0-9]|$)"),
                                             QRegularExpression::CaseInsensitiveOption);
    QRegularExpressionMatchIterator it = kQuantRe.globalMatch(name);
    QString last;
    while (it.hasNext())
        last = it.next().captured(1);
    return last.toUpper();
}

const ModelTaskBinding *bindingFor(const ModelDescriptor &model, const QString &task)
{
    const auto it = model.tasks.constFind(task);
    return it == model.tasks.constEnd() ? nullptr : &it.value();
}

}  // namespace

void KnownModels::set(const QList<ModelDescriptor> &models)
{
    m_models = models;
    m_indexById.clear();
    m_indexById.reserve(m_models.size());
    for (int i = 0; i < m_models.size(); ++i) {
        if (!m_indexById.contains(m_models.at(i).id))
            m_indexById.insert(m_models.at(i).id, i);
    }
}

const QList<ModelDescriptor> &KnownModels::all() const
{
    return m_models;
}

const ModelDescriptor *KnownModels::find(const QString &id) const
{
    const auto it = m_indexById.constFind(id);
    return it == m_indexById.constEnd() ? nullptr : &m_models.at(it.value());
}

QString KnownModels::idForRepo(const QString &repo) const
{
    if (repo.isEmpty())
        return QString();
    for (const ModelDescriptor &model : m_models) {
        if (model.files.repo == repo)
            return model.id;
    }
    return QString();
}

QString KnownModels::quantIdForFile(const QString &repo, const QString &fileName) const
{
    if (fileName.isEmpty())
        return QString();
    if (!repo.isEmpty()) {
        const QString targetStem = quantStem(fileName);
        for (const ModelDescriptor &model : m_models) {
            if (model.files.repo != repo)
                continue;
            for (const ModelQuantization &quant : model.files.quants) {
                if (quantStem(quant.file) == targetStem)
                    return quant.id.toUpper();
            }
        }
    }
    return quantInName(fileName);
}

QString KnownModels::defaultIdForTask(const QString &task) const
{
    for (const ModelDescriptor &model : m_models) {
        const ModelTaskBinding *taskBinding = bindingFor(model, task);
        if (taskBinding && taskBinding->isDefault && !model.externalOnly)
            return model.id;
    }
    for (const ModelDescriptor &model : m_models) {
        if (!model.externalOnly && bindingFor(model, task))
            return model.id;
    }
    return QString();
}

QList<const ModelDescriptor *> KnownModels::forTask(const QString &task) const
{
    QList<const ModelDescriptor *> out;
    for (const ModelDescriptor &model : m_models) {
        if (bindingFor(model, task))
            out.append(&model);
    }
    const auto recommended = [&task](const ModelDescriptor *model) {
        const ModelTaskBinding *taskBinding = bindingFor(*model, task);
        return taskBinding && taskBinding->isDefault;
    };
    std::stable_sort(out.begin(), out.end(), [&recommended](const ModelDescriptor *a, const ModelDescriptor *b) {
        if (recommended(a) != recommended(b))
            return recommended(a);
        return a->title.compare(b->title, Qt::CaseInsensitive) < 0;
    });
    return out;
}

const ModelTaskBinding *KnownModels::binding(const QString &modelId, const QString &task) const
{
    const ModelDescriptor *model = find(modelId);
    return model ? bindingFor(*model, task) : nullptr;
}

bool KnownModels::isWholePageTask(const QString &task) const
{
    for (const ModelDescriptor &model : m_models) {
        const ModelTaskBinding *taskBinding = bindingFor(model, task);
        if (taskBinding && taskBinding->wholePage)
            return true;
    }
    return false;
}

int KnownModels::visionTokensFor(const ModelDescriptor &model, const QString &task) const
{
    const ModelTaskBinding *taskBinding = bindingFor(model, task);
    const bool page = taskBinding ? taskBinding->wholePage : isWholePageTask(task);
    int minTokens = 0;
    int maxTokens = 0;
    if (taskBinding) {
        for (const LaunchParameter &parameter : taskBinding->launch) {
            if (parameter.name == QLatin1String("image-min-tokens"))
                minTokens = int(parameter.value.toDouble());
            else if (parameter.name == QLatin1String("image-max-tokens"))
                maxTokens = int(parameter.value.toDouble());
        }
    }
    if (page) {
        if (maxTokens > 0)
            return maxTokens;
        return model.memory.visionTokens > 0 ? model.memory.visionTokens : kDefaultPageTokens;
    }
    if (minTokens > 0)
        return minTokens;
    return kDefaultCropTokens;
}

}  // namespace gladllm
