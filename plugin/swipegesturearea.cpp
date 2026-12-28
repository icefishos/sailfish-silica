// SPDX-License-Identifier: LGPL-2.1-only

#include "swipegesturearea.h"

#include <QGuiApplication>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QStyleHints>

SwipeGestureArea::SwipeGestureArea(QQuickItem *parent)
    : QQuickItem(parent)
    , m_thresholdX(QGuiApplication::styleHints()->startDragDistance())
    , m_thresholdY(QGuiApplication::styleHints()->startDragDistance())
{
    setFiltersChildMouseEvents(true);
    setAcceptedMouseButtons(Qt::LeftButton);
}

void SwipeGestureArea::setSwipeEnabled(bool enabled)
{
    if (m_swipeEnabled == enabled)
        return;

    m_swipeEnabled = enabled;
    emit swipeEnabledChanged();
    if (m_pressed && !m_swipeEnabled)
        endGesture();
}

void SwipeGestureArea::setThresholdX(int threshold)
{
    if (m_thresholdX != threshold) {
        m_thresholdX = threshold;
        emit thresholdXChanged();
    }
}

void SwipeGestureArea::setThresholdY(int threshold)
{
    if (m_thresholdY != threshold) {
        m_thresholdY = threshold;
        emit thresholdYChanged();
    }
}

void SwipeGestureArea::setAllowedDirections(Directions directions)
{
    if (m_allowedDirections == directions)
        return;

    m_allowedDirections = directions;
    if (m_gestureInProgress && !(m_allowedDirections & m_direction))
        endGesture();
    emit allowedDirectionsChanged();
}

void SwipeGestureArea::setForceDirections(Directions directions)
{
    if (m_forceDirections == directions)
        return;

    m_forceDirections = directions;
    if (m_gestureInProgress && otherGrabber() && !(m_forceDirections & m_direction))
        endGesture();
    emit forceDirectionsChanged();
}

QQuickItem *SwipeGestureArea::otherGrabber() const
{
    QQuickItem *grabber = window() ? window()->mouseGrabberItem() : nullptr;
    return grabber != this ? grabber : nullptr;
}

void SwipeGestureArea::endGesture()
{
    m_pressed = false;
    if (window() && window()->mouseGrabberItem() == this)
        ungrabMouse();

    m_directionKnown = false;
    if (m_gestureInProgress) {
        m_gestureInProgress = false;
        emit gestureInProgressChanged();
    }
}

void SwipeGestureArea::startTracking(const QPoint &position)
{
    m_origin = position;
    m_pressed = true;
}

void SwipeGestureArea::track(const QPoint &position)
{
    if (!m_pressed)
        return;

    const QPoint moved = position - m_origin;
    if (m_directionKnown) {
        const bool horizontal = m_direction == DirectionLeft || m_direction == DirectionRight;
        m_swipeAmount = horizontal ? moved.x() : moved.y();

        // The finger may turn back past where the swipe began.
        const bool positive = m_direction == DirectionRight || m_direction == DirectionDown;
        if (positive ? m_swipeAmount < 0 : m_swipeAmount > 0) {
            if (horizontal)
                m_direction = positive ? DirectionLeft : DirectionRight;
            else
                m_direction = positive ? DirectionUp : DirectionDown;
            emit directionChanged();
        }
        emit swipeAmountChanged();
        return;
    }

    if (qAbs(moved.x()) >= m_thresholdX)
        m_direction = moved.x() > 0 ? DirectionRight : DirectionLeft;
    else if (qAbs(moved.y()) >= m_thresholdY)
        m_direction = moved.y() > 0 ? DirectionDown : DirectionUp;
    else
        return;

    m_origin = position;
    m_directionKnown = true;
    emit directionChanged();
    if (!(m_direction & m_allowedDirections))
        return;

    if (QQuickItem *grabber = otherGrabber()) {
        if (!(m_direction & m_forceDirections)) {
            m_pressed = false;
            m_directionKnown = false;
            return;
        }
        grabber->ungrabMouse();
    }
    if (window() && window()->mouseGrabberItem() != this)
        grabMouse();

    m_swipeAmount = 0;
    emit swipeAmountChanged();
    m_gestureInProgress = true;
    emit gestureInProgressChanged();
}

void SwipeGestureArea::mousePressEvent(QMouseEvent *event)
{
    startTracking(event->pos());
}

void SwipeGestureArea::mouseMoveEvent(QMouseEvent *event)
{
    track(event->pos());
}

void SwipeGestureArea::mouseReleaseEvent(QMouseEvent *)
{
    endGesture();
}

void SwipeGestureArea::mouseUngrabEvent()
{
    endGesture();
}

bool SwipeGestureArea::childMouseEventFilter(QQuickItem *, QEvent *event)
{
    if (!m_swipeEnabled)
        return false;

    switch (event->type()) {
    case QEvent::MouseButtonPress:
        startTracking(static_cast<QMouseEvent *>(event)->pos());
        break;
    case QEvent::MouseMove:
        track(static_cast<QMouseEvent *>(event)->pos());
        break;
    case QEvent::MouseButtonRelease:
        endGesture();
        break;
    case QEvent::TouchUpdate:
        if (static_cast<QTouchEvent *>(event)->touchPoints().count() > 1)
            endGesture();
        break;
    default:
        break;
    }
    return false;
}
