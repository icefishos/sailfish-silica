// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativeunderline.h"
#include <QSGGeometry>
#include <QSGGeometryNode>
#include <QSGVertexColorMaterial>

DeclarativeUnderline::DeclarativeUnderline(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(QQuickItem::ItemHasContents, true);
}

void DeclarativeUnderline::setHorizontalAlignment(int alignment)
{
    if (m_horizontalAlignment != alignment) {
        m_horizontalAlignment = alignment;
        update();
        emit horizontalAlignmentChanged();
    }
}

void DeclarativeUnderline::setPrimaryColor(const QColor &color)
{
    if (m_primaryColor != color) {
        m_primaryColor = color;
        update();
        emit primaryColorChanged();
    }
}

void DeclarativeUnderline::setSecondaryColor(const QColor &color)
{
    if (m_secondaryColor != color) {
        m_secondaryColor = color;
        update();
        emit secondaryColorChanged();
    }
}

// A line that fades from the primary to the secondary colour away from its alignment.
QSGNode *DeclarativeUnderline::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    QSGGeometryNode *node = static_cast<QSGGeometryNode *>(oldNode);
    if (!node) {
        node = new QSGGeometryNode;
        QSGGeometry *geometry = new QSGGeometry(QSGGeometry::defaultAttributes_ColoredPoint2D(), 6);
        geometry->setDrawingMode(QSGGeometry::DrawTriangleStrip);
        node->setGeometry(geometry);
        QSGVertexColorMaterial *material = new QSGVertexColorMaterial;
        material->setFlag(QSGMaterial::Blending);
        node->setMaterial(material);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
    }

    const QColor between = QColor::fromRgbF((m_primaryColor.redF() + m_secondaryColor.redF()) / 2,
                                            (m_primaryColor.greenF() + m_secondaryColor.greenF()) / 2,
                                            (m_primaryColor.blueF() + m_secondaryColor.blueF()) / 2,
                                            (m_primaryColor.alphaF() + m_secondaryColor.alphaF()) / 2);
    QColor colors[3] = { m_secondaryColor, m_primaryColor, m_secondaryColor };
    if (m_horizontalAlignment == Qt::AlignLeft) {
        colors[0] = m_primaryColor;
        colors[1] = between;
    } else if (m_horizontalAlignment == Qt::AlignRight) {
        colors[1] = between;
        colors[2] = m_primaryColor;
    }

    const QRectF rect = boundingRect();
    QSGGeometry::ColoredPoint2D *vertices = node->geometry()->vertexDataAsColoredPoint2D();
    for (int i = 0; i < 3; ++i) {
        const QRgb color = qPremultiply(colors[i].rgba());
        const float x = rect.left() + rect.width() * i / 2;
        vertices[2 * i].set(x, rect.top(), qRed(color), qGreen(color), qBlue(color), qAlpha(color));
        vertices[2 * i + 1].set(x, rect.bottom(), qRed(color), qGreen(color), qBlue(color), qAlpha(color));
    }

    node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
    return node;
}
