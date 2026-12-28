// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVEQUICKSCROLLBUTTONBASE_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVEQUICKSCROLLBUTTONBASE_H

#include <QPointer>
#include <QQuickItem>
#include <QQuickWindow>
#include <silicacontrol.h>

// A button on top of a flickable. It only watches the presses, so flicking still works there.
class DeclarativeQuickScrollButtonBase : public Silica::Control
{
    Q_OBJECT
    Q_PROPERTY(bool pressed READ pressed NOTIFY pressedChanged)
    Q_PROPERTY(QQuickItem* flickable READ flickable WRITE setFlickable NOTIFY flickableChanged)

public:
    explicit DeclarativeQuickScrollButtonBase(QQuickItem *parent = nullptr);
    ~DeclarativeQuickScrollButtonBase() override;

    bool pressed() const { return m_pressed; }
    QQuickItem *flickable() const { return m_flickable; }
    void setFlickable(QQuickItem *flickable);

Q_SIGNALS:
    void pressedChanged();
    void flickableChanged();
    void clicked();

protected:
    bool eventFilter(QObject *watched, QEvent *event) override;
    void mousePressEvent(QMouseEvent *event) override { event->accept(); }
    void touchEvent(QTouchEvent *event) override { event->accept(); }

private:
    void updateWindow();
    void updateEnabled();
    void findPress(QTouchEvent *event);
    void press(const QPointF &position);
    void move(const QPointF &position);
    void release(const QPointF &position);
    void cancel();
    void setPressed(bool pressed);

    QPointer<QQuickItem> m_flickable;
    QPointer<QQuickWindow> m_window;
    QPointF m_pressPosition;
    int m_touchId = -1;
    bool m_tracking = false;
    bool m_pressed = false;
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVEQUICKSCROLLBUTTONBASE_H
