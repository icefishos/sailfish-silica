#include "highlightimagebase.h"
#include "silicapalette.h"

#include <QOpenGLShaderProgram>
#include <QSGGeometryNode>
#include <private/qquickimagebase_p_p.h>
#include <private/qsgcontext_p.h>
#include <private/qsgtexturematerial_p.h>

namespace Silica {

namespace {

class HighlightMaterial : public QSGTextureMaterial
{
public:
    QSGMaterialType *type() const override
    {
        static QSGMaterialType type;
        return &type;
    }
    QSGMaterialShader *createShader() const override;
    int compare(const QSGMaterial *other) const override;

    QColor color;
    float colorWeight = 0;
    float greyWeight = 0;
};

class HighlightShader : public QSGOpaqueTextureMaterialShader
{
public:
    void updateState(const RenderState &state, QSGMaterial *newMaterial, QSGMaterial *oldMaterial) override
    {
        QSGOpaqueTextureMaterialShader::updateState(state, newMaterial, oldMaterial);
        const auto *material = static_cast<HighlightMaterial *>(newMaterial);
        if (state.isOpacityDirty())
            program()->setUniformValue(m_opacity, state.opacity());
        program()->setUniformValue(m_color, material->color);
        program()->setUniformValue(m_weights, material->colorWeight, material->greyWeight);
    }

protected:
    void initialize() override
    {
        QSGOpaqueTextureMaterialShader::initialize();
        m_opacity = program()->uniformLocation("opacity");
        m_color = program()->uniformLocation("tint");
        m_weights = program()->uniformLocation("weights");
    }

    // The closer the channels are to black or white, the more the weight for greys counts.
    const char *fragmentShader() const override
    {
        return R"(
            varying highp vec2 qt_TexCoord;
            uniform sampler2D qt_Texture;
            uniform highp vec4 tint;
            uniform highp vec2 weights;
            uniform lowp float opacity;
            void main() {
                highp vec4 pixel = texture2D(qt_Texture, qt_TexCoord);
                highp vec3 extremes = abs(2.0 * pixel.rgb - vec3(pixel.a));
                highp float grey = dot(extremes, vec3(1.0)) / (3.0 * max(pixel.a, 1.0 / 255.0));
                gl_FragColor = mix(pixel, tint * pixel.a, mix(weights.x, weights.y, grey)) * opacity;
            }
        )";
    }

private:
    int m_opacity = -1;
    int m_color = -1;
    int m_weights = -1;
};

QSGMaterialShader *HighlightMaterial::createShader() const
{
    return new HighlightShader;
}

int HighlightMaterial::compare(const QSGMaterial *other) const
{
    const auto *material = static_cast<const HighlightMaterial *>(other);
    if (const int result = QSGTextureMaterial::compare(other))
        return result;
    if (color.rgba() != material->color.rgba())
        return color.rgba() < material->color.rgba() ? -1 : 1;
    if (colorWeight != material->colorWeight)
        return colorWeight < material->colorWeight ? -1 : 1;
    if (greyWeight != material->greyWeight)
        return greyWeight < material->greyWeight ? -1 : 1;
    return 0;
}

class HighlightImageNode : public QSGGeometryNode
{
public:
    HighlightImageNode()
        : m_geometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4)
    {
        setGeometry(&m_geometry);
    }

    QSGTextureMaterial plain;
    HighlightMaterial tinted;

private:
    QSGGeometry m_geometry;
};

}

HighlightImageBase::HighlightImageBase(QQuickItem *parent)
    : QQuickImageBase(parent)
{
    connect(this, &HighlightImageBase::highlightedChanged, this, &QQuickItem::update);
}

HighlightImageBase::~HighlightImageBase()
{
}

void HighlightImageBase::setColor(const QColor &color)
{
    m_explicitColor = true;
    update();
    if (m_color != color) {
        m_color = color;
        emit colorChanged();
    }
}

void HighlightImageBase::resetColor()
{
    setColor(Qt::transparent);
    m_explicitColor = false;
}

void HighlightImageBase::setHighlightColor(const QColor &color)
{
    if (m_highlightColor != color) {
        m_highlightColor = color;
        update();
        emit highlightColorChanged();
    }
}

void HighlightImageBase::setColorWeight(qreal weight)
{
    if (m_colorWeight != weight) {
        m_colorWeight = weight;
        update();
        emit colorWeightChanged();
    }
}

void HighlightImageBase::setMonochromeWeight(qreal weight)
{
    if (m_monochromeWeight != weight) {
        m_monochromeWeight = weight;
        update();
        emit monochromeWeightChanged();
    }
}

