// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_SWIPEGESTUREAREA_H
#define SAILFISH_SILICA_PLUGIN_SWIPEGESTUREAREA_H

#include <QQuickItem>
#include <QPointF>

// Recognizes a swipe on itself or on its children and takes over the finger. Where a child holds
// it already, that needs the direction to be one of forceDirections.
class SwipeGestureArea : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(bool swipeEnabled READ swipeEnabled WRITE setSwipeEnabled NOTIFY swipeEnabledChanged)
    Q_PROPERTY(int thresholdX READ thresholdX WRITE setThresholdX NOTIFY thresholdXChanged)
    Q_PROPERTY(int thresholdY READ thresholdY WRITE setThresholdY NOTIFY thresholdYChanged)
    Q_PROPERTY(int swipeAmount READ swipeAmount NOTIFY swipeAmountChanged)
    Q_PROPERTY(bool gestureInProgress READ gestureInProgress NOTIFY gestureInProgressChanged)
    Q_PROPERTY(Direction direction READ direction NOTIFY directionChanged)
    Q_PROPERTY(Directions allowedDirections READ allowedDirections WRITE setAllowedDirections NOTIFY allowedDirectionsChanged)
    Q_PROPERTY(Directions forceDirections READ forceDirections WRITE setForceDirections NOTIFY forceDirectionsChanged)

public:
    enum Direction {
        DirectionNone = 0x00,
        DirectionLeft = 0x01,
        DirectionRight = 0x02,
        DirectionUp = 0x04,
        DirectionDown = 0x08,
        DirectionHorizontal = DirectionLeft | DirectionRight,
        DirectionVertical = DirectionUp | DirectionDown,
        DirectionAll = DirectionHorizontal | DirectionVertical
    };
    Q_ENUM(Direction)
    Q_DECLARE_FLAGS(Directions, Direction)
    Q_FLAG(Directions)

    explicit SwipeGestureArea(QQuickItem *parent = nullptr);

    bool swipeEnabled() const { return m_swipeEnabled; }
    void setSwipeEnabled(bool enabled);
    int thresholdX() const { return m_thresholdX; }
    void setThresholdX(int threshold);
    int thresholdY() const { return m_thresholdY; }
    void setThresholdY(int threshold);
    int swipeAmount() const { return m_swipeAmount; }
    bool gestureInProgress() const { return m_gestureInProgress; }
    Direction direction() const { return m_direction; }
    Directions allowedDirections() const { return m_allowedDirections; }
    void setAllowedDirections(Directions directions);
    Directions forceDirections() const { return m_forceDirections; }
    void setForceDirections(Directions directions);

    Q_INVOKABLE void endGesture();

Q_SIGNALS:
    void swipeEnabledChanged();
    void thresholdXChanged();
    void thresholdYChanged();
    void swipeAmountChanged();
    void gestureInProgressChanged();
    void directionChanged();
    void allowedDirectionsChanged();
    void forceDirectionsChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    bool childMouseEventFilter(QQuickItem *item, QEvent *event) override;

private:
    void startTracking(const QPoint &position);
    void track(const QPoint &position);
    QQuickItem *otherGrabber() const;

    bool m_swipeEnabled = true;
    int m_thresholdX;
    int m_thresholdY;
    int m_swipeAmount = 0;
    bool m_gestureInProgress = false;
    Direction m_direction = DirectionLeft;
    Directions m_allowedDirections = DirectionAll;
    Directions m_forceDirections = DirectionNone;
    QPoint m_origin;
    bool m_pressed = false;
    bool m_directionKnown = false;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(SwipeGestureArea::Directions)

#endif // SAILFISH_SILICA_PLUGIN_SWIPEGESTUREAREA_H
