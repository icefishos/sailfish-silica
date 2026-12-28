// SPDX-License-Identifier: LGPL-2.1-only

#include "autoscroll.h"

#include <private/qquickflickable_p.h>
#include <private/qquickitem_p.h>

#include "autoscrollcontroller.h"
#include "horizontalautoscroll.h"
#include "verticalautoscroll.h"

static const QQuickItemPrivate::ChangeTypes ItemChanges = QQuickItemPrivate::Geometry
        | QQuickItemPrivate::Visibility | QQuickItemPrivate::Parent | QQuickItemPrivate::Destroyed;

AutoScroll::AutoScroll(QQuickItem *item, Qt::Orientation orientation)
    : QObject(item)
    , m_item(item)
    , m_orientation(orientation)
{
    QQuickItemPrivate::get(item)->addItemChangeListener(this, ItemChanges);
    connect(item, &QQuickItem::windowChanged, this, [this](QQuickWindow *window) {
        updateController(window != nullptr);
    });
}

AutoScroll::~AutoScroll()
{
    if (m_item)
        QQuickItemPrivate::get(m_item)->removeItemChangeListener(this, ItemChanges);
    m_keepVisible = false;
    m_hasCursor = false;
    updateController(false);
}

void AutoScroll::setKeepVisible(bool keepVisible)
{
    if (m_keepVisible != keepVisible) {
        m_keepVisible = keepVisible;
        updateController(true);
        emit keepVisibleChanged();
    }
}

void AutoScroll::setRestorePosition(bool restorePosition)
{
    if (m_restorePosition != restorePosition) {
        m_restorePosition = restorePosition;
        emit restorePositionChanged();
    }
}

void AutoScroll::setModal(bool modal)
{
    if (m_modal != modal) {
        m_modal = modal;
        if (AutoScrollController *controller = this->controller())
            controller->scheduleModalUpdate();
        emit modalChanged();
    }
}

void AutoScroll::setAnimated(bool animated)
{
    if (m_animated != animated) {
        m_animated = animated;
        emit animatedChanged();
    }
}

void AutoScroll::setCursorRectangle(const QRectF &rectangle)
{
    const bool hadCursor = m_hasCursor;
    m_hasCursor = true;
    if (!hadCursor)
        updateController(false);

    if (m_cursorRectangle != rectangle) {
        m_cursorRectangle = rectangle;
        if (AutoScrollController *controller = this->controller())
            controller->setCursorMoved();
        emit cursorRectangleChanged();
        schedule(false);
    } else if (!hadCursor) {
        schedule(false);
    }
    if (!hadCursor)
        emit hasCursorChanged();
}

void AutoScroll::resetCursorRectangle()
{
    if (m_hasCursor) {
        m_hasCursor = false;
        m_cursorRectangle = QRectF();
        updateController(false);
        emit cursorRectangleChanged();
        emit hasCursorChanged();
    }
}

void AutoScroll::fixup()
{
    schedule(false);
}

void AutoScroll::scroll()
{
    schedule(m_animated);
}

void AutoScroll::schedule(bool animated)
{
    if (AutoScrollController *controller = this->controller())
        controller->scheduleScroll(m_orientation, animated);
}

AutoScrollController *AutoScroll::controller() const
{
    const AutoScroll *root = this;
    while (root->m_parent)
        root = root->m_parent;
    return root->m_controller;
}

QList<AutoScroll *> &AutoScroll::siblings()
{
    return m_parent ? m_parent->m_children : m_controller->items(m_orientation);
}

AutoScroll *AutoScroll::attachedTo(QQuickItem *item) const
{
    QObject *attached = m_orientation == Qt::Horizontal
            ? qmlAttachedPropertiesObject<HorizontalAutoScroll>(item, false)
            : qmlAttachedPropertiesObject<VerticalAutoScroll>(item, false);
    auto *scroll = qobject_cast<AutoScroll *>(attached);
    return scroll && (scroll->m_keepVisible || scroll->m_hasCursor) ? scroll : nullptr;
}

AutoScrollController *AutoScroll::flickableController(QQuickItem *item) const
{
    auto *flickable = qobject_cast<QQuickFlickable *>(item);
    if (!flickable || flickable->metaObject()->indexOfProperty("__silica_hidden_flickable") != -1)
        return nullptr;
    const auto other = m_orientation == Qt::Horizontal
            ? QQuickFlickable::VerticalFlick : QQuickFlickable::HorizontalFlick;
    if (flickable->flickableDirection() == other)
        return nullptr;
    return qobject_cast<AutoScrollController *>(
                qmlAttachedPropertiesObject<AutoScrollController>(flickable, true));
}

