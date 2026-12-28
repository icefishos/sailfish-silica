// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVEBOUNCEEFFECT_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVEBOUNCEEFFECT_H

#include <QObject>
#include <QPointF>
#include <QPointer>
#include <qqml.h>

class QQuickFlickable;
class DeclarativeWindow;

// How far a finger has gone past the end of a flickable that does not overshoot.
class DeclarativeBounceEffect : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY activeChanged)
    Q_PROPERTY(qreal difference READ difference NOTIFY differenceChanged)
    Q_PROPERTY(QQuickFlickable *flickable READ flickable WRITE setFlickable NOTIFY flickableChanged)
    Q_PROPERTY(QQmlListProperty<QObject> data READ data CONSTANT)
    Q_CLASSINFO("DefaultProperty", "data")

public:
    explicit DeclarativeBounceEffect(QObject *parent = nullptr);
    ~DeclarativeBounceEffect() override;

    bool active() const { return m_active; }
    qreal difference() const { return m_difference; }
    QQuickFlickable *flickable() const;
    void setFlickable(QQuickFlickable *flickable);
    QQmlListProperty<QObject> data();

    bool eventFilter(QObject *object, QEvent *event) override;

Q_SIGNALS:
    void differenceChanged();
    void activeChanged();
    void flickableChanged();

private Q_SLOTS:
    void activeFlickableChanged();
    void handlePress(const QPointF &position);
    void handleMove(const QPointF &position);
    void handleRelease();

private:
    Qt::Orientations directions() const;
    bool isAtEnd() const;
    void stopFiltering();

    QList<QObject *> m_data;
    QPointer<QQuickFlickable> m_flickable;
    QPointer<DeclarativeWindow> m_window;
    QPointF m_pressPosition;
    QPointF m_origin;
    qreal m_difference = 0;
    bool m_active = false;
    bool m_filtering = false;
    bool m_pressed = false;
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVEBOUNCEEFFECT_H
