// SPDX-License-Identifier: LGPL-2.1-only

#include "pagedview.h"

#include <silicascreen.h>
#include <silicatheme.h>

#include <QGuiApplication>
#include <QJSValue>
#include <QMouseEvent>
#include <QQmlContext>
#include <QQuickWindow>
#include <QStyleHints>
#include <QTouchDevice>
#include <utility>

#include <private/qguiapplication_p.h>
#include <private/qqmldelegatemodel_p.h>
#include <private/qquickitem_p.h>
#include <private/qquickwindow_p.h>

namespace {

// A finger resting this long before it is lifted does not throw the page.
const int RestTime = 100;
const int VelocitySamples = 3;
const qreal MinimumDurationFactor = 0.3;

// Focus stays with the page that had it when another one is shown.
class PagedViewContentItem : public QQuickItem
{
public:
    explicit PagedViewContentItem(QQuickItem *parent)
        : QQuickItem(parent)
    {
        setFlag(ItemIsFocusScope);
    }
};

PagedViewAttached *attached(QQuickItem *item, bool create = true)
{
    return item ? qobject_cast<PagedViewAttached *>(qmlAttachedPropertiesObject<PagedView>(item, create)) : nullptr;
}

bool hasVelocity(QMouseEvent *event)
{
    return QGuiApplicationPrivate::mouseEventCaps(event) & QTouchDevice::Velocity;
}

}

PagedView::PagedView(QQuickItem *parent)
    : Silica::Control(parent)
    , m_contentItem(new PagedViewContentItem(this))
    , m_dragThreshold(QGuiApplication::styleHints()->startDragDistance())
    , m_moveDragThreshold(Silica::Screen::instance()->width() / 6)
    , m_easing(QEasingCurve::OutQuad)
    , m_deceleration(1500 * Silica::Theme::instance()->pixelRatio())
{
    QQmlEngine::setObjectOwnership(m_contentItem, QQmlEngine::CppOwnership);
    m_contentItem->setFocus(true);
    const auto resized = [this] {
        m_sizeDirty = true;
        polish();
    };
    connect(m_contentItem, &QQuickItem::widthChanged, this, resized);
    connect(m_contentItem, &QQuickItem::heightChanged, this, resized);
    setFlag(ItemIsFocusScope);
    setAcceptedMouseButtons(Qt::LeftButton);
    setFiltersChildMouseEvents(true);

    m_animation.setStartValue(qreal(0));
    m_animation.setEndValue(qreal(1));
    connect(&m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value) {
        if (m_animation.state() == QAbstractAnimation::Running)
            updateMove(value.toReal());
    });
    connect(&m_animation, &QVariantAnimation::finished, this, &PagedView::finishMove);
}

PagedView::~PagedView()
{
    m_animation.disconnect(this);
    for (QQuickItem *item : { m_currentItem, m_nextItem }) {
        if (item)
            QQuickItemPrivate::get(item)->removeItemChangeListener(this, QQuickItemPrivate::Geometry);
    }
    if (m_model)
        m_model->disconnect(this);
    delete m_delegateModel;
}

PagedViewAttached *PagedView::qmlAttachedProperties(QObject *object)
{
    auto *item = qobject_cast<QQuickItem *>(object);
    return item ? new PagedViewAttached(item) : nullptr;
}

// Properties

void PagedView::setModel(const QVariant &variant)
{
    const QVariant model = variant.userType() == qMetaTypeId<QJSValue>()
            ? variant.value<QJSValue>().toVariant() : variant;
    if (m_modelSet && m_modelVariant == model)
        return;

    m_modelVariant = model;
    m_modelSet = true;

    auto *instanceModel = qobject_cast<QQmlInstanceModel *>(qvariant_cast<QObject *>(model));
    if (instanceModel || !m_delegateModel) {
        releaseAll();
        if (m_model)
            m_model->disconnect(this);
        m_changes.clear();
        m_incubating = false;
        m_count = 0;

        if (instanceModel) {
            m_model = instanceModel;
            delete m_delegateModel;
            m_delegateModel = nullptr;
            m_count = instanceModel->count();
        } else {
            m_delegateModel = new QQmlDelegateModel(qmlContext(this));
            m_delegateModel->setDelegate(m_delegate);
            m_model = m_delegateModel;
        }
        connect(m_model, &QQmlInstanceModel::createdItem, this, &PagedView::createdItem);
        connect(m_model, &QQmlInstanceModel::initItem, this, &PagedView::initItem);
        connect(m_model, &QQmlInstanceModel::modelUpdated, this, &PagedView::modelUpdated);
        if (m_delegateModel && isComponentComplete())
            m_delegateModel->componentComplete();
    }
    if (!instanceModel)
        m_delegateModel->setModel(model);

    if (isComponentComplete())
        updateItems();
    emit modelChanged();
}

