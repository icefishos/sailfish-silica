// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_PAGEDVIEW_H
#define SAILFISH_SILICA_PLUGIN_PAGEDVIEW_H

#include <silicacontrol.h>

#include <QEasingCurve>
#include <QElapsedTimer>
#include <QPointer>
#include <QQmlComponent>
#include <QVariantAnimation>
#include <QVector>
#include <private/qqmlchangeset_p.h>
#include <private/qquickitemchangelistener_p.h>

class QQmlDelegateModel;
class QQmlInstanceModel;
class PagedViewAttached;

// Shows one item of a model at a time and moves between them by swiping, as the tabs do.
class PagedView : public Silica::Control, private QQuickItemChangeListener
{
    Q_OBJECT
    Q_PROPERTY(QVariant model READ model WRITE setModel NOTIFY modelChanged)
    Q_PROPERTY(QQmlComponent *delegate READ delegate WRITE setDelegate NOTIFY delegateChanged)
    Q_PROPERTY(Direction direction READ direction WRITE setDirection NOTIFY directionChanged)
    Q_PROPERTY(HorizontalAlignment horizontalAlignment READ horizontalAlignment WRITE setHorizontalAlignment NOTIFY horizontalAlignmentChanged)
    Q_PROPERTY(VerticalAlignment verticalAlignment READ verticalAlignment WRITE setVerticalAlignment NOTIFY verticalAlignmentChanged)
    Q_PROPERTY(WrapMode wrapMode READ wrapMode WRITE setWrapMode NOTIFY wrapModeChanged)
    Q_PROPERTY(qreal horizontalSpacing READ horizontalSpacing WRITE setHorizontalSpacing NOTIFY horizontalSpacingChanged)
    Q_PROPERTY(qreal verticalSpacing READ verticalSpacing WRITE setVerticalSpacing NOTIFY verticalSpacingChanged)
    Q_PROPERTY(QQuickItem *contentItem READ contentItem CONSTANT)
    Q_PROPERTY(QQuickItem *currentItem READ currentItem NOTIFY currentItemChanged)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged)
    Q_PROPERTY(int count READ count NOTIFY countChanged)
    Q_PROPERTY(bool interactive READ interactive WRITE setInteractive NOTIFY interactiveChanged)
    Q_PROPERTY(int dragThreshold READ dragThreshold WRITE setDragThreshold NOTIFY dragThresholdChanged)
    Q_PROPERTY(int moveDragThreshold READ moveDragThreshold WRITE setMoveDragThreshold NOTIFY moveDragThresholdChanged)
    Q_PROPERTY(bool dragging READ dragging NOTIFY draggingChanged)
    Q_PROPERTY(bool moving READ moving NOTIFY movingChanged)
    Q_PROPERTY(int moveDuration READ moveDuration WRITE setMoveDuration NOTIFY moveDurationChanged)
    Q_PROPERTY(int cacheSize READ cacheSize WRITE setCacheSize NOTIFY cacheSizeChanged)
    Q_PROPERTY(QList<QObject*> exposedItems READ exposedItems NOTIFY exposedItemsChanged)

