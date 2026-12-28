// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_AUTOSCROLLCONTROLLER_H
#define SAILFISH_SILICA_PLUGIN_AUTOSCROLLCONTROLLER_H

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQmlListProperty>
#include <qqml.h>
#include <private/qquickflickable_p.h>

class AutoScroll;

// Scrolls one flickable for the AutoScroll objects in it. The animations are in QML.
class AutoScrollController : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QQuickFlickable* flickable READ flickable CONSTANT)
    Q_PROPERTY(QQuickItem* horizontalScrollItem READ horizontalScrollItem NOTIFY horizontalScrollItemChanged)
    Q_PROPERTY(QQuickItem* verticalScrollItem READ verticalScrollItem NOTIFY verticalScrollItemChanged)
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(bool modal READ modal NOTIFY modalChanged)
    Q_PROPERTY(QQmlListProperty<QObject> data READ data CONSTANT)
    Q_CLASSINFO("DefaultProperty", "data")

public:
    explicit AutoScrollController(QObject *parent = nullptr);
    ~AutoScrollController() override;

    static AutoScrollController *qmlAttachedProperties(QObject *target);

    QQuickFlickable *flickable() const { return m_flickable; }
    QQuickItem *horizontalScrollItem() const { return m_horizontal.item; }
    QQuickItem *verticalScrollItem() const { return m_vertical.item; }
    bool active() const { return m_active; }
    bool modal() const;
    QQmlListProperty<QObject> data();

    Q_INVOKABLE void scheduleHorizontalScroll() { schedule(&m_horizontal); }
    Q_INVOKABLE void scheduleVerticalScroll() { schedule(&m_vertical); }

    QList<AutoScroll *> &items(Qt::Orientation orientation) { return axis(orientation)->scrolls; }
    void updateItems();
    void scheduleScroll(Qt::Orientation orientation, bool animated);
    void scheduleModalUpdate();
    void setCursorMoved() { m_cursorMoved = true; }
    void setItemMoved(Qt::Orientation orientation) { axis(orientation)->itemMoved = true; }

Q_SIGNALS:
    void horizontalScrollItemChanged();
    void verticalScrollItemChanged();
    void activeChanged();
    void modalChanged();
    void scrollHorizontally(qreal x, bool animated);
    void scrollVertically(qreal y, bool animated);

protected:
    bool event(QEvent *event) override;

private:
    struct Axis {
        QList<AutoScroll *> scrolls;
        QPointer<QQuickItem> item;
        qreal start = 0;
        bool scheduled = false;
        bool animated = false;
        bool itemMoved = true;
    };

    Axis *axis(Qt::Orientation orientation) { return orientation == Qt::Horizontal ? &m_horizontal : &m_vertical; }
    void setFlickable(QQuickFlickable *flickable);
    void schedule(Axis *axis);
    void postUpdate();
    void savePosition();

    QPointer<QQuickFlickable> m_flickable;
    QList<QObject *> m_data;
    Axis m_horizontal;
    Axis m_vertical;
    bool m_modalScheduled = false;
    bool m_cursorMoved = true;
    bool m_active = false;
};

QML_DECLARE_TYPEINFO(AutoScrollController, QML_HAS_ATTACHED_PROPERTIES)

#endif // SAILFISH_SILICA_PLUGIN_AUTOSCROLLCONTROLLER_H