void PagedView::setDelegate(QQmlComponent *delegate)
{
    if (m_delegate != delegate) {
        m_delegate = delegate;
        if (m_delegateModel)
            m_delegateModel->setDelegate(delegate);
        emit delegateChanged();
    }
}

void PagedView::setDirection(Direction direction)
{
    if (m_direction == direction)
        return;

    m_direction = direction;
    for (const CachedItem &cached : qAsConst(m_cache)) {
        if (PagedViewAttached *properties = attached(cached.item))
            properties->inheritDirection(direction);
    }
    for (QQuickItem *item : { m_currentItem, m_nextItem }) {
        if (PagedViewAttached *properties = attached(item))
            properties->inheritDirection(direction);
    }
    emit directionChanged();
}

void PagedView::setHorizontalAlignment(HorizontalAlignment alignment)
{
    if (m_horizontalAlignment != alignment) {
        m_horizontalAlignment = alignment;
        emit horizontalAlignmentChanged();
        polish();
    }
}

void PagedView::setVerticalAlignment(VerticalAlignment alignment)
{
    if (m_verticalAlignment != alignment) {
        m_verticalAlignment = alignment;
        emit verticalAlignmentChanged();
        polish();
    }
}

void PagedView::setWrapMode(WrapMode mode)
{
    if (m_wrapMode != mode) {
        m_wrapMode = mode;
        emit wrapModeChanged();
    }
}

void PagedView::setHorizontalSpacing(qreal spacing)
{
    if (m_horizontalSpacing != spacing) {
        m_horizontalSpacing = spacing;
        emit horizontalSpacingChanged();
    }
}

void PagedView::setVerticalSpacing(qreal spacing)
{
    if (m_verticalSpacing != spacing) {
        m_verticalSpacing = spacing;
        emit verticalSpacingChanged();
    }
}

void PagedView::setInteractive(bool interactive)
{
    if (m_interactive != interactive) {
        m_interactive = interactive;
        if (!m_interactive && m_pressed)
            endDrag(nullptr);
        emit interactiveChanged();
    }
}

void PagedView::setDragThreshold(int threshold)
{
    if (m_dragThreshold != threshold) {
        m_dragThreshold = threshold;
        emit dragThresholdChanged();
    }
}

void PagedView::setMoveDragThreshold(int threshold)
{
    if (m_moveDragThreshold != threshold) {
        m_moveDragThreshold = threshold;
        emit moveDragThresholdChanged();
    }
}

void PagedView::setMoveDuration(int duration)
{
    if (m_moveDuration != duration) {
        m_moveDuration = duration;
        emit moveDurationChanged();
    }
}

void PagedView::setCacheSize(int size)
{
    if (m_cacheSize != size) {
        m_cacheSize = size;
        emit cacheSizeChanged();
        m_itemsDirty = true;
        polish();
    }
}

QList<QObject *> PagedView::exposedItems() const
{
    QList<QObject *> items;
    if (m_currentItem)
        items.append(m_currentItem);
    if (m_nextItem)
        items.append(m_nextItem);
    return items;
}

QQuickItem *PagedView::itemAt(int index) const
{
    if (m_model && index >= 0 && index < m_count) {
        for (QQuickItem *item : { m_currentItem, m_nextItem }) {
            if (item && m_model->indexOf(item, const_cast<PagedView *>(this)) == index)
                return item;
        }
    }
    return nullptr;
}

