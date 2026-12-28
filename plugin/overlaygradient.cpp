// SPDX-License-Identifier: LGPL-2.1-only

#include "overlaygradient.h"
#include "tiledtexture.h"

#include <QQmlInfo>
#include <QSGGeometryNode>
#include <QSGMaterial>

namespace {

struct GradientMaterial : public QSGMaterial
{
    GradientMaterial() { setFlag(Blending | RequiresFullMatrix); }

    QSGMaterialType *type() const override { static QSGMaterialType type; return &type; }
    QSGMaterialShader *createShader() const override;

    QColor startColor;
    QColor endColor;
    float noiseWeight = 0;
    TiledTexture noise;
};

struct GradientShader : public QSGMaterialShader
{
    const char *vertexShader() const override
    {
        return R"(
            uniform highp mat4 matrix;
            uniform highp mat4 noiseMatrix;
            attribute highp vec4 position;
            attribute highp vec2 texCoord;
            varying highp float progress;
            varying highp vec2 noiseCoord;
            void main() {
                progress = texCoord.x;
                gl_Position = matrix * position;
                noiseCoord = (noiseMatrix * gl_Position).xy;
            })";
    }

    const char *fragmentShader() const override
    {
        return R"(
            uniform lowp float opacity;
            uniform highp vec4 startColor;
            uniform highp vec4 endColor;
            uniform highp float noiseWeight;
            uniform sampler2D noise;
            varying highp float progress;
            varying highp vec2 noiseCoord;
            void main() {
                highp vec4 color = mix(startColor, endColor, progress);
                highp float alpha = max(0.0, color.a * opacity - texture2D(noise, noiseCoord).r * noiseWeight);
                gl_FragColor = vec4(color.rgb * alpha, alpha);
            })";
    }

    char const *const *attributeNames() const override
    {
        static char const *const names[] = { "position", "texCoord", nullptr };
        return names;
    }

    void updateState(const RenderState &state, QSGMaterial *newMaterial, QSGMaterial *) override
    {
        GradientMaterial *material = static_cast<GradientMaterial *>(newMaterial);

        if (state.isMatrixDirty())
            program()->setUniformValue("matrix", state.combinedMatrix());
        if (state.isOpacityDirty())
            program()->setUniformValue("opacity", state.opacity());

        program()->setUniformValue("noiseMatrix", material->noise.clipMatrix(state.viewportRect().size()));
        program()->setUniformValue("startColor", material->startColor);
        program()->setUniformValue("endColor", material->endColor);
        program()->setUniformValue("noiseWeight", material->noiseWeight);
        material->noise.bind();
    }
};

QSGMaterialShader *GradientMaterial::createShader() const
{
    return new GradientShader;
}

} // namespace

OverlayGradient::OverlayGradient(QQuickItem *parent)
    : Silica::Item(parent)
{
    setFlag(ItemHasContents);
}

void OverlayGradient::setStartColor(const QColor &color)
{
    if (m_startColor != color) {
        m_startColor = color;
        emit startColorChanged();
        update();
    }
}

void OverlayGradient::setEndColor(const QColor &color)
{
    if (m_endColor != color) {
        m_endColor = color;
        emit endColorChanged();
        update();
    }
}

void OverlayGradient::setNoise(const QUrl &noise)
{
    if (m_noise != noise) {
        m_noise = noise;
        m_noiseImage.clear(this);
        if (!m_noise.isEmpty()) {
            m_noiseImage.load(qmlEngine(this), m_noise);
            if (m_noiseImage.isLoading())
                m_noiseImage.connectFinished(this, SLOT(noiseLoaded()));
        }
        noiseLoaded();
        emit noiseChanged();
    }
}

void OverlayGradient::noiseLoaded()
{
    if (m_noiseImage.isError())
        qmlWarning(this) << m_noiseImage.error();
    m_noiseImageChanged = true;
    update();
}

void OverlayGradient::setNoiseWeight(qreal weight)
{
    if (m_noiseWeight != weight) {
        m_noiseWeight = weight;
        emit noiseWeightChanged();
        update();
    }
}

void OverlayGradient::setDirection(Direction direction)
{
    if (m_direction != direction) {
        m_direction = direction;
        emit directionChanged();
        update();
    }
}

QSGNode *OverlayGradient::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    QSGGeometryNode *node = static_cast<QSGGeometryNode *>(oldNode);
    if (qFuzzyIsNull(width()) || qFuzzyIsNull(height())) {
        delete node;
        return nullptr;
    }

    if (!node) {
        node = new QSGGeometryNode;
        node->setGeometry(new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4));
        node->setMaterial(new GradientMaterial);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
        m_noiseImageChanged = true;
    }

    GradientMaterial *material = static_cast<GradientMaterial *>(node->material());
    if (m_noiseImageChanged) {
        material->noise.setImage(this, m_noiseImage);
        m_noiseImageChanged = false;
    }
    material->startColor = m_startColor;
    material->endColor = m_endColor;
    material->noiseWeight = m_noiseWeight;

    // The horizontal texture coordinate runs from the start to the end colour.
    QSGGeometry::updateTexturedRectGeometry(node->geometry(), boundingRect(), QRectF());
    QSGGeometry::TexturedPoint2D *corners = node->geometry()->vertexDataAsTexturedPoint2D();
    for (int i = 0; i < 4; ++i) {
        const bool right = i >= 2;
        const bool bottom = i % 2;
        const bool atEnd = m_direction == LeftToRight ? right
                         : m_direction == RightToLeft ? !right
                         : m_direction == TopToBottom ? bottom : !bottom;
        corners[i].tx = atEnd ? 1.0f : 0.0f;
        corners[i].ty = 0.0f;
    }
    node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
    return node;
}
