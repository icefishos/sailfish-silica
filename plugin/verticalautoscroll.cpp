// SPDX-License-Identifier: LGPL-2.1-only

#include "verticalautoscroll.h"

#include <QQmlInfo>

VerticalAutoScroll *VerticalAutoScroll::qmlAttachedProperties(QObject *object)
{
    if (auto *item = qobject_cast<QQuickItem *>(object))
        return new VerticalAutoScroll(item);
    qmlInfo(object) << "VerticalAutoScroll is for items";
    return nullptr;
}

void VerticalAutoScroll::setTopMargin(qreal margin)
{
    if (m_marginBefore != margin) {
        m_marginBefore = margin;
        emit topMarginChanged();
    }
}

void VerticalAutoScroll::setBottomMargin(qreal margin)
{
    if (m_marginAfter != margin) {
        m_marginAfter = margin;
        emit bottomMarginChanged();
    }
}