void PagedView::moveTo(int index, Transition transition)
{
    QQuickItem *const oldItem = m_currentItem;
    const int oldIndex = m_currentIndex;
    const int oldCount = m_count;
    const bool wasMoving = m_moving;

    if (isComponentComplete())
        applyChanges();
    if (index >= 0 && (m_count <= 0 || index < m_count) && index != m_currentIndex) {
        m_forward = m_currentIndex < index;
        m_currentIndex = index;
    }

    // Otherwise the item follows once the view stands still.
    if (!m_moving) {
        const bool forward = m_forward;
        m_forward = true;
        QQuickItem *item = acquireItem(m_currentIndex);
        if (item && item == m_currentItem)
            m_model->release(item);
        else if (item || m_currentItem)
            replaceCurrentItem(item, forward, transition == Animated);
    }

    if (m_moving != wasMoving)
        emit movingChanged();
    if (m_count != oldCount)
        emit countChanged();
    if (m_currentIndex != oldIndex)
        emit currentIndexChanged();
    if (m_currentItem != oldItem)
        emit currentItemChanged();
    updatePositions();
    emit exposedItemsChanged();
}

// Model

QQuickItem *PagedView::acquireItem(int index)
{
    if (!m_model || index < 0 || index >= m_model->count())
        return nullptr;

    m_creatingCurrentItem = true;
    QObject *object = m_model->object(index, QQmlIncubator::AsynchronousIfNested);
    m_creatingCurrentItem = false;

    auto *item = qobject_cast<QQuickItem *>(object);
    if (object && !item)
        m_model->release(object);
    return item;
}

void PagedView::initItem(int index, QObject *object)
{
    auto *item = qobject_cast<QQuickItem *>(object);
    if (!item)
        return;

    item->setFlag(ItemIsFocusScope);
    item->setParentItem(m_contentItem);
    if (PagedViewAttached *properties = attached(item)) {
        properties->setView(this);
        QQuickItemPrivate::get(item)->setCulled(true);
        properties->setExposed(false);
        properties->setCurrentItem(index == m_currentIndex);
        properties->setContentSize(m_contentItem->size());
        properties->inheritDirection(m_direction);
    }
}

void PagedView::createdItem(int index, QObject *object)
{
    auto *item = qobject_cast<QQuickItem *>(object);
    if (!item)
        return;

    for (CachedItem &cached : m_cache) {
        if (cached.index != index)
            continue;
        if (!cached.item) {
            m_incubating = false;
            cached.item = item;
            m_model->object(index);
            // One is created at a time, go on with the rest
            m_itemsDirty = true;
            polish();
        }
        return;
    }

    if (!m_creatingCurrentItem && !m_currentItem && index == m_currentIndex) {
        m_model->object(index);
        replaceCurrentItem(item, false, false);
        emit currentItemChanged();
        emit exposedItemsChanged();
    }
}

void PagedView::modelUpdated(const QQmlChangeSet &changes, bool reset)
{
    if (reset) {
        const int oldCount = m_count;
        const int oldIndex = m_currentIndex;
        m_changes.clear();
        m_count = m_model ? m_model->count() : 0;
        if (oldCount > 0)
            m_currentIndex = qMax(0, qMin(m_currentIndex, m_count - 1));
        releaseCache();
        if (m_count != oldCount)
            emit countChanged();
        if (m_currentIndex != oldIndex)
            emit currentIndexChanged();
    } else {
        m_changes.apply(changes);
    }
    m_itemsDirty = true;
    polish();
}

