// SPDX-License-Identifier: LGPL-2.1-only

#include "formattingproxymodel.h"

#include <QMetaEnum>

#include "logging.h"

namespace {

template <typename Enum>
bool readEnum(const QVariant &value, int *result)
{
    bool ok = false;
    if (value.type() == QVariant::String) {
        const QByteArray name = value.toString().toLatin1();
        *result = QMetaEnum::fromType<Enum>().keyToValue(name.mid(name.lastIndexOf('.') + 1), &ok);
    } else {
        *result = value.toInt(&ok);
    }
    return ok;
}

} // namespace

FormattingProxyModel::FormattingProxyModel(QObject *parent)
    : QIdentityProxyModel(parent)
{
}

void FormattingProxyModel::setSourceModel(QAbstractItemModel *model)
{
    if (model == sourceModel())
        return;
    QIdentityProxyModel::setSourceModel(model);
    emit sourceModelChanged();
}

void FormattingProxyModel::setFormattedProperties(const QVariantList &properties)
{
    m_formattedProperties = properties;
    emit formattedPropertiesChanged();
}

// The added roles get numbers above those of the source model.
QHash<int, QByteArray> FormattingProxyModel::roleNames() const
{
    m_formattedRoles.clear();
    if (!sourceModel())
        return QHash<int, QByteArray>();

    const QHash<int, QByteArray> sourceRoles = sourceModel()->roleNames();
    QHash<int, QByteArray> roles = sourceRoles;
    int nextRole = Qt::UserRole;
    for (auto it = sourceRoles.cbegin(); it != sourceRoles.cend(); ++it)
        nextRole = qMax(nextRole, it.key() + 1);

    for (const QVariant &property : m_formattedProperties) {
        const QVariantMap map = property.toMap();
        const QByteArray name = map.value(QStringLiteral("role")).toString().toUtf8();
        const QByteArray source = map.value(QStringLiteral("source")).toString().toUtf8();
        const QString formatter = map.value(QStringLiteral("formatter")).toString();
        const QVariant parameter = map.value(QStringLiteral("parameter"));

        FormattedRole formatted;
        if (name.isEmpty()) {
            qCWarning(lcSilicaCoreLog) << "FormattingProxyModel: no role in" << map;
            continue;
        }
        formatted.sourceRole = sourceRoles.key(source, -1);
        if (formatted.sourceRole == -1) {
            qCWarning(lcSilicaCoreLog) << "FormattingProxyModel: the model has no role" << source;
            continue;
        }

        bool ok = true;
        if (formatter == QLatin1String("formatDate")) {
            formatted.formatter = FormatDate;
            ok = readEnum<DeclarativeFormatter::FormatType>(parameter, &formatted.parameter);
        } else if (formatter == QLatin1String("formatDuration")) {
            formatted.formatter = FormatDuration;
            formatted.parameter = DeclarativeFormatter::DurationAuto;
            if (parameter.isValid())
                ok = readEnum<DeclarativeFormatter::DurationType>(parameter, &formatted.parameter);
        } else if (formatter == QLatin1String("formatFileSize")) {
            formatted.formatter = FormatFileSize;
            formatted.parameter = parameter.isValid() ? parameter.toInt(&ok) : 1;
        } else if (formatter == QLatin1String("formatText")) {
            formatted.formatter = FormatText;
            if (parameter.isValid())
                ok = readEnum<DeclarativeFormatter::TextFormatType>(parameter, &formatted.parameter);
        } else {
            qCWarning(lcSilicaCoreLog) << "FormattingProxyModel: unknown formatter" << formatter;
            continue;
        }
        if (!ok) {
            qCWarning(lcSilicaCoreLog) << "FormattingProxyModel: wrong parameter" << parameter
                                       << "for" << formatter;
            continue;
        }

        formatted.role = nextRole++;
        m_formattedRoles.append(formatted);
        roles.insert(formatted.role, name);
    }
    return roles;
}

QVariant FormattingProxyModel::data(const QModelIndex &index, int role) const
{
    for (const FormattedRole &formatted : qAsConst(m_formattedRoles)) {
        if (formatted.role == role)
            return format(formatted, QIdentityProxyModel::data(index, formatted.sourceRole));
    }
    return QIdentityProxyModel::data(index, role);
}

QVariant FormattingProxyModel::format(const FormattedRole &formatted, const QVariant &value) const
{
    switch (formatted.formatter) {
    case FormatDate:
        return m_formatter.formatDate(value.toDateTime(),
                                      DeclarativeFormatter::FormatType(formatted.parameter));
    case FormatDuration:
        return m_formatter.formatDuration(value.toInt(),
                                          DeclarativeFormatter::DurationType(formatted.parameter));
    case FormatFileSize:
        return m_formatter.formatFileSize(value.toLongLong(), formatted.parameter);
    case FormatText:
        return m_formatter.formatText(value.toString(),
                                      DeclarativeFormatter::TextFormatType(formatted.parameter));
    }
    return QVariant();
}