public:
    enum Direction {
        LeftToRight,
        RightToLeft,
        TopToBottom,
        BottomToTop
    };
    Q_ENUM(Direction)

    enum HorizontalAlignment {
        AlignLeft = Qt::AlignLeft,
        AlignHCenter = Qt::AlignHCenter,
        AlignRight = Qt::AlignRight
    };
    Q_ENUM(HorizontalAlignment)

    enum VerticalAlignment {
        AlignTop = Qt::AlignTop,
        AlignVCenter = Qt::AlignVCenter,
        AlignBottom = Qt::AlignBottom
    };
    Q_ENUM(VerticalAlignment)

    enum WrapMode {
        NoWrap = 0x00,
        WrapBegin = 0x01,
        WrapEnd = 0x02,
        Wrap = WrapBegin | WrapEnd
    };
    Q_ENUM(WrapMode)

    enum Transition {
        Animated,
        Immediate
    };
    Q_ENUM(Transition)

    explicit PagedView(QQuickItem *parent = nullptr);
    ~PagedView() override;

    QVariant model() const { return m_modelVariant; }
    void setModel(const QVariant &model);
    QQmlComponent *delegate() const { return m_delegate; }
    void setDelegate(QQmlComponent *delegate);
    Direction direction() const { return m_direction; }
    void setDirection(Direction direction);
    HorizontalAlignment horizontalAlignment() const { return m_horizontalAlignment; }
    void setHorizontalAlignment(HorizontalAlignment alignment);
    VerticalAlignment verticalAlignment() const { return m_verticalAlignment; }
    void setVerticalAlignment(VerticalAlignment alignment);
    WrapMode wrapMode() const { return m_wrapMode; }
    void setWrapMode(WrapMode mode);
    qreal horizontalSpacing() const { return m_horizontalSpacing; }
    void setHorizontalSpacing(qreal spacing);
    qreal verticalSpacing() const { return m_verticalSpacing; }
    void setVerticalSpacing(qreal spacing);
    QQuickItem *contentItem() const { return m_contentItem; }
    QQuickItem *currentItem() const { return m_currentItem; }
    int currentIndex() const { return m_currentIndex; }
    void setCurrentIndex(int index) { moveTo(index, Animated); }
    int count() const { return m_count; }
    bool interactive() const { return m_interactive; }
    void setInteractive(bool interactive);
    int dragThreshold() const { return m_dragThreshold; }
    void setDragThreshold(int threshold);
    int moveDragThreshold() const { return m_moveDragThreshold; }
    void setMoveDragThreshold(int threshold);
    bool dragging() const { return m_dragging; }
    bool moving() const { return m_moving; }
    int moveDuration() const { return m_moveDuration; }
    void setMoveDuration(int duration);
    int cacheSize() const { return m_cacheSize; }
    void setCacheSize(int size);
    QList<QObject *> exposedItems() const;

    Q_INVOKABLE void moveTo(int index, Transition transition = Animated);
    Q_INVOKABLE QQuickItem *itemAt(int index) const;

    static PagedViewAttached *qmlAttachedProperties(QObject *object);

Q_SIGNALS:
    void modelChanged();
    void delegateChanged();
    void directionChanged();
    void horizontalAlignmentChanged();
    void verticalAlignmentChanged();
    void wrapModeChanged();
    void horizontalSpacingChanged();
    void verticalSpacingChanged();
    void currentItemChanged();
    void currentIndexChanged();
    void countChanged();
    void interactiveChanged();
    void dragThresholdChanged();
    void moveDragThresholdChanged();
    void draggingChanged();
    void movingChanged();
    void moveDurationChanged();
    void cacheSizeChanged();
    void distanceChanged();
    void exposedItemsChanged();

protected:
    void componentComplete() override;
    void updatePolish() override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void mousePressEvent(QMouseEvent *event) override;
    void mouseMoveEvent(QMouseEvent *event) override;
    void mouseReleaseEvent(QMouseEvent *event) override;
    void mouseUngrabEvent() override;
    bool childMouseEventFilter(QQuickItem *item, QEvent *event) override;

