// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativepreedittext.h"

#include <QGuiApplication>
#include <QInputMethod>
#include <QQmlInfo>
#include <QQuickItem>

DeclarativePreeditText::DeclarativePreeditText(QObject *parent)
    : QObject(parent)
{
}

void DeclarativePreeditText::classBegin()
{
    m_editor = qobject_cast<QQuickItem *>(parent());
    if (m_editor) {
        connect(m_editor, SIGNAL(textChanged()), this, SIGNAL(textChanged()));
        connect(m_editor, SIGNAL(preeditTextChanged()), this, SIGNAL(textChanged()));
    }
}

QString DeclarativePreeditText::text() const
{
    if (!m_editor)
        return QString();
    QString text = m_editor->property("text").toString();
    if (m_editor->property("inputMethodComposing").toBool()) {
        text.insert(m_editor->property("cursorPosition").toInt(),
                    m_editor->property("preeditText").toString());
    }
    return text;
}

void DeclarativePreeditText::setText(const QString &text)
{
    if (!m_editor) {
        qmlInfo(this) << "there is no editor to set the text of";
    } else if (this->text() != text) {
        QGuiApplication::inputMethod()->commit();
        m_editor->setProperty("text", text);
    }
}
