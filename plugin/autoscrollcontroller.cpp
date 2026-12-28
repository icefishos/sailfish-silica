// SPDX-License-Identifier: LGPL-2.1-only

#include "autoscrollcontroller.h"

#include <QCoreApplication>
#include <QEvent>
#include <QLibraryInfo>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlInfo>

#include "autoscroll.h"

static const QEvent::Type UpdateEvent = QEvent::User;

AutoScrollController::AutoScrollController(QObject *parent)
    : QObject(parent)
{
}

AutoScrollController::~AutoScrollController()
{
    m_flickable.clear();
    for (const Axis &axis : { m_horizontal, m_vertical }) {
        for (AutoScroll *scroll : axis.scrolls)
            scroll->m_controller.clear();
    }
}

// The attached object is made from QML, which adds the animations.
AutoScrollController *AutoScrollController::qmlAttachedProperties(QObject *target)
{
    auto *flickable = qobject_cast<QQuickFlickable *>(target);
    if (!flickable) {
        qmlInfo(target) << "AutoScrollController is for flickables";
        return nullptr;
    }
    QQmlEngine *engine = qmlEngine(target);
    if (!engine) {
        qmlInfo(target) << "AutoScrollController needs a QML engine";
        return nullptr;
    }

    QQmlComponent component(engine, QLibraryInfo::location(QLibraryInfo::Qml2ImportsPath)
                            + QLatin1String("/Sailfish/Silica/private/AutoScrollController.qml"));
    QObject *object = component.beginCreate(engine->rootContext());
    auto *controller = qobject_cast<AutoScrollController *>(object);
    if (controller)
        controller->setFlickable(flickable);
    if (object)
        component.completeCreate();
    if (!controller) {
        qmlInfo(target, component.errors()) << "AutoScrollController could not be created";
        delete object;
    }
    return controller;
}

void AutoScrollController::setFlickable(QQuickFlickable *flickable)
{
    m_flickable = flickable;
    setParent(flickable);
}

bool AutoScrollController::modal() const
{
    for (const Axis *axis : { &m_horizontal, &m_vertical }) {
        for (const AutoScroll *scroll : axis->scrolls) {
            if (scroll->modal())
                return true;
        }
    }
    return false;
}

QQmlListProperty<QObject> AutoScrollController::data()
{
    return QQmlListProperty<QObject>(this, &m_data);
}

void AutoScrollController::savePosition()
{
    m_horizontal.start = m_flickable->contentX();
    m_vertical.start = m_flickable->contentY();
}

void AutoScrollController::updateItems()
{
    if (!m_flickable)
        return;

    const auto update = [](Axis *axis) {
        QQuickItem *item = axis->scrolls.isEmpty() ? nullptr : axis->scrolls.first()->item();
        if (axis->item == item)
            return false;
        axis->item = item;
        return true;
    };
    if (update(&m_horizontal))
        emit horizontalScrollItemChanged();
    if (update(&m_vertical))
        emit verticalScrollItemChanged();

    const bool active = m_horizontal.item || m_vertical.item;
    if (m_active == active)
        return;
    m_active = active;
    if (active) {
        m_cursorMoved = true;
        m_horizontal.itemMoved = true;
        m_vertical.itemMoved = true;
        savePosition();
        connect(m_flickable, &QQuickItem::widthChanged, this, &AutoScrollController::scheduleHorizontalScroll);
        connect(m_flickable, &QQuickItem::heightChanged, this, &AutoScrollController::scheduleVerticalScroll);
        // What was scrolled away by hand stays there.
        connect(m_flickable, &QQuickFlickable::movementStarted, this, [this] {
            m_cursorMoved = false;
            m_horizontal.itemMoved = false;
            m_vertical.itemMoved = false;
        });
        connect(m_flickable, &QQuickFlickable::movementEnded, this, &AutoScrollController::savePosition);
    } else {
        disconnect(m_flickable, nullptr, this, nullptr);
    }
    emit activeChanged();
}

void AutoScrollController::schedule(Axis *axis)
{
    postUpdate();
    if (!axis->scrolls.isEmpty())
        axis->scheduled = true;
}

void AutoScrollController::scheduleScroll(Qt::Orientation orientation, bool animated)
{
    Axis *axis = this->axis(orientation);
    schedule(axis);
    if (animated && axis->scheduled)
        axis->animated = true;
}

void AutoScrollController::scheduleModalUpdate()
{
    postUpdate();
    m_modalScheduled = true;
}

void AutoScrollController::postUpdate()
{
    if (!m_horizontal.scheduled && !m_vertical.scheduled && !m_modalScheduled)
        QCoreApplication::postEvent(this, new QEvent(UpdateEvent));
}

bool AutoScrollController::event(QEvent *event)
{
    if (event->type() != UpdateEvent)
        return QObject::event(event);

    const auto position = [this](const Axis &axis, qreal current) {
        return axis.scrolls.first()->scrolledPosition(current, axis.start, m_cursorMoved, axis.itemMoved);
    };
    if (m_flickable && m_horizontal.scheduled && !m_horizontal.scrolls.isEmpty())
        emit scrollHorizontally(position(m_horizontal, m_flickable->contentX()), m_horizontal.animated);
    if (m_flickable && m_vertical.scheduled && !m_vertical.scrolls.isEmpty())
        emit scrollVertically(position(m_vertical, m_flickable->contentY()), m_vertical.animated);
    if (m_modalScheduled)
        emit modalChanged();

    m_horizontal.scheduled = m_horizontal.animated = false;
    m_vertical.scheduled = m_vertical.animated = false;
    m_modalScheduled = false;
    return true;
}
