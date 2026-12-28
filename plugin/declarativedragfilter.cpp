// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativedragfilter.h"
#include "declarativewindow.h"

#include <QGuiApplication>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QStyleHints>

DeclarativeDragFilter::DeclarativeDragFilter(QObject *parent)
    : QObject(parent)
{
}

DeclarativeDragFilter::~DeclarativeDragFilter()
{
    if (m_window)
        m_window->removeMouseFilter(this);
}

void DeclarativeDragFilter::setScreenMargin(qreal margin)
{
    if (m_screenMargin != margin) {
        m_screenMargin = margin;
        emit screenMarginChanged();
    }
}

void DeclarativeDragFilter::setOrientations(Qt::Orientations orientations)
{
    if (m_orientations != orientations) {
        m_orientations = orientations;
        emit orientationsChanged();
    }
}

void DeclarativeDragFilter::setCanceled(bool canceled)
{
    if (m_canceled != canceled) {
        m_canceled = canceled;
        emit canceledChanged();
    }
}

void DeclarativeDragFilter::begin(qreal x, qreal y)
{
    end();

    auto *item = qobject_cast<QQuickItem *>(parent());
    m_window = DeclarativeWindow::find(item);
    if (!m_window)
        return;

    m_pressPosition = m_window->mapFromItem(item, QPointF(x, y));
    m_window->addMouseFilter(this);
    if (isInScreenMargin(m_pressPosition))
        setCanceled(true);
}

void DeclarativeDragFilter::end()
{
    if (m_window) {
        m_window->removeMouseFilter(this);
        m_window = nullptr;
    }
    setCanceled(false);
}

void DeclarativeDragFilter::cancelClick()
{
    auto *item = qobject_cast<QQuickItem *>(parent());
    if (item && item->window() && item->window()->mouseGrabberItem() == item)
        item->ungrabMouse();
}

DeclarativeDragFilter *DeclarativeDragFilter::qmlAttachedProperties(QObject *obj)
{
    return new DeclarativeDragFilter(obj);
}

bool DeclarativeDragFilter::eventFilter(QObject *object, QEvent *event)
{
    auto *item = qobject_cast<QQuickItem *>(object);
    if (item && event->type() == QEvent::MouseMove) {
        if (!m_canceled && isDrag(static_cast<QMouseEvent *>(event)->windowPos()))
            setCanceled(true);
    } else if (item && event->type() == QEvent::MouseButtonRelease) {
        if (isInScreenMargin(static_cast<QMouseEvent *>(event)->windowPos()))
            setCanceled(true);
        // Without the grab the item reports a cancel in place of a click
        if (m_canceled && item->window() && item->window()->mouseGrabberItem() == item)
            item->ungrabMouse();
        end();
    }
    return false;
}

bool DeclarativeDragFilter::isInScreenMargin(const QPointF &position) const
{
    return m_window && (position.x() < m_screenMargin || position.x() > m_window->width() - m_screenMargin
                        || position.y() < m_screenMargin || position.y() > m_window->height() - m_screenMargin);
}

bool DeclarativeDragFilter::isDrag(const QPointF &position) const
{
    if (!m_window)
        return false;

    // The orientations are those of the page, the position is that of the screen.
    Qt::Orientations orientations = m_orientations;
    const int angle = DeclarativeWindow::screenAngle(m_window->orientation());
    if (angle == 90 || angle == 270) {
        if (orientations == Qt::Horizontal)
            orientations = Qt::Vertical;
        else if (orientations == Qt::Vertical)
            orientations = Qt::Horizontal;
    }

    const int distance = 2 * QGuiApplication::styleHints()->startDragDistance();
    const QPointF moved = position - m_pressPosition;
    return ((orientations & Qt::Horizontal) && qAbs(moved.x()) > distance)
            || ((orientations & Qt::Vertical) && qAbs(moved.y()) > distance);
}
