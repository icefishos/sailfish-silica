// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVETOUCHBLOCKER_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVETOUCHBLOCKER_H

#include <QPointer>
#include <QQuickItem>

// Swallows the touches on itself, and those meant for the target item.
class DeclarativeTouchBlocker : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(QQuickItem* target READ target WRITE setTarget NOTIFY targetChanged)

public:
    explicit DeclarativeTouchBlocker(QQuickItem *parent = nullptr);

    QQuickItem* target() const { return m_target; }
    void setTarget(QQuickItem *target);

    bool eventFilter(QObject *object, QEvent *event) override;

Q_SIGNALS:
    void targetChanged();

protected:
    void mousePressEvent(QMouseEvent *event) override { event->accept(); }
    void mouseMoveEvent(QMouseEvent *event) override { event->accept(); }
    void mouseReleaseEvent(QMouseEvent *event) override { event->accept(); }
    void mouseDoubleClickEvent(QMouseEvent *event) override { event->accept(); }
    void touchEvent(QTouchEvent *event) override { event->accept(); }

private:
    QPointer<QQuickItem> m_target;
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVETOUCHBLOCKER_H