void HighlightImageBase::setFillMode(QQuickImage::FillMode mode)
{
    if (m_fillMode != mode) {
        m_fillMode = mode;
        emit fillModeChanged();
        updateImplicitSize();
        update();
    }
}

void HighlightImageBase::setHorizontalAlignment(QQuickImage::HAlignment alignment)
{
    if (m_horizontalAlignment != alignment) {
        m_horizontalAlignment = alignment;
        emit horizontalAlignmentChanged();
        update();
    }
}

void HighlightImageBase::setVerticalAlignment(QQuickImage::VAlignment alignment)
{
    if (m_verticalAlignment != alignment) {
        m_verticalAlignment = alignment;
        emit verticalAlignmentChanged();
        update();
    }
}

void HighlightImageBase::itemChange(ItemChange change, const ItemChangeData &data)
{
    QQuickImageBase::itemChange(change, data);
    if ((change == ItemSceneChange && data.window) || (change == ItemParentHasChanged && data.item))
        updateControl(this);
}

void HighlightImageBase::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickImageBase::geometryChanged(newGeometry, oldGeometry);
    if (m_fillMode == QQuickImage::PreserveAspectFit && newGeometry.size() != oldGeometry.size())
        updateImplicitSize();
}

void HighlightImageBase::pixmapChange()
{
    updateImplicitSize();
    update();
}

QSizeF HighlightImageBase::pixmapSize() const
{
    const auto *d = static_cast<const QQuickImageBasePrivate *>(QQuickItemPrivate::get(this));
    return QSizeF(d->pix.width(), d->pix.height());
}

// With only one side given the other one follows the image's proportions.
void HighlightImageBase::updateImplicitSize()
{
    const QSizeF image = pixmapSize();
    QSizeF size = image;
    if (m_fillMode == QQuickImage::PreserveAspectFit && !image.isEmpty()) {
        if (widthValid() && !heightValid() && width() > 0)
            size.setHeight(image.height() * width() / image.width());
        else if (heightValid() && !widthValid() && height() > 0)
            size.setWidth(image.width() * height() / image.height());
    }
    setImplicitSize(size.width(), size.height());
}

QRectF HighlightImageBase::paintedRect() const
{
    QSizeF size(width(), height());
    switch (m_fillMode) {
    case QQuickImage::Stretch:
        break;
    case QQuickImage::PreserveAspectFit:
        size = pixmapSize().scaled(size, Qt::KeepAspectRatio);
        break;
    case QQuickImage::PreserveAspectCrop:
        size = pixmapSize().scaled(size, Qt::KeepAspectRatioByExpanding);
        break;
    default:
        size = pixmapSize();
        break;
    }

    QRectF rect(QPointF(), size);
    if (m_horizontalAlignment == QQuickImage::AlignRight)
        rect.moveLeft(width() - size.width());
    else if (m_horizontalAlignment == QQuickImage::AlignHCenter)
        rect.moveLeft((width() - size.width()) / 2);
    if (m_verticalAlignment == QQuickImage::AlignBottom)
        rect.moveTop(height() - size.height());
    else if (m_verticalAlignment == QQuickImage::AlignVCenter)
        rect.moveTop((height() - size.height()) / 2);
    return rect;
}

QSGNode *HighlightImageBase::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    auto *node = static_cast<HighlightImageNode *>(oldNode);
    auto *d = static_cast<QQuickImageBasePrivate *>(QQuickItemPrivate::get(this));
    QSGTexture *texture = width() > 0 && height() > 0
            ? d->sceneGraphRenderContext()->textureForFactory(d->pix.textureFactory(), window()) : nullptr;
    if (!texture) {
        delete node;
        return nullptr;
    }
    if (!node)
        node = new HighlightImageNode;

    const auto filtering = smooth() ? QSGTexture::Linear : QSGTexture::Nearest;
    node->plain.setTexture(texture);
    node->plain.setFiltering(filtering);
    node->tinted.setTexture(texture);
    node->tinted.setFiltering(filtering);
    node->tinted.setFlag(QSGMaterial::Blending);
    node->tinted.color = isHighlighted() ? m_highlightColor : m_color;
    node->tinted.colorWeight = m_colorWeight;
    node->tinted.greyWeight = m_monochromeWeight;

    QSGMaterial *material = isHighlighted() || m_explicitColor ? static_cast<QSGMaterial *>(&node->tinted) : &node->plain;
    if (node->material() != material)
        node->setMaterial(material);
    QSGGeometry::updateTexturedRectGeometry(node->geometry(), paintedRect(), texture->normalizedTextureSubRect());
    node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
    return node;
}

} // namespace Silica
