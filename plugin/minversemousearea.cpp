// SPDX-License-Identifier: LGPL-2.1-only

#include "minversemousearea.h"
#include "declarativeconfig.h"

#include <QCoreApplication>
#include <QMouseEvent>
#include <QQuickWindow>

namespace {

// A finger that moved further than this did not click.
const qreal ClickDistance = 20;

bool isClick(const QPointF &from, const QPointF &to)
{
    const QPointF moved = to - from;
    return QPointF::dotProduct(moved, moved) <= ClickDistance * ClickDistance;
}

// The home screen's windows may accept input in only a part of their area.
bool acceptsInputAt(const QQuickItem *window, const QPointF &scenePosition)
{
    const QPointF position = window->mapFromScene(scenePosition);
    const QVariant bounds = window->property("mouseRegionBounds");
    return bounds.isValid() ? QRectF(bounds.toRect()).contains(position) : window->contains(position);
}

}

MInverseMouseArea::MInverseMouseArea(QQuickItem *parent)
    : QQuickItem(parent)
{
}

void MInverseMouseArea::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;

    if (!enabled)
        m_pressed = false;
    m_enabled = enabled;
    emit enabledChanged();
}

void MInverseMouseArea::setStealPress(bool steal)
{
    if (m_stealPress != steal) {
        m_stealPress = steal;
        emit stealPressChanged();
    }
}

void MInverseMouseArea::cancelTouch()
{
    QTouchEvent cancel(QEvent::TouchCancel);
    QCoreApplication::sendEvent(qApp, &cancel);
    if (QQuickItem *grabber = m_window ? m_window->mouseGrabberItem() : nullptr)
        grabber->ungrabMouse();
}

void MInverseMouseArea::reset()
{
    m_pressed = false;
    m_stealing = false;
    m_points.clear();
}

void MInverseMouseArea::itemChange(ItemChange change, const ItemChangeData &data)
{
    if (change == ItemSceneChange) {
        if (m_window)
            m_window->removeEventFilter(this);
        reset();
        m_window = data.window;
        if (m_window)
            m_window->installEventFilter(this);
    } else if (change == ItemVisibleHasChanged && !isVisible()) {
        reset();
    }
    QQuickItem::itemChange(change, data);
}

bool MInverseMouseArea::isOutside(const QPointF &scenePosition) const
{
    return !contains(mapFromScene(scenePosition));
}

bool MInverseMouseArea::eventFilter(QObject *, QEvent *event)
{
    if (m_sending)
        return false;

    const bool active = m_enabled && isVisible();
    switch (event->type()) {
    case QEvent::TouchBegin:
    case QEvent::TouchUpdate:
    case QEvent::TouchEnd:
        if (active)
            return handleTouch(static_cast<QTouchEvent *>(event));
        break;
    case QEvent::TouchCancel:
        if (active) {
            m_points.clear();
            m_stealing = false;
        }
        return false;
    case QEvent::MouseButtonPress: {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (!active || mouse->button() != Qt::LeftButton)
            return false;
        m_pressPosition = mouse->windowPos();
        m_pressed = isOutside(m_pressPosition);
        if (!m_pressed)
            return false;
        emit pressedOutside(m_pressPosition.x(), m_pressPosition.y());
        return m_stealPress;
    }
    case QEvent::MouseButtonRelease: {
        const auto *mouse = static_cast<QMouseEvent *>(event);
        if (active && mouse->button() == Qt::LeftButton && m_pressed && isClick(m_pressPosition, mouse->windowPos()))
            emit clickedOutside(mouse->windowPos().x(), mouse->windowPos().y());
        return false;
    }
    default:
        return false;
    }

    // Disabled while holding on to fingers: the window must not see the rest of their touch.
    auto *touch = static_cast<QTouchEvent *>(event);
    if (event->type() == QEvent::TouchEnd) {
        m_points.clear();
        m_stealing = false;
        return false;
    }
    if (!m_stealing)
        return false;
    for (const QTouchEvent::TouchPoint &point : touch->touchPoints()) {
        if (point.state() == Qt::TouchPointReleased)
            m_points.remove(point.id());
    }
    if (m_points.isEmpty())
        m_stealing = false;
    passOnOtherPoints(touch);
    return true;
}

bool MInverseMouseArea::handleTouch(QTouchEvent *event)
{
    if (event->type() == QEvent::TouchBegin)
        m_ignoring = isCoveredByWindow(event);
    if (m_ignoring) {
        if (event->type() == QEvent::TouchEnd)
            m_ignoring = false;
        return false;
    }

    bool pressed = false;
    for (const QTouchEvent::TouchPoint &point : event->touchPoints()) {
        const QPointF position = point.pos();
        if (point.state() == Qt::TouchPointPressed) {
            if (isOutside(position)) {
                m_points.insert(point.id(), position);
                emit pressedOutside(position.x(), position.y());
                pressed = true;
            }
        } else if (point.state() == Qt::TouchPointReleased && m_points.contains(point.id())) {
            if (isClick(m_points.value(point.id()), position))
                emit clickedOutside(position.x(), position.y());
            m_points.remove(point.id());
        }
    }

    const bool wasStealing = m_stealing;
    if (event->type() == QEvent::TouchEnd || m_points.isEmpty()) {
        m_stealing = false;
        m_points.clear();
    }
    if (pressed)
        m_stealing = m_stealPress;
    if (!(pressed ? m_stealing : wasStealing) || event->type() == QEvent::TouchEnd)
        return false;

    passOnOtherPoints(event);
    return true;
}

// On the home screen: whether another window is on top where the fingers are.
bool MInverseMouseArea::isCoveredByWindow(const QTouchEvent *event) const
{
    QList<QQuickItem *> windows;
    for (const QPointer<QQuickItem> &window : DeclarativeConfigApi::compositorWindows()) {
        if (window)
            windows.append(window);
    }
    const auto topmostAt = [&](const QPointF &position) {
        for (int i = windows.count() - 1; i >= 0; --i) {
            if (acceptsInputAt(windows.at(i), position))
                return i;
        }
        return -1;
    };

    for (int own = 0; own < windows.count(); ++own) {
        if (!windows.at(own)->isAncestorOf(this))
            continue;
        for (const QTouchEvent::TouchPoint &point : event->touchPoints()) {
            if (topmostAt(point.pos()) == own)
                return false;
        }
        return true;
    }
    return false;
}

void MInverseMouseArea::passOnOtherPoints(const QTouchEvent *event)
{
    QList<QTouchEvent::TouchPoint> points;
    Qt::TouchPointStates states;
    for (const QTouchEvent::TouchPoint &point : event->touchPoints()) {
        if (!m_points.contains(point.id())) {
            points.append(point);
            states |= point.state();
        }
    }
    if (points.isEmpty() || !m_window)
        return;

    const QEvent::Type type = states == Qt::TouchPointPressed ? QEvent::TouchBegin
            : states == Qt::TouchPointReleased ? QEvent::TouchEnd : QEvent::TouchUpdate;
    QTouchEvent others(type, event->device(), event->modifiers(), states, points);
    others.setWindow(m_window);
    others.setTarget(m_window);
    others.setTimestamp(event->timestamp());

    m_sending = true;
    QCoreApplication::sendEvent(m_window, &others);
    m_sending = false;
}
