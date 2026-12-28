// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVEDIMMEDREGION_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVEDIMMEDREGION_H

#include <QColor>
#include <QPointer>
#include <QQmlListProperty>
#include <QRectF>
#include <QSet>

#include "silicaitem.h"

// Fills an area of the target with a colour, except where the excluded items are.
class DeclarativeDimmedRegion : public Silica::Item
{
    Q_OBJECT
    Q_PROPERTY(QColor color READ color WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(QRectF area READ area WRITE setArea NOTIFY areaChanged)
    Q_PROPERTY(QQuickItem* target READ target WRITE setTarget NOTIFY targetChanged)
    Q_PROPERTY(QQmlListProperty<QQuickItem> exclude READ excludeList)

public:
    explicit DeclarativeDimmedRegion(QQuickItem *parent = nullptr);

    QColor color() const { return m_color; }
    void setColor(const QColor &color);
    QRectF area() const { return m_area; }
    void setArea(const QRectF &area);
    QQuickItem *target() const { return m_target; }
    void setTarget(QQuickItem *target);
    QQmlListProperty<QQuickItem> excludeList();

Q_SIGNALS:
    void colorChanged();
    void areaChanged();
    void targetChanged();

public Q_SLOTS:
    void updateRegion();

protected:
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;
    void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override;

private Q_SLOTS:
    void watchedItemDestroyed(QObject *item);

private:
    static void appendExclude(QQmlListProperty<QQuickItem> *property, QQuickItem *item);
    static int excludeCount(QQmlListProperty<QQuickItem> *property);
    static QQuickItem *excludeAt(QQmlListProperty<QQuickItem> *property, int index);
    static void clearExclude(QQmlListProperty<QQuickItem> *property);

    void watch(QQuickItem *item);
    void rewatch();

    QColor m_color;
    QRectF m_area;
    QQuickItem *m_target = nullptr;
    QList<QQuickItem *> m_excluded;
    QSet<QObject *> m_watched;
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVEDIMMEDREGION_H
