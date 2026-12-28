// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_AUTOSCROLL_H
#define SAILFISH_SILICA_PLUGIN_AUTOSCROLL_H

#include <QList>
#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <QRectF>
#include <private/qquickitemchangelistener_p.h>

class AutoScrollController;

// Keeps an item, or the cursor in it, visible in the flickable around it.
// Nested ones form a tree: the innermost is made visible first.
class AutoScroll : public QObject, public QQuickItemChangeListener
{
    Q_OBJECT
    Q_PROPERTY(bool keepVisible READ keepVisible WRITE setKeepVisible NOTIFY keepVisibleChanged)
    Q_PROPERTY(bool restorePosition READ restorePosition WRITE setRestorePosition NOTIFY restorePositionChanged)
    Q_PROPERTY(bool modal READ modal WRITE setModal NOTIFY modalChanged)
    Q_PROPERTY(bool animated READ animated WRITE setAnimated NOTIFY animatedChanged)
    Q_PROPERTY(bool hasCursor READ hasCursor NOTIFY hasCursorChanged)
    Q_PROPERTY(QRectF cursorRectangle READ cursorRectangle WRITE setCursorRectangle RESET resetCursorRectangle NOTIFY cursorRectangleChanged)

public:
    AutoScroll(QQuickItem *item, Qt::Orientation orientation);
    ~AutoScroll() override;

    bool keepVisible() const { return m_keepVisible; }
    void setKeepVisible(bool keepVisible);
    bool restorePosition() const { return m_restorePosition; }
    void setRestorePosition(bool restorePosition);
    bool modal() const { return m_modal; }
    void setModal(bool modal);
    bool animated() const { return m_animated; }
    void setAnimated(bool animated);
    bool hasCursor() const { return m_hasCursor; }
    QRectF cursorRectangle() const { return m_cursorRectangle; }
    void setCursorRectangle(const QRectF &rectangle);
    void resetCursorRectangle();

    Q_INVOKABLE void fixup();
    Q_INVOKABLE void scroll();

    QQuickItem *item() const { return m_item; }
    Qt::Orientation orientation() const { return m_orientation; }
    // The position the content needs, starting from the given one.
    qreal scrolledPosition(qreal position, qreal startPosition, bool cursorMoved, bool itemMoved) const;

Q_SIGNALS:
    void keepVisibleChanged();
    void restorePositionChanged();
    void modalChanged();
    void animatedChanged();
    void hasCursorChanged();
    void cursorRectangleChanged();

protected:
    void itemGeometryChanged(QQuickItem *item, QQuickGeometryChange change, const QRectF &oldGeometry) override;
    void itemVisibilityChanged(QQuickItem *item) override;
    void itemParentChanged(QQuickItem *item, QQuickItem *parent) override;
    void itemDestroyed(QQuickItem *item) override;

    qreal m_marginBefore = 0;
    qreal m_marginAfter = 0;

private:
    friend class AutoScrollController;

    AutoScroll *attachedTo(QQuickItem *item) const;
    AutoScrollController *flickableController(QQuickItem *item) const;
    AutoScrollController *controller() const;
    QList<AutoScroll *> &siblings();
    void updateController(bool scrollToItem);
    void schedule(bool animated);

    QPointer<QQuickItem> m_item;
    AutoScroll *m_parent = nullptr;
    QList<AutoScroll *> m_children;
    // Set for the outermost ones only
    QPointer<AutoScrollController> m_controller;
    QRectF m_cursorRectangle;
    Qt::Orientation m_orientation;
    bool m_keepVisible = false;
    bool m_restorePosition = false;
    bool m_modal = false;
    bool m_animated = true;
    bool m_hasCursor = false;
};

#endif // SAILFISH_SILICA_PLUGIN_AUTOSCROLL_H
