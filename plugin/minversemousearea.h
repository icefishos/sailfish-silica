// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_MINVERSEMOUSEAREA_H
#define SAILFISH_SILICA_PLUGIN_MINVERSEMOUSEAREA_H

#include <QHash>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>
#include <QTouchEvent>

// Reports presses and clicks outside of its area. With stealPress nobody else gets them.
class MInverseMouseArea : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(bool stealPress READ stealPress WRITE setStealPress NOTIFY stealPressChanged)

public:
    explicit MInverseMouseArea(QQuickItem *parent = nullptr);

    bool enabled() const { return m_enabled; }
    void setEnabled(bool enabled);
    bool stealPress() const { return m_stealPress; }
    void setStealPress(bool steal);

    Q_INVOKABLE void cancelTouch();

    bool eventFilter(QObject *object, QEvent *event) override;

Q_SIGNALS:
    void pressedOutside(int mouseX, int mouseY);
    void clickedOutside(int mouseX, int mouseY);
    void enabledChanged();
    void stealPressChanged();

protected:
    void itemChange(ItemChange change, const ItemChangeData &data) override;

private:
    void reset();
    bool handleTouch(QTouchEvent *event);
    bool isOutside(const QPointF &scenePosition) const;
    bool isCoveredByWindow(const QTouchEvent *event) const;
    void passOnOtherPoints(const QTouchEvent *event);

    QPointer<QQuickWindow> m_window;
    QHash<int, QPointF> m_points;   // Fingers that went down outside, and where
    QPointF m_pressPosition;
    bool m_enabled = true;
    bool m_stealPress = false;
    bool m_pressed = false;
    bool m_stealing = false;
    bool m_ignoring = false;
    bool m_sending = false;
};

#endif // SAILFISH_SILICA_PLUGIN_MINVERSEMOUSEAREA_H