// Bring the indexes in line with what the model has told since the last time.
void PagedView::applyChanges()
{
    const QQmlChangeSet changes = m_changes;
    m_changes.clear();

    int movedId = -1;
    int movedOffset = 0;
    for (const QQmlChangeSet::Change &removed : changes.removes()) {
        if (m_currentIndex >= removed.end()) {
            m_currentIndex -= removed.count;
        } else if (m_currentIndex >= removed.index) {
            if (removed.isMove() && movedId == -1) {
                movedId = removed.moveId;
                movedOffset = removed.offset + m_currentIndex - removed.index;
            }
            m_currentIndex = removed.index;
            m_forward = true;
        }
        m_count -= removed.count;

        for (int i = m_cache.count() - 1; i >= 0; --i) {
            if (m_cache.at(i).index >= removed.end()) {
                m_cache[i].index -= removed.count;
            } else if (m_cache.at(i).index >= removed.index) {
                const CachedItem cached = m_cache.takeAt(i);
                if (cached.item)
                    releaseItem(cached.item);
                else
                    m_incubating = false;
            }
        }
    }

    for (const QQmlChangeSet::Change &inserted : changes.inserts()) {
        if (inserted.isMove() && inserted.moveId == movedId
                && movedOffset >= inserted.offset && movedOffset < inserted.offset + inserted.count) {
            m_currentIndex = inserted.index + movedOffset - inserted.offset;
            movedId = -1;
        } else if (inserted.index <= m_currentIndex && m_currentIndex < m_count) {
            m_currentIndex += inserted.count;
        }
        m_count += inserted.count;
        for (CachedItem &cached : m_cache) {
            if (cached.index >= inserted.index)
                cached.index += inserted.count;
        }
    }
}

void PagedView::releaseItem(QQuickItem *item)
{
    if (!m_model || !item)
        return;

    const QQmlInstanceModel::ReleaseFlags flags = m_model->release(item);
    if (flags & QQmlInstanceModel::Referenced) {
        updateAttached(item);
    } else if (!(flags & QQmlInstanceModel::Destroyed)) {
        // Package and object models keep their items
        QQuickItemPrivate::get(item)->setCulled(true);
        if (PagedViewAttached *properties = attached(item)) {
            properties->setExposed(false);
            properties->setCurrentItem(false);
            properties->setView(nullptr);
        }
        item->setParentItem(nullptr);
        QQuickItemPrivate::get(item)->setCulled(false);
    }
}

void PagedView::releaseCache()
{
    const QVector<CachedItem> cache = std::exchange(m_cache, {});
    m_incubating = false;
    for (const CachedItem &cached : cache)
        releaseItem(cached.item);
}

void PagedView::releaseAll()
{
    stopAnimation();
    releaseCache();
    QQuickItem *items[] = { std::exchange(m_currentItem, nullptr), std::exchange(m_nextItem, nullptr) };
    for (QQuickItem *item : items) {
        if (item) {
            QQuickItemPrivate::get(item)->removeItemChangeListener(this, QQuickItemPrivate::Geometry);
            releaseItem(item);
        }
    }
    m_distance = 0;
    setMoving(false);
}

void PagedView::cacheItem(int index)
{
    if (m_incubating || m_moving)
        return;

    for (const CachedItem &cached : qAsConst(m_cache)) {
        if (cached.index == index)
            return;
    }

    m_cache.append({ nullptr, index });
    QObject *object = m_model->object(index, QQmlIncubator::Asynchronous);
    if (!object) {
        m_incubating = true;
        return;
    }
    for (CachedItem &cached : m_cache) {
        if (cached.index != index)
            continue;
        // It may have come through createdItem() already
        if (cached.item) {
            m_model->release(object);
        } else {
            cached.item = qobject_cast<QQuickItem *>(object);
            if (!cached.item)
                m_model->release(object);
        }
        break;
    }
}

// Layout

void PagedView::componentComplete()
{
    if (m_delegateModel)
        m_delegateModel->componentComplete();
    updateItems();
    updatePositions();
    Silica::Control::componentComplete();
}

void PagedView::updatePolish()
{
    Silica::Control::updatePolish();
    if (m_itemsDirty)
        updateItems();
    updatePositions();
}

void PagedView::itemChange(ItemChange change, const ItemChangeData &data)
{
    Silica::Control::itemChange(change, data);
    if (change == ItemVisibleHasChanged && !data.boolValue && m_animation.state() == QAbstractAnimation::Running) {
        stopAnimation();
        finishMove();
    }
}

void PagedView::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    Silica::Control::geometryChanged(newGeometry, oldGeometry);
    // Only the implicit size, so that QML can give the content item its own.
    m_contentItem->setImplicitWidth(newGeometry.width());
    m_contentItem->setImplicitHeight(newGeometry.height());
}

void PagedView::itemGeometryChanged(QQuickItem *, QQuickGeometryChange change, const QRectF &)
{
    if (change.sizeChange())
        polish();
}

