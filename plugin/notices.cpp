// SPDX-License-Identifier: LGPL-2.1-only

#include "notices.h"

#include <QCoreApplication>
#include <QTimerEvent>

static Notices *s_instance = nullptr;

Notices::Notices(QObject *parent)
    : QObject(parent)
{
    s_instance = this;
}

Notices *Notices::instance()
{
    if (!s_instance)
        s_instance = new Notices(QCoreApplication::instance());
    return s_instance;
}

void Notices::show(const QString &text, int duration, int anchor, qreal horizontalOffset, qreal verticalOffset)
{
    m_currentNotice.text = text;
    m_currentNotice.duration = duration;
    m_currentNotice.anchor = anchor;
    m_currentNotice.horizontalOffset = horizontalOffset;
    m_currentNotice.verticalOffset = verticalOffset;
    m_timer.start(duration, this);
    emit currentNoticeChanged();
}

void Notices::_dismissCurrent()
{
    m_timer.stop();
    m_currentNotice = NoticeData();
    emit currentNoticeChanged();
}

void Notices::timerEvent(QTimerEvent *event)
{
    if (event->timerId() == m_timer.timerId())
        _dismissCurrent();
    else
        QObject::timerEvent(event);
}
