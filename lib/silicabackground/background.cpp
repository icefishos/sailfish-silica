// SPDX-License-Identifier: LGPL-2.1-only

#include "background_p.h"

#include <QSGNode>

namespace Sailfish { namespace Silica { namespace Background {

Background::Background(QQuickItem *parent)
    : ::Silica::Item(parent)
{
    setFlag(ItemHasContents, true);
}

Background::~Background()
{
    if (m_material && isVisible()) {
        m_material->releaseVisible();
    }
}

void Background::setMaterial(Material *material)
{
    if (m_material == material) {
        return;
    }

    if (m_material) {
        if (isVisible()) {
            m_material->releaseVisible();
        }
        disconnect(m_material, &QObject::destroyed, this, &Background::materialDestroyed);
        disconnect(m_material, &Material::materialChanged, this, &QQuickItem::update);
    }

    m_material = material;
    m_materialChanged = true;

    if (m_material) {
        if (isVisible()) {
            m_material->addVisible();
        }
        connect(m_material, &QObject::destroyed, this, &Background::materialDestroyed);
        connect(m_material, &Material::materialChanged, this, &QQuickItem::update);
    }

    emit materialChanged();
    update();
}

void Background::setPatternItem(QQuickItem *item)
{
    if (m_patternItem == item) {
        return;
    }
    if (m_patternItem) {
        disconnect(m_patternItem, &QObject::destroyed, this, &Background::patternItemDestroyed);
    }
    m_patternItem = item;
    if (m_patternItem) {
        connect(m_patternItem, &QObject::destroyed, this, &Background::patternItemDestroyed);
    }
    emit patternItemChanged();
    update();
}

void Background::setSourceItem(QQuickItem *item)
{
    if (m_sourceItem == item) {
        return;
    }
    if (m_sourceItem) {
        disconnect(m_sourceItem, &QObject::destroyed, this, &Background::sourceItemDestroyed);
    }
    m_sourceItem = item;
    if (m_sourceItem) {
        connect(m_sourceItem, &QObject::destroyed, this, &Background::sourceItemDestroyed);
    }
    emit sourceItemChanged();
    update();
}

void Background::setTransformItem(QQuickItem *item)
{
    if (m_transformItem == item) {
        return;
    }
    if (m_transformItem) {
        disconnect(m_transformItem, &QObject::destroyed, this, &Background::transformItemDestroyed);
    }
    m_transformItem = item;
    if (m_transformItem) {
        connect(m_transformItem, &QObject::destroyed, this, &Background::transformItemDestroyed);
    }
    emit transformItemChanged();
}

void Background::setRadius(qreal radius)
{
    if (m_radius != radius) {
        m_radius = radius;
        emit radiusChanged();
        update();
    }
}

void Background::setRoundedCorners(Corners::Flags corners)
{
    if (m_roundedCorners != corners) {
        m_roundedCorners = corners;
        emit roundedCornersChanged();
        update();
    }
}

void Background::setFillMode(FillMode mode)
{
    if (m_fillMode != mode) {
        m_fillMode = mode;
        emit fillModeChanged();
        update();
    }
}

void Background::itemChange(ItemChange change, const ItemChangeData &data)
{
    ::Silica::Item::itemChange(change, data);

    if (change == ItemVisibleHasChanged && m_material) {
        if (data.boolValue) {
            m_material->addVisible();
        } else {
            m_material->releaseVisible();
        }
    }
}

QSGNode *Background::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    if (m_materialChanged) {
        m_materialChanged = false;
        delete oldNode;
        oldNode = nullptr;
    }

    if (m_material) {
        return m_material->updatePaintNode(oldNode, this);
    }

    delete oldNode;
    return nullptr;
}

void Background::materialDestroyed()
{
    m_material = nullptr;
    emit materialChanged();
    update();
}

void Background::patternItemDestroyed()
{
    m_patternItem = nullptr;
    emit patternItemChanged();
    update();
}

void Background::sourceItemDestroyed()
{
    m_sourceItem = nullptr;
    emit sourceItemChanged();
    update();
}

void Background::transformItemDestroyed()
{
    m_transformItem = nullptr;
    emit transformItemChanged();
    update();
}

}}}
