// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_INPUTMETHODEXTENSIONS_H
#define SAILFISH_SILICA_PLUGIN_INPUTMETHODEXTENSIONS_H

#include <QGuiApplication>
#include <QInputMethod>
#include <QQuickItem>
#include <QVariantMap>

// Extra values the on-screen keyboard reads from the focused text item.
namespace InputMethodExtensions {

const char Property[] = "__inputMethodExtensions";

inline QVariant value(const QQuickItem *editor, const QString &name)
{
    return editor ? editor->property(Property).toMap().value(name) : QVariant();
}

inline void set(QQuickItem *editor, const QVariantMap &values)
{
    QVariantMap extensions = editor->property(Property).toMap();
    for (auto it = values.cbegin(); it != values.cend(); ++it)
        extensions.insert(it.key(), it.value());
    editor->setProperty(Property, extensions);
    if (editor->hasActiveFocus())
        QGuiApplication::inputMethod()->update(Qt::ImPlatformData);
}

inline void set(QQuickItem *editor, const QString &name, const QVariant &value)
{
    set(editor, QVariantMap{{name, value}});
}

} // namespace InputMethodExtensions

#endif // SAILFISH_SILICA_PLUGIN_INPUTMETHODEXTENSIONS_H