void PagedView::updateItems()
{
    QQuickItem *const oldItem = m_currentItem;
    const int oldIndex = m_currentIndex;
    const int oldCount = m_count;
    const bool wasMoving = m_moving;
    const bool animate = m_hadModel;

    m_hadModel = m_hadModel || m_modelSet;
    m_itemsDirty = false;
    applyChanges();

    m_count = m_model ? m_model->count() : 0;
    if ((m_count > 0 || oldCount > 0) && m_currentIndex >= m_count) {
        m_currentIndex = qMax(0, m_count - 1);
        m_forward = false;
    }

    if (!m_moving) {
        const bool forward = m_forward;
        m_forward = true;
        QQuickItem *item = acquireItem(m_currentIndex);
        if (item && item == m_currentItem)
            m_model->release(item);
        else if (item || m_currentItem)
            replaceCurrentItem(item, forward, animate);
    }
    updateCache();

    if (m_count != oldCount)
        emit countChanged();
    if (m_currentIndex != oldIndex)
        emit currentIndexChanged();
    if (m_currentItem != oldItem)
        emit currentItemChanged();
    if (m_moving != wasMoving)
        emit movingChanged();
    emit exposedItemsChanged();
}

// Keeps the items around the current one, nearest first.
void PagedView::updateCache()
{
    const int size = qMin(m_cacheSize, m_count);
    if (!m_model || size <= 0) {
        releaseCache();
        return;
    }

    // Counted from one round further, to stay positive before the first item
    const int current = m_currentIndex + m_count;
    int first = current - (size - 1) / 2;
    if (!(m_wrapMode & WrapBegin))
        first = qMax(first, m_count);
    int last = first + size - 1;
    if (!(m_wrapMode & WrapEnd) && last >= 2 * m_count) {
        last = 2 * m_count - 1;
        first = last - size + 1;
    }

    for (int before = current, after = current + 1; before >= first || after <= last; --before, ++after) {
        if (before >= first)
            cacheItem(before % m_count);
        if (after <= last)
            cacheItem(after % m_count);
    }

    for (int i = m_cache.count() - 1; i >= 0; --i) {
        const int index = m_cache.at(i).index;
        if ((index + m_count >= first && index + m_count <= last) || (index + 2 * m_count <= last)
                || (index >= first && index <= last)) {
            continue;
        }
        const CachedItem cached = m_cache.takeAt(i);
        if (cached.item) {
            releaseItem(cached.item);
        } else {
            m_model->cancel(index);
            m_incubating = false;
        }
    }
}

void PagedView::updatePositions()
{
    if (m_sizeDirty) {
        m_sizeDirty = false;
        const QSizeF size = m_contentItem->size();
        for (QQuickItem *item : { m_currentItem, m_nextItem }) {
            if (PagedViewAttached *properties = attached(item))
                properties->setContentSize(size);
        }
        for (const CachedItem &cached : qAsConst(m_cache)) {
            if (PagedViewAttached *properties = attached(cached.item))
                properties->setContentSize(size);
        }
    }
    if (m_currentItem)
        positionItem(m_currentItem, m_distance);
    if (m_nextItem)
        positionItem(m_nextItem, nextItemOffset());
}

void PagedView::positionItem(QQuickItem *item, qreal offset)
{
    const QPointF moved = isVertical(m_moveDirection) ? QPointF(0, offset) : QPointF(offset, 0);

    qreal x = 0;
    if (m_horizontalAlignment == AlignRight)
        x = m_contentItem->width() - item->width();
    else if (m_horizontalAlignment == AlignHCenter)
        x = qRound((m_contentItem->width() - item->width()) / 2);
    item->setX(x + moved.x());

    qreal y = 0;
    if (m_verticalAlignment == AlignBottom)
        y = m_contentItem->height() - item->height();
    else if (m_verticalAlignment == AlignVCenter)
        y = qRound((m_contentItem->height() - item->height()) / 2);
    item->setY(y + moved.y());
}

void PagedView::updateAttached(QQuickItem *item)
{
    if (PagedViewAttached *properties = attached(item)) {
        const bool exposed = item == m_currentItem || item == m_nextItem;
        QQuickItemPrivate::get(item)->setCulled(!exposed);
        properties->setExposed(exposed);
        properties->setCurrentItem(item == m_currentItem);
        properties->setContentSize(m_contentItem->size());
    }
}

