// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_TILEDTEXTURE_H
#define SAILFISH_SILICA_PLUGIN_TILEDTEXTURE_H

#include <QMatrix4x4>
#include <QScopedPointer>
#include <QSGTexture>

class QQuickItem;
class QQuickPixmap;

// A small image repeated pixel by pixel over the window, for patterns and noise.
class TiledTexture
{
public:
    // Call from updatePaintNode().
    void setImage(QQuickItem *item, const QQuickPixmap &image);
    // Clip space position to texture coordinate.
    QMatrix4x4 clipMatrix(const QSizeF &viewport) const;
    void bind();

private:
    QScopedPointer<QSGTexture> m_texture;
};

#endif // SAILFISH_SILICA_PLUGIN_TILEDTEXTURE_H
