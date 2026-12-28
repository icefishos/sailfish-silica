// SPDX-License-Identifier: LGPL-2.1-only

#include "dragdetectoritem.h"

#include <QGuiApplication>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QStyleHints>

DragDetectorItem::DragDetectorItem(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFiltersChildMouseEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
}

void DragDetectorItem::setFlickable(QQuickItem *flickable)
{
    if (m_flickable != flickable) {
        m_flickable = flickable;
        emit flickableChanged();
    }
}

void DragDetectorItem::setHorizontalDragUnused(bool unused)
{
    if (m_horizontalDragUnused != unused) {
        m_horizontalDragUnused = unused;
        emit horizontalDragUnusedChanged();
    }
}

void DragDetectorItem::setVerticalDragUnused(bool unused)
{
    if (m_verticalDragUnused != unused) {
        m_verticalDragUnused = unused;
        emit verticalDragUnusedChanged();
    }
}

void DragDetectorItem::reset()
{
    setHorizontalDragUnused(false);
    setVerticalDragUnused(false);
}

bool DragDetectorItem::childMouseEventFilter(QQuickItem *, QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseMove:
    case QEvent::MouseButtonRelease:
        handleMouse(static_cast<QMouseEvent *>(event));
        break;
    case QEvent::UngrabMouse:
        reset();
        break;
    default:
        break;
    }
    return false;
}

void DragDetectorItem::handleMouse(QMouseEvent *event)
{
    if (event->type() == QEvent::MouseButtonRelease) {
        reset();
        return;
    }

    if (!m_flickable)
        return;
    QQuickItem *grabber = window() ? window()->mouseGrabberItem() : nullptr;
    if (grabber && grabber->keepMouseGrab())
        return;

    if (event->type() == QEvent::MouseButtonPress) {
        reset();
        m_pressPosition = event->pos();
        return;
    }

    const int distance = QGuiApplication::styleHints()->startDragDistance();
    const QPointF moved = event->pos() - m_pressPosition;
    if ((moved.x() > distance && m_flickable->property("atXBeginning").toBool())
            || (moved.x() < -distance && m_flickable->property("atXEnd").toBool())) {
        setHorizontalDragUnused(true);
    }
    if ((moved.y() > distance && m_flickable->property("atYBeginning").toBool())
            || (moved.y() < -distance && m_flickable->property("atYEnd").toBool())) {
        setVerticalDragUnused(true);
    }
}
