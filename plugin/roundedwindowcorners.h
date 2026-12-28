// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_ROUNDEDWINDOWCORNERS_H
#define SAILFISH_SILICA_PLUGIN_ROUNDEDWINDOWCORNERS_H

#include <QOpenGLBuffer>
#include <QOpenGLShaderProgram>
#include <QQuickItem>
#include <QRectF>

// Makes the corners of its area transparent in the finished window.
class RoundedWindowCorners : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged)
    Q_PROPERTY(Corners corners READ corners WRITE setCorners NOTIFY cornersChanged)

public:
    enum Corner {
        None = 0x00,
        TopLeft = 0x01,
        TopRight = 0x02,
        BottomRight = 0x04,
        BottomLeft = 0x08,
        All = 0x0f
    };
    Q_ENUM(Corner)
    Q_DECLARE_FLAGS(Corners, Corner)
    Q_FLAG(Corners)

    explicit RoundedWindowCorners(QQuickItem *parent = nullptr);

    qreal radius() const { return m_radius; }
    void setRadius(qreal radius);
    Corners corners() const { return m_corners; }
    void setCorners(Corners corners);

Q_SIGNALS:
    void radiusChanged();
    void cornersChanged();

protected:
    void itemChange(ItemChange change, const ItemChangeData &value) override;
    void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;
    void releaseResources() override;

private Q_SLOTS:
    void invalidateSceneGraph();

private:
    void render();
    bool createProgram();
    void uploadVertices();

    qreal m_radius = 0;
    Corners m_corners = All;

    // Used by the render thread only
    QOpenGLShaderProgram *m_program = nullptr;
    QOpenGLBuffer *m_buffer = nullptr;
    QRectF m_renderRect;
    qreal m_renderRadius = 0;
    Corners m_renderCorners = All;
    QSize m_renderSize;
    int m_vertexCount = 0;
    int m_positionLocation = -1;
    int m_edgeLocation = -1;
    bool m_dirty = true;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(RoundedWindowCorners::Corners)

#endif // SAILFISH_SILICA_PLUGIN_ROUNDEDWINDOWCORNERS_H
