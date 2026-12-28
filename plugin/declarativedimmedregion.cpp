// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativedimmedregion.h"

#include <QRegion>
#include <QSGFlatColorMaterial>
#include <QSGGeometryNode>

namespace {

// QRegion has whole numbers only, so it gets the coordinates in parts of a pixel.
const int Precision = 256;

QRect toFixed(const QRectF &rect)
{
    return QRect(int(rect.x() * Precision), int(rect.y() * Precision),
                 int(rect.width() * Precision), int(rect.height() * Precision));
}

} // namespace

DeclarativeDimmedRegion::DeclarativeDimmedRegion(QQuickItem *parent)
    : Silica::Item(parent)
{
    setFlag(ItemHasContents);
}

void DeclarativeDimmedRegion::setColor(const QColor &color)
{
    if (m_color != color) {
        m_color = color;
        update();
        emit colorChanged();
    }
}

void DeclarativeDimmedRegion::setArea(const QRectF &area)
{
    if (m_area != area) {
        m_area = area;
        update();
        emit areaChanged();
    }
}

void DeclarativeDimmedRegion::setTarget(QQuickItem *target)
{
    if (m_target == target)
        return;
    m_target = target;
    rewatch();
    if (m_target)
        setVisible(true);
    update();
    emit targetChanged();
}

QQmlListProperty<QQuickItem> DeclarativeDimmedRegion::excludeList()
{
    return QQmlListProperty<QQuickItem>(this, nullptr, appendExclude, excludeCount, excludeAt, clearExclude);
}

void DeclarativeDimmedRegion::appendExclude(QQmlListProperty<QQuickItem> *property, QQuickItem *item)
{
    auto *region = static_cast<DeclarativeDimmedRegion *>(property->object);
    if (item) {
        region->m_excluded.append(item);
        region->watch(item);
        region->update();
    }
}

int DeclarativeDimmedRegion::excludeCount(QQmlListProperty<QQuickItem> *property)
{
    return static_cast<DeclarativeDimmedRegion *>(property->object)->m_excluded.count();
}

QQuickItem *DeclarativeDimmedRegion::excludeAt(QQmlListProperty<QQuickItem> *property, int index)
{
    return static_cast<DeclarativeDimmedRegion *>(property->object)->m_excluded.value(index);
}

void DeclarativeDimmedRegion::clearExclude(QQmlListProperty<QQuickItem> *property)
{
    auto *region = static_cast<DeclarativeDimmedRegion *>(property->object);
    region->m_excluded.clear();
    region->rewatch();
    region->update();
}

void DeclarativeDimmedRegion::updateRegion()
{
    update();
}

// The place of an item also changes when one of the items around it moves.
void DeclarativeDimmedRegion::watch(QQuickItem *item)
{
    for (; item; item = item->parentItem()) {
        if (m_watched.contains(item))
            continue;
        m_watched.insert(item);
        connect(item, &QQuickItem::xChanged, this, &DeclarativeDimmedRegion::updateRegion);
        connect(item, &QQuickItem::yChanged, this, &DeclarativeDimmedRegion::updateRegion);
        connect(item, &QQuickItem::widthChanged, this, &DeclarativeDimmedRegion::updateRegion);
        connect(item, &QQuickItem::heightChanged, this, &DeclarativeDimmedRegion::updateRegion);
        connect(item, &QObject::destroyed, this, &DeclarativeDimmedRegion::watchedItemDestroyed);
    }
}

void DeclarativeDimmedRegion::rewatch()
{
    for (QObject *item : qAsConst(m_watched))
        disconnect(item, nullptr, this, nullptr);
    m_watched.clear();
    if (m_target)
        watch(m_target);
    for (QQuickItem *item : qAsConst(m_excluded))
        watch(item);
}

void DeclarativeDimmedRegion::watchedItemDestroyed(QObject *item)
{
    m_watched.remove(item);
    m_excluded.removeAll(static_cast<QQuickItem *>(item));
    if (m_target == item) {
        m_target = nullptr;
        setVisible(false);
    }
    update();
}

void DeclarativeDimmedRegion::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    Silica::Item::geometryChanged(newGeometry, oldGeometry);
    update();
}

QSGNode *DeclarativeDimmedRegion::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGGeometryNode *>(oldNode);
    QRegion region;
    if (width() > 0 && height() > 0) {
        region = QRegion(toFixed(m_target ? mapRectFromItem(m_target, m_area) : m_area).normalized());
        for (QQuickItem *item : qAsConst(m_excluded))
            region -= toFixed(mapRectFromItem(item, item->boundingRect()));
    }
    if (region.isEmpty()) {
        delete node;
        return nullptr;
    }

    if (!node) {
        node = new QSGGeometryNode;
        auto *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), 0);
        geometry->setDrawingMode(QSGGeometry::DrawTriangles);
        node->setGeometry(geometry);
        node->setMaterial(new QSGFlatColorMaterial);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
    }

    auto *material = static_cast<QSGFlatColorMaterial *>(node->material());
    if (material->color() != m_color) {
        material->setColor(m_color);
        node->markDirty(QSGNode::DirtyMaterial);
    }

    QSGGeometry *geometry = node->geometry();
    geometry->allocate(region.rectCount() * 6);
    QSGGeometry::Point2D *vertex = geometry->vertexDataAsPoint2D();
    for (const QRect &rect : region) {
        const float left = float(rect.x()) / Precision;
        const float top = float(rect.y()) / Precision;
        const float right = float(rect.x() + rect.width()) / Precision;
        const float bottom = float(rect.y() + rect.height()) / Precision;
        (vertex++)->set(left, top);
        (vertex++)->set(right, top);
        (vertex++)->set(left, bottom);
        (vertex++)->set(right, top);
        (vertex++)->set(right, bottom);
        (vertex++)->set(left, bottom);
    }
    node->markDirty(QSGNode::DirtyGeometry);
    return node;
}
