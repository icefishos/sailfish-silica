// SPDX-License-Identifier: LGPL-2.1-only

#include "backgroundrectangle.h"

#include <QSGFlatColorMaterial>
#include <QSGGeometryNode>

BackgroundRectangle::BackgroundRectangle(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void BackgroundRectangle::setColor(const QColor &color)
{
    if (m_color != color) {
        m_color = color;
        emit colorChanged();
        update();
    }
}

QSGNode *BackgroundRectangle::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<QSGGeometryNode *>(oldNode);
    const QRectF rect = boundingRect();
    if (rect.width() <= 0 || rect.height() <= 0) {
        delete node;
        return nullptr;
    }

    if (!node) {
        node = new QSGGeometryNode;
        node->setGeometry(new QSGGeometry(QSGGeometry::defaultAttributes_Point2D(), 4));
        node->setMaterial(new QSGFlatColorMaterial);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
    }
    QSGGeometry::updateRectGeometry(node->geometry(), rect);

    // A translucent colour replaces what is below, so the window itself becomes translucent.
    auto *material = static_cast<QSGFlatColorMaterial *>(node->material());
    material->setColor(m_color);
    material->setFlag(QSGMaterial::Blending, false);
    node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
    return node;
}
