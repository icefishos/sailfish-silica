// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_FORMATTINGPROXYMODEL_H
#define SAILFISH_SILICA_PLUGIN_FORMATTINGPROXYMODEL_H

#include <QHash>
#include <QIdentityProxyModel>
#include <QVariantList>
#include <QVector>

#include "declarativeformatter.h"

// Adds roles to a model that hold the text Format makes from other roles.
class FormattingProxyModel : public QIdentityProxyModel
{
    Q_OBJECT
    Q_PROPERTY(QAbstractItemModel* sourceModel READ sourceModel WRITE setSourceModel NOTIFY sourceModelChanged)
    Q_PROPERTY(QVariantList formattedProperties READ formattedProperties WRITE setFormattedProperties NOTIFY formattedPropertiesChanged)

public:
    explicit FormattingProxyModel(QObject *parent = nullptr);

    void setSourceModel(QAbstractItemModel *model) override;

    QVariantList formattedProperties() const { return m_formattedProperties; }
    void setFormattedProperties(const QVariantList &properties);

    QHash<int, QByteArray> roleNames() const override;
    QVariant data(const QModelIndex &index, int role = Qt::DisplayRole) const override;

Q_SIGNALS:
    void sourceModelChanged();
    void formattedPropertiesChanged();

private:
    enum Formatter {
        FormatDate,
        FormatDuration,
        FormatFileSize,
        FormatText
    };
    struct FormattedRole {
        int role;
        int sourceRole;
        Formatter formatter;
        int parameter;
    };

    QVariant format(const FormattedRole &formatted, const QVariant &value) const;

    QVariantList m_formattedProperties;
    mutable QVector<FormattedRole> m_formattedRoles;
    mutable DeclarativeFormatter m_formatter;
};

#endif // SAILFISH_SILICA_PLUGIN_FORMATTINGPROXYMODEL_H