void AutoScroll::updateController(bool scrollToItem)
{
    const QPointer<AutoScrollController> oldController = controller();
    AutoScroll *oldParent = m_parent;
    QList<AutoScroll *> *oldSiblings = m_parent || m_controller ? &siblings() : nullptr;
    if (oldSiblings)
        oldSiblings->removeOne(this);
    m_parent = nullptr;
    m_controller.clear();

    if ((m_keepVisible || m_hasCursor) && m_item && m_item->isVisible() && m_item->window()) {
        for (QQuickItem *item = m_item->parentItem(); item; item = item->parentItem()) {
            if ((m_controller = flickableController(item)) || (m_parent = attachedTo(item)))
                break;
        }
    }

    if (!m_parent && !m_controller && oldSiblings) {
        // The ones inside this take its place.
        for (AutoScroll *child : qAsConst(m_children)) {
            child->m_parent = oldParent;
            child->m_controller = oldParent ? nullptr : oldController.data();
        }
        *oldSiblings = m_children + *oldSiblings;
        m_children.clear();
    }

    if (m_parent || m_controller) {
        // Take over the ones inside this item.
        QList<AutoScroll *> &siblings = this->siblings();
        const QList<AutoScroll *> others = siblings;
        for (AutoScroll *other : others) {
            if (other->m_item && m_item->isAncestorOf(other->m_item)) {
                siblings.removeOne(other);
                other->m_parent = this;
                other->m_controller.clear();
                m_children.append(other);
            }
        }
        siblings.prepend(this);

        // The latest one comes first, at each level.
        for (AutoScroll *parent = m_parent; parent; parent = parent->m_parent) {
            if (!parent->m_parent && !parent->m_controller)
                break;
            QList<AutoScroll *> &list = parent->siblings();
            list.move(list.indexOf(parent), 0);
        }
    }

    AutoScrollController *controller = this->controller();
    if (controller) {
        if (scrollToItem)
            controller->setItemMoved(m_orientation);
        controller->updateItems();
        schedule(m_animated);
        controller->scheduleModalUpdate();
    }
    if (oldController && oldController != controller) {
        oldController->updateItems();
        oldController->scheduleModalUpdate();
    }
}

void AutoScroll::itemGeometryChanged(QQuickItem *item, QQuickGeometryChange change, const QRectF &oldGeometry)
{
    if (!change.sizeChange())
        return;
    if (oldGeometry.isEmpty() && item->width() > 0 && item->height() > 0)
        updateController(true);
    schedule(false);
}

void AutoScroll::itemVisibilityChanged(QQuickItem *item)
{
    updateController(item->isVisible());
}

void AutoScroll::itemParentChanged(QQuickItem *, QQuickItem *parent)
{
    updateController(parent != nullptr);
}

void AutoScroll::itemDestroyed(QQuickItem *)
{
    m_item.clear();
    m_keepVisible = false;
    updateController(false);
}

qreal AutoScroll::scrolledPosition(qreal position, qreal startPosition, bool cursorMoved, bool itemMoved) const
{
    if (!m_children.isEmpty())
        position = m_children.first()->scrolledPosition(position, startPosition, cursorMoved, itemMoved);

    AutoScrollController *controller = this->controller();
    if (!controller || !m_item)
        return position;
    QQuickFlickable *flickable = controller->flickable();
    const bool horizontal = m_orientation == Qt::Horizontal;
    const qreal viewSize = horizontal ? flickable->width() : flickable->height();
    const auto coordinate = [&](const QPointF &point) {
        const QPointF mapped = m_item->mapToItem(flickable->contentItem(), point);
        return horizontal ? mapped.x() : mapped.y();
    };

    // Between these two all of the cursor, or item, is visible.
    if (cursorMoved && m_hasCursor) {
        const qreal start = coordinate(m_cursorRectangle.topLeft());
        const qreal size = horizontal ? m_cursorRectangle.width() : m_cursorRectangle.height();
        const qreal last = start - m_marginBefore;
        const qreal first = start + size + m_marginAfter - viewSize;
        if (position > last && position >= first)
            position = last;
        else if (position <= last && position < first)
            position = first;
    }

    if (itemMoved && m_keepVisible) {
        const qreal start = coordinate(QPointF());
        const qreal size = horizontal ? m_item->width() : m_item->height();
        const qreal last = start - m_marginBefore;
        const qreal first = start + size + m_marginAfter - viewSize;
        if (last < position && first <= position)
            position = qMax(last, first);
        else if (last >= position && first > position)
            position = qMin(last, first);
        else if (last >= position && m_restorePosition && position > startPosition)
            position = qMax(first, startPosition);
    }
    return position;
}
