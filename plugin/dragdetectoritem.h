// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DRAGDETECTORITEM_H
#define SAILFISH_SILICA_PLUGIN_DRAGDETECTORITEM_H

#include <QPointF>
#include <QPointer>
#include <QQuickItem>

// Watches the drags in its children, and tells when they go where the flickable cannot follow
// because it is at its end.
class DragDetectorItem : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(QQuickItem* flickable READ flickable WRITE setFlickable NOTIFY flickableChanged)
    Q_PROPERTY(bool horizontalDragUnused READ horizontalDragUnused NOTIFY horizontalDragUnusedChanged)
    Q_PROPERTY(bool verticalDragUnused READ verticalDragUnused NOTIFY verticalDragUnusedChanged)

public:
    explicit DragDetectorItem(QQuickItem *parent = nullptr);

    QQuickItem* flickable() const { return m_flickable; }
    void setFlickable(QQuickItem *flickable);
    bool horizontalDragUnused() const { return m_horizontalDragUnused; }
    bool verticalDragUnused() const { return m_verticalDragUnused; }

    Q_INVOKABLE void reset();

Q_SIGNALS:
    void flickableChanged();
    void horizontalDragUnusedChanged();
    void verticalDragUnusedChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override { handleMouse(event); }
    void mouseMoveEvent(QMouseEvent *event) override { handleMouse(event); }
    void mouseReleaseEvent(QMouseEvent *event) override { handleMouse(event); }
    void mouseUngrabEvent() override { reset(); }
    bool childMouseEventFilter(QQuickItem *item, QEvent *event) override;

private:
    void handleMouse(QMouseEvent *event);
    void setHorizontalDragUnused(bool unused);
    void setVerticalDragUnused(bool unused);

    QPointer<QQuickItem> m_flickable;
    QPointF m_pressPosition;
    bool m_horizontalDragUnused = false;
    bool m_verticalDragUnused = false;
};

#endif // SAILFISH_SILICA_PLUGIN_DRAGDETECTORITEM_H
