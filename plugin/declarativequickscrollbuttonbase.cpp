// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativequickscrollbuttonbase.h"

#include <QGuiApplication>
#include <QMouseEvent>
#include <QStyleHints>
#include <QTouchEvent>

DeclarativeQuickScrollButtonBase::DeclarativeQuickScrollButtonBase(QQuickItem *parent)
    : Silica::Control(parent)
{
    connect(this, &QQuickItem::enabledChanged, this, &DeclarativeQuickScrollButtonBase::updateEnabled);
}

DeclarativeQuickScrollButtonBase::~DeclarativeQuickScrollButtonBase()
{
    if (m_flickable)
        m_flickable->removeEventFilter(this);
    if (m_window)
        m_window->removeEventFilter(this);
}

void DeclarativeQuickScrollButtonBase::setFlickable(QQuickItem *flickable)
{
    if (m_flickable == flickable)
        return;
    if (m_flickable) {
        disconnect(m_flickable, &QQuickItem::windowChanged, this, &DeclarativeQuickScrollButtonBase::updateWindow);
        m_flickable->removeEventFilter(this);
    }
    m_flickable = flickable;
    updateWindow();
    if (m_flickable) {
        connect(m_flickable, &QQuickItem::windowChanged, this, &DeclarativeQuickScrollButtonBase::updateWindow);
        m_flickable->installEventFilter(this);
    }
    emit flickableChanged();
}

void DeclarativeQuickScrollButtonBase::updateWindow()
{
    QQuickWindow *window = m_flickable ? m_flickable->window() : nullptr;
    if (m_window != window) {
        if (m_window)
            m_window->removeEventFilter(this);
        m_window = window;
        updateEnabled();
    }
}

void DeclarativeQuickScrollButtonBase::updateEnabled()
{
    if (isEnabled()) {
        if (m_window)
            m_window->installEventFilter(this);
    } else {
        if (m_window)
            m_window->removeEventFilter(this);
        cancel();
    }
}

bool DeclarativeQuickScrollButtonBase::eventFilter(QObject *watched, QEvent *event)
{
    if (!m_tracking) {
        if (event->type() == QEvent::TouchBegin || event->type() == QEvent::TouchUpdate)
            findPress(static_cast<QTouchEvent *>(event));
        else if (event->type() == QEvent::MouseButtonPress)
            press(mapFromScene(static_cast<QMouseEvent *>(event)->windowPos()));
    } else if (watched == m_window) {
        switch (event->type()) {
        case QEvent::MouseMove:
            move(mapFromScene(static_cast<QMouseEvent *>(event)->windowPos()));
            break;
        case QEvent::MouseButtonRelease:
            release(mapFromScene(static_cast<QMouseEvent *>(event)->windowPos()));
            break;
        case QEvent::TouchBegin:
        case QEvent::TouchUpdate:
        case QEvent::TouchEnd: {
            const auto points = static_cast<QTouchEvent *>(event)->touchPoints();
            for (const QTouchEvent::TouchPoint &point : points) {
                if (point.id() != m_touchId)
                    continue;
                if (point.state() == Qt::TouchPointMoved)
                    move(mapFromScene(point.scenePos()));
                else if (point.state() == Qt::TouchPointReleased)
                    release(mapFromScene(point.scenePos()));
                break;
            }
            break;
        }
        case QEvent::TouchCancel:
        case QEvent::UngrabMouse:
            cancel();
            break;
        default:
            break;
        }
    }
    return false;
}

void DeclarativeQuickScrollButtonBase::findPress(QTouchEvent *event)
{
    const auto points = event->touchPoints();
    for (const QTouchEvent::TouchPoint &point : points) {
        const QPointF position = mapFromScene(point.scenePos());
        if (point.state() == Qt::TouchPointPressed && contains(position)) {
            m_touchId = point.id();
            press(position);
            break;
        }
    }
}

void DeclarativeQuickScrollButtonBase::press(const QPointF &position)
{
    if (m_flickable && isEnabled() && contains(position)) {
        m_pressPosition = position;
        m_tracking = true;
        setPressed(true);
    }
}

void DeclarativeQuickScrollButtonBase::move(const QPointF &position)
{
    if (qAbs(m_pressPosition.y() - position.y()) > QGuiApplication::styleHints()->startDragDistance())
        setPressed(false);
}

void DeclarativeQuickScrollButtonBase::release(const QPointF &position)
{
    if (m_pressed && m_flickable && contains(position)) {
        emit clicked();
        // What is below doesn't get a click then
        grabMouse();
    }
    cancel();
}

void DeclarativeQuickScrollButtonBase::cancel()
{
    setPressed(false);
    m_tracking = false;
    m_touchId = -1;
}

void DeclarativeQuickScrollButtonBase::setPressed(bool pressed)
{
    if (m_pressed != pressed) {
        m_pressed = pressed;
        emit pressedChanged();
    }
}
