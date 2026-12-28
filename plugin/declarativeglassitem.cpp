// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativeglassitem.h"
#include "tiledtexture.h"

#include <silicatheme.h>

#include <QQmlInfo>
#include <QSGGeometryNode>
#include <QSGMaterial>
#include <QVector2D>
#include <QVector3D>

namespace {

struct GlassMaterial : public QSGMaterial
{
    GlassMaterial() { setFlag(Blending | RequiresFullMatrix); }

    QSGMaterialType *type() const override { static QSGMaterialType type; return &type; }
    QSGMaterialShader *createShader() const override;

    QVector4D color;
    QVector4D backgroundColor;
    QVector3D dash;             // length (0 is a solid line), period, offset
    QVector2D core;             // half of the straight part of the shape, relative to the item
    float radius = 0;
    float falloff = 0;
    float brightness = 0;
    TiledTexture pattern;
};

struct GlassShader : public QSGMaterialShader
{
    const char *vertexShader() const override
    {
        return R"(
            uniform highp mat4 matrix;
            uniform highp mat4 patternMatrix;
            attribute highp vec4 position;
            attribute highp vec2 texCoord;
            varying highp vec2 fromCenter;
            varying highp vec2 patternCoord;
            varying highp vec2 along;
            void main() {
                fromCenter = texCoord - 0.5;
                // Clip space, so a rotated line keeps its dashes only roughly.
                along = normalize(matrix[0].xy);
                gl_Position = matrix * position;
                patternCoord = (patternMatrix * gl_Position).xy;
            })";
    }

    const char *fragmentShader() const override
    {
        return R"(
            uniform lowp float opacity;
            uniform lowp vec4 color;
            uniform lowp vec4 backgroundColor;
            uniform highp vec3 dash;
            uniform highp vec2 core;
            uniform highp float radius;
            uniform highp float falloff;
            uniform highp float brightness;
            uniform sampler2D pattern;
            varying highp vec2 fromCenter;
            varying highp vec2 patternCoord;
            varying highp vec2 along;
            const highp float dashEdge = 4.0;
            void main() {
                highp vec2 d = max(vec2(0.0), abs(fromCenter) - core) / (1.0 - 2.0 * core);
                highp float dashed = 1.0;
                if (dash.x > dashEdge) {
                    highp float x = mod(dot(gl_FragCoord.xy, along) - dash.z, dash.y);
                    dashed = smoothstep(0.0, dashEdge, x) * (1.0 - smoothstep(dash.x - dashEdge, dash.x, x));
                }
                highp float glow = dashed * min(1.0, exp2(-dot(d, d) / (falloff * falloff)));
                highp float disc = 1.0 - smoothstep(0.0, 1.0, length(d) / radius);
                highp float light = brightness * glow * (1.0 + glow + 2.0 * disc) * 0.25
                        + glow * texture2D(pattern, patternCoord).a;
                gl_FragColor = opacity * mix(backgroundColor * (glow * (1.0 - disc)), color,
                                             dashed * min(1.0, light));
            })";
    }

    char const *const *attributeNames() const override
    {
        static char const *const names[] = { "position", "texCoord", nullptr };
        return names;
    }

    void initialize() override
    {
        m_matrix = program()->uniformLocation("matrix");
        m_patternMatrix = program()->uniformLocation("patternMatrix");
        m_opacity = program()->uniformLocation("opacity");
    }

    void updateState(const RenderState &state, QSGMaterial *newMaterial, QSGMaterial *) override
    {
        GlassMaterial *material = static_cast<GlassMaterial *>(newMaterial);
        const QSizeF viewport = state.viewportRect().size();

        if (state.isMatrixDirty())
            program()->setUniformValue(m_matrix, state.combinedMatrix());
        if (state.isOpacityDirty())
            program()->setUniformValue(m_opacity, state.opacity());

        program()->setUniformValue(m_patternMatrix, material->pattern.clipMatrix(viewport));
        program()->setUniformValue("color", material->color);
        program()->setUniformValue("backgroundColor", material->backgroundColor);
        program()->setUniformValue("dash", material->dash);
        program()->setUniformValue("core", material->core);
        program()->setUniformValue("radius", material->radius);
        program()->setUniformValue("falloff", material->falloff);
        program()->setUniformValue("brightness", material->brightness);
        material->pattern.bind();
    }

private:
    int m_matrix = -1;
    int m_patternMatrix = -1;
    int m_opacity = -1;
};

QSGMaterialShader *GlassMaterial::createShader() const
{
    return new GlassShader;
}

QVector4D toVector(const QColor &color)
{
    return QVector4D(color.redF(), color.greenF(), color.blueF(), color.alphaF());
}

} // namespace

DeclarativeGlassItem::DeclarativeGlassItem(QQuickItem *parent)
    : Silica::Item(parent)
    , m_pattern(Silica::Theme::instance()->patternImage())
{
    setFlag(ItemHasContents);
    connect(Silica::Theme::instance(), &Silica::Theme::patternImageChanged,
            this, &DeclarativeGlassItem::followThemePattern);
    updateImplicitSize();
}

void DeclarativeGlassItem::updateImplicitSize()
{
    const int size = Silica::Theme::instance()->itemSizeMedium();
    setImplicitSize(size, size);
}

