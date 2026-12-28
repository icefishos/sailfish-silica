// SPDX-License-Identifier: LGPL-2.1-only

#include "horizontalautoscroll.h"

#include <QQmlInfo>

HorizontalAutoScroll *HorizontalAutoScroll::qmlAttachedProperties(QObject *object)
{
    if (auto *item = qobject_cast<QQuickItem *>(object))
        return new HorizontalAutoScroll(item);
    qmlInfo(object) << "HorizontalAutoScroll is for items";
    return nullptr;
}

void HorizontalAutoScroll::setLeftMargin(qreal margin)
{
    if (m_marginBefore != margin) {
        m_marginBefore = margin;
        emit leftMarginChanged();
    }
}

void HorizontalAutoScroll::setRightMargin(qreal margin)
{
    if (m_marginAfter != margin) {
        m_marginAfter = margin;
        emit rightMarginChanged();
    }
}