qreal PagedView::extent() const
{
    return isVertical(m_moveDirection) ? m_contentItem->height() : m_contentItem->width();
}

qreal PagedView::dragLimit() const
{
    return extent() + (isVertical(m_moveDirection) ? m_verticalSpacing : m_horizontalSpacing);
}

qreal PagedView::nextItemOffset() const
{
    return m_distance + (m_distance <= 0 ? extent() : -extent());
}

void PagedView::setDistance(qreal distance)
{
    if (m_distance == distance)
        return;

    m_distance = distance;
    emit distanceChanged();
    if (m_currentItem)
        positionItem(m_currentItem, m_distance);
    if (m_nextItem)
        positionItem(m_nextItem, nextItemOffset());
}

// Movement

qint64 PagedView::timestamp(QMouseEvent *event) const
{
    return event->timestamp() != 0 ? qint64(event->timestamp()) : m_timer.elapsed();
}

bool PagedView::startPress(QMouseEvent *event)
{
    if (!m_interactive || m_count <= 1 || !contains(mapFromScene(event->windowPos())))
        return false;

    m_pressed = true;
    m_dragging = false;
    m_pressPosition = event->windowPos();
    m_lastPosition = m_pressPosition;
    m_lastTimestamp = event->timestamp();
    m_timer.start();
    setKeepMouseGrab(false);

    PagedViewAttached *properties = m_moving ? nullptr : attached(m_currentItem);
    m_moveDirection = properties ? properties->direction() : m_direction;
    return true;
}

void PagedView::mousePressEvent(QMouseEvent *event)
{
    if (!startPress(event))
        event->ignore();
}

void PagedView::mouseMoveEvent(QMouseEvent *event)
{
    drag(event);
}

void PagedView::mouseReleaseEvent(QMouseEvent *event)
{
    endDrag(event);
}

void PagedView::mouseUngrabEvent()
{
    endDrag(nullptr);
}

bool PagedView::childMouseEventFilter(QQuickItem *item, QEvent *event)
{
    if (item == this)
        return false;

    if (event->type() == QEvent::MouseButtonPress) {
        startPress(static_cast<QMouseEvent *>(event));
        return false;
    }
    if (!m_pressed)
        return false;

    QQuickItem *grabber = window() ? window()->mouseGrabberItem() : nullptr;
    switch (event->type()) {
    case QEvent::MouseMove: {
        if (grabber && (grabber->keepMouseGrab() || grabber->keepTouchGrab())) {
            endDrag(nullptr);
            break;
        }
        const bool grab = keepMouseGrab();
        drag(static_cast<QMouseEvent *>(event));
        if (grab)
            grabMouse();
        return grab;
    }
    case QEvent::MouseButtonRelease:
        endDrag(nullptr);
        break;
    case QEvent::UngrabMouse:
        if (grabber && grabber != this)
            endDrag(nullptr);
        break;
    default:
        break;
    }
    return false;
}

void PagedView::drag(QMouseEvent *event)
{
    if (!m_pressed)
        return;

    const QPointF position = mapFromScene(event->windowPos());
    const qreal moved = alongAxis(position - mapFromScene(m_pressPosition));
    const qint64 now = timestamp(event);

    if (m_dragging) {
        dragTo(moved);
    } else if (keepMouseGrab()) {
        const bool wasMoving = m_moving;
        m_velocity = 0;
        m_velocities.clear();
        m_dragging = true;
        m_moving = true;
        stopAnimation();
        // Go on from here, also when a moving page was caught
        const QPointF caught = isVertical(m_moveDirection) ? QPointF(0, m_distance) : QPointF(m_distance, 0);
        m_pressPosition = mapToScene(position - caught);
        emit draggingChanged();
        if (!wasMoving)
            emit movingChanged();
    } else {
        bool possible = true;
        if (!m_moving && m_wrapMode != Wrap) {
            const qreal back = isReversed() ? -moved : moved;
            if (m_currentIndex == 0 && back > 0)
                possible = m_wrapMode & WrapBegin;
            else if (m_currentIndex == m_count - 1 && back < 0)
                possible = m_wrapMode & WrapEnd;
        }
        const Qt::Axis axis = isVertical(m_moveDirection) ? Qt::YAxis : Qt::XAxis;
        if (possible && QQuickWindowPrivate::dragOverThreshold(moved, axis, event, m_dragThreshold))
            setKeepMouseGrab(true);
    }

    if (hasVelocity(event)) {
        const QVector2D velocity = QGuiApplicationPrivate::mouseEventVelocity(event);
        m_velocity = isVertical(m_moveDirection) ? velocity.y() : velocity.x();
    } else if (m_lastTimestamp != 0 && m_lastTimestamp != now) {
        const qreal step = alongAxis(position - mapFromScene(m_lastPosition));
        m_velocities.prepend(step * 1000 / (now - m_lastTimestamp));
        if (m_velocities.count() > VelocitySamples)
            m_velocities.removeLast();
    }
    m_lastPosition = event->windowPos();
    m_lastTimestamp = now;
}

