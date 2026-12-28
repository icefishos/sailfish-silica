// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativeclipboard.h"

#include <QClipboard>
#include <QGuiApplication>

DeclarativeClipboard::DeclarativeClipboard(QObject *parent)
    : QObject(parent)
{
    connect(QGuiApplication::clipboard(), &QClipboard::dataChanged, this, &DeclarativeClipboard::onDataChanged);
}

QString DeclarativeClipboard::text() const
{
    return QGuiApplication::clipboard()->text();
}

void DeclarativeClipboard::setText(const QString &text)
{
    if (text.isEmpty())
        QGuiApplication::clipboard()->clear();
    else
        QGuiApplication::clipboard()->setText(text);
}

bool DeclarativeClipboard::hasText() const
{
    return !text().isEmpty();
}

// Read only when asked, the content can come from another process.
void DeclarativeClipboard::onDataChanged()
{
    emit textChanged();
    emit hasTextChanged();
}
