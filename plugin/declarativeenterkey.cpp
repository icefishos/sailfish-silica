// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativeenterkey.h"

#include <QKeyEvent>

#include "inputmethodextensions.h"
#include "logging.h"

namespace {

bool isEditor(QObject *object)
{
    const QByteArray type = object->metaObject()->className();
    return type.contains("TextInput") || type.contains("TextEdit");
}

// Attached to the editor itself or to a text field around it.
QQuickItem *findEditor(QObject *object)
{
    if (isEditor(object))
        return qobject_cast<QQuickItem *>(object);
    if (auto *editor = object->findChild<QQuickItem *>(QStringLiteral("textEditor")))
        return editor;
    const auto items = object->findChildren<QQuickItem *>();
    for (QQuickItem *item : items) {
        if (isEditor(item))
            return item;
    }
    qCWarning(lcSilicaCoreLog) << object << "EnterKey needs a text item";
    return qobject_cast<QQuickItem *>(object);
}

} // namespace

DeclarativeEnterKey::DeclarativeEnterKey(QObject *parent)
    : QObject(parent)
    , m_editor(findEditor(parent))
{
    updateFilter();
}

DeclarativeEnterKey *DeclarativeEnterKey::qmlAttachedProperties(QObject *obj)
{
    return new DeclarativeEnterKey(obj);
}

void DeclarativeEnterKey::updateFilter()
{
    if (!m_editor)
        return;
    if (enabled())
        m_editor->installEventFilter(this);
    else
        m_editor->removeEventFilter(this);
}

bool DeclarativeEnterKey::eventFilter(QObject *, QEvent *event)
{
    if (event->type() == QEvent::KeyRelease) {
        const int key = static_cast<QKeyEvent *>(event)->key();
        if (key == Qt::Key_Return || key == Qt::Key_Enter)
            emit clicked();
    }
    return false;
}

QUrl DeclarativeEnterKey::iconSource() const
{
    return InputMethodExtensions::value(m_editor, QStringLiteral("enterKeyIconSource")).toUrl();
}

void DeclarativeEnterKey::setIconSource(const QUrl &source)
{
    if (m_editor && this->iconSource() != source) {
        InputMethodExtensions::set(m_editor, QStringLiteral("enterKeyIconSource"), source);
        emit iconSourceChanged();
    }
}

QString DeclarativeEnterKey::text() const
{
    return InputMethodExtensions::value(m_editor, QStringLiteral("enterKeyText")).toString();
}

void DeclarativeEnterKey::setText(const QString &text)
{
    if (m_editor && this->text() != text) {
        InputMethodExtensions::set(m_editor, QStringLiteral("enterKeyText"), text);
        emit textChanged();
    }
}

bool DeclarativeEnterKey::enabled() const
{
    const QVariant value = InputMethodExtensions::value(m_editor, QStringLiteral("enterKeyEnabled"));
    return !value.isValid() || value.toBool();
}

void DeclarativeEnterKey::setEnabled(bool enabled)
{
    if (m_editor && this->enabled() != enabled) {
        InputMethodExtensions::set(m_editor, QStringLiteral("enterKeyEnabled"), enabled);
        updateFilter();
        emit enabledChanged();
    }
}

bool DeclarativeEnterKey::highlighted() const
{
    return InputMethodExtensions::value(m_editor, QStringLiteral("enterKeyHighlighted")).toBool();
}

void DeclarativeEnterKey::setHighlighted(bool highlighted)
{
    if (m_editor && this->highlighted() != highlighted) {
        InputMethodExtensions::set(m_editor, QStringLiteral("enterKeyHighlighted"), highlighted);
        emit highlightedChanged();
    }
}