void PagedView::dragTo(qreal distance)
{
    const qreal limit = dragLimit();
    distance = qBound(-limit, distance, limit);

    // Find the item for the side that opens up
    if ((distance < 0 && m_distance >= 0) || (distance > 0 && m_distance <= 0)) {
        const bool forward = (distance < 0) != isReversed();
        QQuickItem *item = nullptr;
        if (m_count > 0 && (forward ? (m_currentIndex < m_count - 1 || (m_wrapMode & WrapEnd))
                                    : (m_currentIndex > 0 || (m_wrapMode & WrapBegin)))) {
            item = acquireItem((m_currentIndex + (forward ? 1 : m_count - 1)) % m_count);
        }
        if (item) {
            QQuickItem *previous = std::exchange(m_nextItem, item);
            if (previous)
                releaseItem(previous);
            updateAttached(m_nextItem);
            emit exposedItemsChanged();
        } else {
            distance = 0;
        }
    }
    setDistance(distance);
}

void PagedView::endDrag(QMouseEvent *event)
{
    m_pressed = false;
    setKeepMouseGrab(false);
    if (!m_dragging)
        return;
    m_dragging = false;

    const qreal limit = qMax<qreal>(1, dragLimit());
    qreal velocity = 0;
    qreal slide = 0;
    bool thrown = false;
    if (event && timestamp(event) - m_lastTimestamp < RestTime) {
        if (!m_velocities.isEmpty()) {
            for (qreal sample : qAsConst(m_velocities))
                velocity += sample;
            velocity /= m_velocities.count();
        } else {
            velocity = m_velocity;
        }
        // Where the page would come to rest by itself
        slide = velocity * qAbs(velocity) / (2 * m_deceleration);
        thrown = (velocity > 0 && m_distance >= 0 && m_distance + slide >= limit)
                || (velocity < 0 && m_distance <= 0 && m_distance + slide <= -limit);
    }

    if (!m_model || !m_nextItem) {
        thrown = false;
    } else if (qAbs(m_distance) > m_moveDragThreshold || thrown) {
        const int index = m_model->indexOf(m_nextItem, this);
        if (index != -1) {
            QQuickItemPrivate *previous = m_currentItem ? QQuickItemPrivate::get(m_currentItem) : nullptr;
            if (previous)
                previous->removeItemChangeListener(this, QQuickItemPrivate::Geometry);
            m_currentIndex = index;
            std::swap(m_currentItem, m_nextItem);
            QQuickItemPrivate::get(m_currentItem)->addItemChangeListener(this, QQuickItemPrivate::Geometry);
            updateAttached(m_currentItem);
            updateAttached(m_nextItem);
            setDistance(nextItemOffset());
            emit currentItemChanged();
            emit currentIndexChanged();
        } else {
            thrown = false;
        }
    }

    const qreal remaining = qMax(MinimumDurationFactor, qAbs(m_distance) / limit);
    startMove(qRound(m_moveDuration * remaining), thrown ? velocity : 0, thrown ? slide : 0);
    emit draggingChanged();
}

