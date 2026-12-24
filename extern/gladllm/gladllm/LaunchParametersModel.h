#pragma once

#include <QAbstractListModel>
#include <QList>

#include "gladllm/LaunchProfile.h"

namespace gladllm {

class LaunchParametersModel : public QAbstractListModel
{
    Q_OBJECT

public:
    enum Roles : int {
        NameRole = Qt::UserRole + 1,
        ValueTextRole,
        KindRole,
        DescriptionRole,
    };

    explicit LaunchParametersModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    const QList<LaunchParameter> &parameters() const { return m_parameters; }
    void resetFrom(const QList<LaunchParameter> &parameters);
    bool setValue(int row, const QString &text);
    bool hasSecretLikeName() const;

private:
    QList<LaunchParameter> m_parameters;
};

}  // namespace gladllm
