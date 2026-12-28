// SPDX-License-Identifier: LGPL-2.1-only

#include "tiledtexture.h"

#include <QImage>
#include <QQuickItem>
#include <QQuickWindow>
#include <private/qquickpixmapcache_p.h>

void TiledTexture::setImage(QQuickItem *item, const QQuickPixmap &image)
{
    // Repeating does not work inside an atlas, which createTextureFromImage() avoids by default.
    QImage pixels = image.isReady() ? image.image() : QImage();
    if (pixels.isNull()) {
        pixels = QImage(1, 1, QImage::Format_ARGB32_Premultiplied);
        pixels.fill(Qt::transparent);
    }
    m_texture.reset(item->window()->createTextureFromImage(pixels));
    m_texture->setFiltering(QSGTexture::Nearest);
    m_texture->setHorizontalWrapMode(QSGTexture::Repeat);
    m_texture->setVerticalWrapMode(QSGTexture::Repeat);
}

QMatrix4x4 TiledTexture::clipMatrix(const QSizeF &viewport) const
{
    const QSize size = m_texture->textureSize();
    QMatrix4x4 matrix;
    matrix.scale(viewport.width() / 2 / size.width(), -viewport.height() / 2 / size.height());
    return matrix;
}

void TiledTexture::bind()
{
    m_texture->bind();
}