void PagedView::replaceCurrentItem(QQuickItem *item, bool forward, bool animate)
{
    QQuickItem *const previous = m_currentItem;
    if (previous)
        QQuickItemPrivate::get(previous)->removeItemChangeListener(this, QQuickItemPrivate::Geometry);
    QQuickItem *const leftover = m_nextItem;
    m_nextItem = previous;
    m_currentItem = item;
    m_itemsDirty = true;
    if (leftover && leftover != item && leftover != previous)
        releaseItem(leftover);

    m_moveDirection = m_direction;
    if (m_currentItem) {
        QQuickItemPrivate::get(m_currentItem)->addItemChangeListener(this, QQuickItemPrivate::Geometry);
        if (PagedViewAttached *properties = attached(m_currentItem))
            m_moveDirection = properties->direction();
        updateAttached(m_currentItem);
    }
    if (previous)
        updateAttached(previous);
    if (m_currentItem)
        m_currentItem->setFocus(true);

    if (animate && isVisible() && isComponentComplete()) {
        if (m_distance == 0)
            setDistance(forward ? extent() : -extent());
        else
            setDistance(nextItemOffset());
        startMove(m_moveDuration, 0, 0);
    } else if (previous) {
        finishMove();
    }
}

void PagedView::startMove(int duration, qreal velocity, qreal slideDistance)
{
    stopAnimation();
    if (qAbs(m_distance) <= 1) {
        finishMove();
        return;
    }

    m_velocity = velocity;
    m_startDistance = m_distance;
    m_slideDistance = slideDistance;
    m_moving = true;
    m_animation.setDuration(duration);
    m_animation.start();
}

void PagedView::updateMove(qreal progress)
{
    qreal distance = m_startDistance * m_easing.valueForProgress(1 - progress);

    // A page thrown fast enough gets there earlier, slowing down on its own
    if (m_velocity != 0) {
        const qreal left = qAbs(m_velocity) / m_deceleration - progress * m_animation.duration() / 1000;
        const qreal back = m_velocity > 0 ? -1 : 1;
        const qreal thrown = m_startDistance + m_slideDistance + back * m_deceleration * left * left / 2;
        distance = m_velocity > 0 ? qMin<qreal>(0, qMax(distance, thrown)) : qMax<qreal>(0, qMin(distance, thrown));
    }
    setDistance(distance);
}

// Without a finished() signal
void PagedView::stopAnimation()
{
    const QSignalBlocker blocker(&m_animation);
    m_animation.stop();
}

void PagedView::finishMove()
{
    setDistance(0);
    if (QQuickItem *item = std::exchange(m_nextItem, nullptr)) {
        releaseItem(item);
        emit exposedItemsChanged();
    }
    setMoving(false);
    m_itemsDirty = true;
    polish();
}

void PagedView::setMoving(bool moving)
{
    if (m_moving != moving) {
        m_moving = moving;
        emit movingChanged();
    }
}

PagedViewAttached::PagedViewAttached(QQuickItem *item)
    : QObject(item)
{
}

void PagedViewAttached::inheritDirection(PagedView::Direction direction)
{
    if (!m_explicitDirection && m_direction != direction) {
        m_direction = direction;
        emit directionChanged();
    }
}

void PagedViewAttached::setDirection(PagedView::Direction direction)
{
    m_explicitDirection = true;
    if (m_direction != direction) {
        m_direction = direction;
        emit directionChanged();
    }
}

void PagedViewAttached::resetDirection()
{
    m_explicitDirection = false;
    inheritDirection(m_view ? m_view->direction() : PagedView::LeftToRight);
}

void PagedViewAttached::setView(PagedView *view)
{
    if (m_view != view) {
        m_view = view;
        emit viewChanged();
    }
}

void PagedViewAttached::setContentSize(const QSizeF &size)
{
    const QSizeF old = std::exchange(m_contentSize, size);
    if (old.width() != size.width())
        emit contentWidthChanged();
    if (old.height() != size.height())
        emit contentHeightChanged();
}

void PagedViewAttached::setCurrentItem(bool current)
{
    if (m_isCurrentItem != current) {
        m_isCurrentItem = current;
        emit currentItemChanged();
    }
}

void PagedViewAttached::setExposed(bool exposed)
{
    if (m_exposed != exposed) {
        m_exposed = exposed;
        emit exposedChanged();
    }
}
