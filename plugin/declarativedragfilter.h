// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVEDRAGFILTER_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVEDRAGFILTER_H

#include <QEvent>
#include <QPointF>
#include <QPointer>
#include <QQuickItem>

class DeclarativeWindow;

// Tells a pressed item when the finger has gone too far for a click, or is where swipes from
// the edge of the screen begin.
class DeclarativeDragFilter : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool canceled READ canceled NOTIFY canceledChanged)
    Q_PROPERTY(qreal screenMargin READ screenMargin WRITE setScreenMargin NOTIFY screenMarginChanged)
    Q_PROPERTY(Qt::Orientations orientations READ orientations WRITE setOrientations NOTIFY orientationsChanged)

public:
    explicit DeclarativeDragFilter(QObject *parent = nullptr);
    ~DeclarativeDragFilter() override;

    bool canceled() const { return m_canceled; }
    qreal screenMargin() const { return m_screenMargin; }
    void setScreenMargin(qreal margin);
    Qt::Orientations orientations() const { return m_orientations; }
    void setOrientations(Qt::Orientations orientations);

    Q_INVOKABLE void begin(qreal x, qreal y);
    Q_INVOKABLE void end();
    Q_INVOKABLE void cancelClick();

    static DeclarativeDragFilter *qmlAttachedProperties(QObject *obj);

Q_SIGNALS:
    void canceledChanged();
    void screenMarginChanged();
    void orientationsChanged();

protected:
    bool eventFilter(QObject *obj, QEvent *event) override;

private:
    void setCanceled(bool canceled);
    bool isInScreenMargin(const QPointF &position) const;
    bool isDrag(const QPointF &position) const;

    QPointer<DeclarativeWindow> m_window;
    QPointF m_pressPosition;
    qreal m_screenMargin = 0;
    Qt::Orientations m_orientations = Qt::Horizontal | Qt::Vertical;
    bool m_canceled = false;
};

QML_DECLARE_TYPEINFO(DeclarativeDragFilter, QML_HAS_ATTACHED_PROPERTIES)

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVEDRAGFILTER_H
