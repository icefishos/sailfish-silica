// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativetouchblocker.h"

DeclarativeTouchBlocker::DeclarativeTouchBlocker(QQuickItem *parent)
    : QQuickItem(parent)
{
    setAcceptedMouseButtons(Qt::AllButtons);
    setAcceptTouchEvents(true);
}

void DeclarativeTouchBlocker::setTarget(QQuickItem *target)
{
    if (m_target == target)
        return;

    if (m_target)
        m_target->removeEventFilter(this);
    m_target = target;
    if (m_target)
        m_target->installEventFilter(this);
    emit targetChanged();
}

bool DeclarativeTouchBlocker::eventFilter(QObject *object, QEvent *event)
{
    if (object == m_target) {
        switch (event->type()) {
        case QEvent::MouseButtonPress:
        case QEvent::MouseButtonRelease:
        case QEvent::MouseMove:
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd:
            return true;
        default:
            break;
        }
    }
    return QQuickItem::eventFilter(object, event);
}