private:
    struct CachedItem {
        QQuickItem *item;
        int index;
    };

    void itemGeometryChanged(QQuickItem *item, QQuickGeometryChange change, const QRectF &oldGeometry) override;

    // Model
    void createdItem(int index, QObject *object);
    void initItem(int index, QObject *object);
    void modelUpdated(const QQmlChangeSet &changes, bool reset);
    QQuickItem *acquireItem(int index);
    void releaseItem(QQuickItem *item);
    void releaseAll();
    void releaseCache();
    void cacheItem(int index);
    void applyChanges();

    // Layout
    void updateItems();
    void updateCache();
    void updatePositions();
    void positionItem(QQuickItem *item, qreal offset);
    void updateAttached(QQuickItem *item);
    bool isVertical(Direction direction) const { return direction >= TopToBottom; }
    bool isReversed() const { return m_moveDirection == RightToLeft || m_moveDirection == BottomToTop; }
    qreal extent() const;
    qreal dragLimit() const;
    qreal nextItemOffset() const;
    void setDistance(qreal distance);

    // Movement
    bool startPress(QMouseEvent *event);
    void drag(QMouseEvent *event);
    void dragTo(qreal distance);
    void endDrag(QMouseEvent *event);
    void replaceCurrentItem(QQuickItem *item, bool forward, bool animate);
    void startMove(int duration, qreal velocity, qreal slideDistance);
    void updateMove(qreal progress);
    void stopAnimation();
    void finishMove();
    void setMoving(bool moving);
    qint64 timestamp(QMouseEvent *event) const;
    qreal alongAxis(const QPointF &point) const { return isVertical(m_moveDirection) ? point.y() : point.x(); }

    QVariant m_modelVariant = QVariant::fromValue(0);
    bool m_modelSet = false;
    QPointer<QQmlInstanceModel> m_model;
    QQmlDelegateModel *m_delegateModel = nullptr;
    QPointer<QQmlComponent> m_delegate;
    QQmlChangeSet m_changes;
    QVector<CachedItem> m_cache;
    QQuickItem *m_contentItem;
    QQuickItem *m_currentItem = nullptr;
    QQuickItem *m_nextItem = nullptr;  // The one coming in, or on its way out

    Direction m_direction = LeftToRight;
    Direction m_moveDirection = LeftToRight;
    HorizontalAlignment m_horizontalAlignment = AlignHCenter;
    VerticalAlignment m_verticalAlignment = AlignVCenter;
    WrapMode m_wrapMode = Wrap;
    qreal m_horizontalSpacing = 0;
    qreal m_verticalSpacing = 0;
    int m_currentIndex = 0;
    int m_count = 0;
    int m_cacheSize = 5;
    int m_dragThreshold;
    int m_moveDragThreshold;
    int m_moveDuration = 300;

    QVariantAnimation m_animation;
    QEasingCurve m_easing;
    qreal m_deceleration;
    qreal m_distance = 0;       // Of the current item from its place
    qreal m_startDistance = 0;
    qreal m_slideDistance = 0;
    qreal m_velocity = 0;

    QElapsedTimer m_timer;
    QPointF m_pressPosition;
    QPointF m_lastPosition;
    qint64 m_lastTimestamp = 0;
    QVector<qreal> m_velocities;

    bool m_interactive = true;
    bool m_pressed = false;
    bool m_dragging = false;
    bool m_moving = false;
    bool m_forward = true;
    bool m_creatingCurrentItem = false;
    bool m_incubating = false;
    bool m_hadModel = false;
    bool m_itemsDirty = false;
    bool m_sizeDirty = false;
};

class PagedViewAttached : public QObject
{
    Q_OBJECT
    Q_PROPERTY(PagedView::Direction direction READ direction WRITE setDirection RESET resetDirection NOTIFY directionChanged)
    Q_PROPERTY(PagedView *view READ view NOTIFY viewChanged)
    Q_PROPERTY(qreal contentWidth READ contentWidth NOTIFY contentWidthChanged)
    Q_PROPERTY(qreal contentHeight READ contentHeight NOTIFY contentHeightChanged)
    Q_PROPERTY(bool isCurrentItem READ isCurrentItem NOTIFY currentItemChanged)
    Q_PROPERTY(bool exposed READ exposed NOTIFY exposedChanged)

public:
    explicit PagedViewAttached(QQuickItem *item);

    PagedView::Direction direction() const { return m_direction; }
    void setDirection(PagedView::Direction direction);
    void resetDirection();
    PagedView *view() const { return m_view; }
    qreal contentWidth() const { return m_contentSize.width(); }
    qreal contentHeight() const { return m_contentSize.height(); }
    bool isCurrentItem() const { return m_isCurrentItem; }
    bool exposed() const { return m_exposed; }

Q_SIGNALS:
    void directionChanged();
    void viewChanged();
    void contentWidthChanged();
    void contentHeightChanged();
    void currentItemChanged();
    void exposedChanged();

private:
    friend class PagedView;

    void setView(PagedView *view);
    void setContentSize(const QSizeF &size);
    void setCurrentItem(bool current);
    void setExposed(bool exposed);
    void inheritDirection(PagedView::Direction direction);

    QPointer<PagedView> m_view;
    QSizeF m_contentSize;
    PagedView::Direction m_direction = PagedView::LeftToRight;
    bool m_explicitDirection = false;
    bool m_isCurrentItem = false;
    bool m_exposed = false;
};

QML_DECLARE_TYPEINFO(PagedView, QML_HAS_ATTACHED_PROPERTIES)

#endif // SAILFISH_SILICA_PLUGIN_PAGEDVIEW_H