void DeclarativeGlassItem::setColor(const QColor &value)
{
    if (m_color == value)
        return;
    m_color = value;
    emit colorChanged();
    update();
}

void DeclarativeGlassItem::setBackgroundColor(const QColor &value)
{
    if (m_backgroundColor == value)
        return;
    m_backgroundColor = value;
    emit backgroundColorChanged();
    update();
}

void DeclarativeGlassItem::setDimmed(bool value)
{
    if (m_dimmed == value)
        return;
    m_dimmed = value;
    emit dimmedChanged();
    update();
}

void DeclarativeGlassItem::setRadius(qreal value)
{
    if (m_radius == value)
        return;
    m_radius = value;
    emit radiusChanged();
    update();
}

void DeclarativeGlassItem::setFalloffRadius(qreal value)
{
    if (m_falloffRadius == value)
        return;
    m_falloffRadius = value;
    emit falloffRadiusChanged();
    update();
}

void DeclarativeGlassItem::setRatio(qreal value)
{
    if (m_ratio == value)
        return;
    m_ratio = value;
    emit ratioChanged();
    update();
}

void DeclarativeGlassItem::setDashed(bool value)
{
    if (m_dashed == value)
        return;
    m_dashed = value;
    emit dashedChanged();
    update();
}

void DeclarativeGlassItem::setDashOffset(qreal value)
{
    if (m_dashOffset == value)
        return;
    m_dashOffset = value;
    emit dashOffsetChanged();
    update();
}

void DeclarativeGlassItem::setDashLength(qreal value)
{
    if (m_dashLength == value)
        return;
    m_dashLength = value;
    emit dashLengthChanged();
    update();
}

void DeclarativeGlassItem::setDashMargin(qreal value)
{
    if (m_dashMargin == value)
        return;
    m_dashMargin = value;
    emit dashMarginChanged();
    update();
}

void DeclarativeGlassItem::setBrightness(qreal value)
{
    if (m_brightness == value)
        return;
    m_brightness = value;
    emit brightnessChanged();
    update();
}

void DeclarativeGlassItem::setCache(bool value)
{
    if (m_cache == value)
        return;
    m_cache = value;
    emit cacheChanged();
}

void DeclarativeGlassItem::setPattern(const QUrl &value)
{
    m_explicitPattern = true;
    changePattern(value);
}

void DeclarativeGlassItem::resetPattern()
{
    m_explicitPattern = false;
    followThemePattern();
}

void DeclarativeGlassItem::followThemePattern()
{
    if (!m_explicitPattern)
        changePattern(Silica::Theme::instance()->patternImage());
}

void DeclarativeGlassItem::changePattern(const QUrl &pattern)
{
    if (m_pattern == pattern)
        return;
    m_pattern = pattern;
    if (isComponentComplete())
        loadPattern();
    emit patternChanged();
}

void DeclarativeGlassItem::componentComplete()
{
    Silica::Item::componentComplete();
    loadPattern();
}

void DeclarativeGlassItem::loadPattern()
{
    m_patternImage.clear(this);
    if (!m_pattern.isEmpty()) {
        m_patternImage.load(qmlEngine(this), m_pattern);
        if (m_patternImage.isLoading())
            m_patternImage.connectFinished(this, SLOT(patternLoaded()));
    }
    patternLoaded();
}

void DeclarativeGlassItem::patternLoaded()
{
    if (m_patternImage.isError())
        qmlWarning(this) << m_patternImage.error();
    m_patternChanged = true;
    update();
}

QSGNode *DeclarativeGlassItem::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    QSGGeometryNode *node = static_cast<QSGGeometryNode *>(oldNode);
    if (qFuzzyIsNull(width()) || qFuzzyIsNull(height())) {
        delete node;
        return nullptr;
    }

    if (!node) {
        node = new QSGGeometryNode;
        node->setGeometry(new QSGGeometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4));
        node->setMaterial(new GlassMaterial);
        node->setFlags(QSGNode::OwnsGeometry | QSGNode::OwnsMaterial);
        m_patternChanged = true;
    }

    GlassMaterial *material = static_cast<GlassMaterial *>(node->material());
    if (m_patternChanged) {
        material->pattern.setImage(this, m_patternImage);
        m_patternChanged = false;
    }

    const float longest = qMax(width(), height());
    material->core = m_ratio != 0.0
            ? QVector2D()
            : QVector2D((width() - height()) / longest, (height() - width()) / longest) * 0.5f;
    material->core = QVector2D(qMax(0.0f, material->core.x()), qMax(0.0f, material->core.y()));
    material->color = toVector(m_color);
    material->backgroundColor = toVector(m_backgroundColor);
    material->dash = QVector3D(m_dashed ? m_dashLength : 0, m_dashLength + m_dashMargin, m_dashOffset);
    material->radius = m_radius;
    material->falloff = m_falloffRadius;
    material->brightness = m_dimmed ? m_brightness * 0.3 : m_brightness;

    QSGGeometry::updateTexturedRectGeometry(node->geometry(), boundingRect(), QRectF(0, 0, 1, 1));
    node->markDirty(QSGNode::DirtyGeometry | QSGNode::DirtyMaterial);
    return node;
}
