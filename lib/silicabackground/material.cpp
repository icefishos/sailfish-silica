#include "material_p.h"
#include "background_p.h"
#include "uniform_p.h"

#include <QMetaMethod>
#include <QMetaProperty>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QRegularExpression>
#include <QSGGeometry>
#include <QSGMaterialShader>
#include <QSGNode>
#include <QSGTexture>
#include <QSGTextureProvider>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QSurface>

#include <private/qquickitem_p.h>

namespace Sailfish { namespace Silica { namespace Background {

// BackgroundState class
class BackgroundState : public QSharedData
{
public:
    using Pointer = QExplicitlySharedDataPointer<BackgroundState>;

    explicit BackgroundState(const QString &vertexShader, const QString &fragmentShader, uint serial);
    QSGMaterialShader *createInteriorShader() const;
    QSGMaterialShader *createInteriorAlphaShader() const;
    QSGMaterialShader *createCornerShader() const;

    const uint serial;
    QSGMaterialType interiorType;
    QSGMaterialType interiorAlphaType;
    QSGMaterialType cornerType;
    const std::vector<Uniform> uniforms;
    const bool includeNormalizedPosition;

private:
    const QByteArray m_vertexShader;
    const QByteArray m_fragmentShader;
};

namespace {

// CornerVertex struct
struct CornerVertex
{
    float m_x, m_y;
    float m_tx, m_ty;
    float m_cx, m_cy;

    void set(float x, float y, float tx, float ty, float cx, float cy)
    {
        m_x = x;
        m_y = y;
        m_tx = tx;
        m_ty = ty;
        m_cx = cx;
        m_cy = cy;
    }
};

// Define cornerVertexAttributes
const QSGGeometry::AttributeSet &cornerVertexAttributes()
{
    static QSGGeometry::Attribute data[] = {
        QSGGeometry::Attribute::create(0, 2, GL_FLOAT, true),
        QSGGeometry::Attribute::create(1, 2, GL_FLOAT),
        QSGGeometry::Attribute::create(2, 2, GL_FLOAT)
    };
    static QSGGeometry::AttributeSet attributes = {3, sizeof(CornerVertex), data};
    return attributes;
}

// MaterialState class
class MaterialState
{
public:
    explicit MaterialState(const BackgroundState::Pointer &shader);

    int compare(const MaterialState &other, Uniform::Aspect aspect) const;

    const BackgroundState::Pointer shader;
    std::vector<Uniform> uniforms;
    QSGTextureProvider *pattern = nullptr;
    QSGTextureProvider *source = nullptr;
    QSGTransformNode *sourceTransform = nullptr;
    QSizeF patternSize;
    float radius = 0.0f;
    Background::FillMode fillMode = Background::PreserveAspectWidth;
    QSGTexture::Filtering backgroundFiltering = QSGTexture::Linear;
    bool resolved[3] = { false, false, false };
};

// InteriorShader class
class InteriorShader : public QSGMaterialShader
{
public:
    explicit InteriorShader(const QByteArray &vertex, const QByteArray &fragment, char const *const *attributeNames, Uniform::Aspect aspect = Uniform::Interior);
    const char *vertexShader() const override;
    const char *fragmentShader() const override;
    char const *const *attributeNames() const override;
    void updateState(const RenderState &state, QSGMaterial *newMaterial, QSGMaterial *oldMaterial) override;
    void initialize() override;

private:
    const QByteArray m_vertexShader;
    const QByteArray m_fragmentShader;
    char const *const * const m_attributeNames;
    const Uniform::Aspect m_aspect;
    int id_positionMatrix, id_transformMatrix, id_sourceMatrix, id_patternMatrix;
    int id_sourceTexture, id_patternTexture, id_clip;
};

// InteriorMaterial class
class InteriorMaterial : public QSGMaterial
{
public:
    explicit InteriorMaterial(MaterialState &state, Uniform::Aspect aspect = Uniform::Interior);
    QSGMaterialType *type() const override;
    QSGMaterialShader *createShader() const override;
    int compare(const QSGMaterial *other) const override;

    MaterialState &state;

private:
    const Uniform::Aspect m_aspect;
};

// InteriorAlphaShader class
class InteriorAlphaShader : public InteriorShader
{
public:
    explicit InteriorAlphaShader(const QByteArray &vertex, const QByteArray &fragment, char const *const *attributeNames, Uniform::Aspect aspect = Uniform::InteriorAlpha);
    void updateState(const RenderState &state, QSGMaterial *newMaterial, QSGMaterial *oldMaterial) override;
    void initialize() override;

private:
    int id_opacity;
};

// InteriorAlphaMaterial class
class InteriorAlphaMaterial : public InteriorMaterial
{
public:
    explicit InteriorAlphaMaterial(MaterialState &state, Uniform::Aspect aspect = Uniform::InteriorAlpha);
    QSGMaterialType *type() const override;
    QSGMaterialShader *createShader() const override;
};

// CornerShader class
class CornerShader : public InteriorAlphaShader
{
public:
    explicit CornerShader(const QByteArray &vertex, const QByteArray &fragment, char const *const *attributeNames);
    void updateState(const RenderState &state, QSGMaterial *newMaterial, QSGMaterial *oldMaterial) override;
    void initialize() override;

private:
    int id_edge;
};

// CornerMaterial class
class CornerMaterial : public InteriorAlphaMaterial
{
public:
    explicit CornerMaterial(MaterialState &state);
    QSGMaterialType *type() const override;
    QSGMaterialShader *createShader() const override;
    int compare(const QSGMaterial *other) const override;
};

// BackgroundNode class
class BackgroundNode : public QObject, public QSGNode
{
public:
    explicit BackgroundNode(const BackgroundState::Pointer &shader);
    ~BackgroundNode() override;

    uint shaderSerial() const { return m_materialState.shader->serial; }

    void setGeometry(const QRectF &rectangle, qreal radius, Corners::Flags corners);
    void setBlending(bool blending);
    bool setTransformItem(QQuickItem *transformItem);
    bool setFillMode(Background::FillMode mode);
    bool setPatternSize(const QSizeF &size);
    bool setSource(QQuickItem *sourceItem);
    bool setPattern(QQuickItem *patternItem);
    bool setUniforms(Material *material, Background *item, QQmlEngine *engine, QQuickWindow *window);

    void preprocess() override;
    void materialChanged();
    void providerDestroyed();

private:
    bool setProvider(QSGTextureProvider **current, QQuickItem *item);

    MaterialState m_materialState;
    InteriorMaterial m_interiorMaterial { m_materialState };
    InteriorAlphaMaterial m_interiorAlphaMaterial { m_materialState };
    CornerMaterial m_cornerMaterial { m_materialState };
    QSGGeometry m_interiorGeometry {
        m_materialState.shader->includeNormalizedPosition
                ? QSGGeometry::defaultAttributes_TexturedPoint2D()
                : QSGGeometry::defaultAttributes_Point2D(),
        8
    };
    QSGGeometry m_cornerGeometry {
        m_materialState.shader->includeNormalizedPosition
                ? cornerVertexAttributes()
                : QSGGeometry::defaultAttributes_TexturedPoint2D(),
        12
    };
    QSGGeometryNode m_interiorNode;
    QSGGeometryNode m_cornerNode;
    QRectF m_rectangle;
    Corners::Flags m_corners = Corners::All;
    bool m_blending = false;
};

}

// Object-level functionality

static QByteArray injectBackground2D(const QByteArray &fragmentShader)
{
    if (!fragmentShader.contains("background2D")) {
        return fragmentShader;
    }

    QByteArray copy = "\n uniform highp vec4 silica_backgroundClip;" + fragmentShader;

    const int insertAt = copy.indexOf("void backgroundMain()");

    if (insertAt == -1) {
        return fragmentShader;
    }

    copy.insert(insertAt,
                "\n lowp vec4 background2D(lowp sampler2D sampler, highp vec2 coord) {"
                "\n     lowp vec2 bounds = step("
                "\n                 abs(coord - silica_backgroundClip.xy),"
                "\n                 silica_backgroundClip.zw);"
                "\n     return texture2D(sampler, coord) * bounds.x * bounds.y;"
                "\n }"
                "\n");

    return copy;
}

static bool hasNormalizedPosition(const QString &vertexShader)
{
    static const QRegularExpression positionAttribute(QLatin1String(
                "attribute\\s+(?:highp\\s+|lowp\\s+)?(?:vec2|vec3|vec4)\\s+normalizedPosition\\s*;"));
    return positionAttribute.match(vertexShader).hasMatch();
}

BackgroundState::BackgroundState(const QString &vertexShader, const QString &fragmentShader, uint serial)
    : serial(serial)
    , uniforms(Uniform::parse(vertexShader, fragmentShader))
    , includeNormalizedPosition(hasNormalizedPosition(vertexShader))
    , m_vertexShader(vertexShader.toUtf8())
    , m_fragmentShader(injectBackground2D(fragmentShader.toUtf8()))
{
}

static const char * const ATTRIBUTES_NORMALIZED[] = {
    "position",
    "normalizedPosition",
    nullptr
};

static const char * const ATTRIBUTES[] = {
    "position",
    nullptr
};

static const char * const CORNER_ATTRIBUTES_NORMALIZED[] = {
    "position",
    "normalizedPosition",
    "silica_corner",
    nullptr
};

static const char * const CORNER_ATTRIBUTES[] = {
    "position",
    "silica_corner",
    nullptr
};

QSGMaterialShader *BackgroundState::createInteriorShader() const
{
    QByteArray vertex = m_vertexShader + "\n void main() {"
                                         "\n backgroundMain();"
                                         "\n }";

    QByteArray fragment = m_fragmentShader + "\n void main() {"
                                         "\n backgroundMain();"
                                         "\n }";

    return new InteriorShader(vertex, fragment, includeNormalizedPosition ? ATTRIBUTES_NORMALIZED : ATTRIBUTES);
}

QSGMaterialShader *BackgroundState::createInteriorAlphaShader() const
{
    QByteArray vertex = m_vertexShader + "\n void main() {"
                                         "\n backgroundMain();"
                                         "\n }";

    QByteArray fragment = QByteArray("\n uniform lowp float silica_opacity;")
                         + m_fragmentShader 
                         + "\n void main() {"
                                         "\n backgroundMain();"
                                         "\n gl_FragColor = gl_FragColor * silica_opacity;"
                                         "\n }";

    return new InteriorAlphaShader(vertex, fragment, includeNormalizedPosition ? ATTRIBUTES_NORMALIZED : ATTRIBUTES);
}

QSGMaterialShader *BackgroundState::createCornerShader() const
{
    QByteArray vertex
            = "\n attribute highp vec2 silica_corner;"
            "\n varying highp vec2 silica_c;"
            + m_vertexShader + "\n void main() {"
                       "\n silica_c = silica_corner;"
                       "\n backgroundMain();"
                       "\n }";

    QByteArray fragment
            = "\n varying highp vec2 silica_c;"
            "\n uniform lowp float silica_opacity;"
            "\n uniform lowp vec2 silica_edge;"
            + m_fragmentShader + "\n void main() {"
                         "\n backgroundMain();"
                         "\n gl_FragColor = gl_FragColor * (silica_opacity * smoothstep("
                                             "\n silica_edge.x,"
                                             "\n silica_edge.y,"
                                                                             "\n dot(silica_c, silica_c)));"
                         "\n }";

    return new CornerShader(vertex, fragment, includeNormalizedPosition ? CORNER_ATTRIBUTES_NORMALIZED : CORNER_ATTRIBUTES);
}

// MaterialState methods
MaterialState::MaterialState(const BackgroundState::Pointer &shader)
    : shader(shader)
{
}

int MaterialState::compare(const MaterialState &other, Uniform::Aspect aspect) const
{
    int comparison = compareAttributes(
                pattern, other.pattern,
                source, other.source,
                sourceTransform, other.sourceTransform,
                fillMode, other.fillMode,
                uniforms.size(), other.uniforms.size());

    for (auto it = uniforms.begin(), otherIt = other.uniforms.begin();
                comparison == 0 && it != uniforms.end() && otherIt != other.uniforms.end();
                ++it, ++otherIt) {
        comparison = it->compare(*otherIt, aspect);
    }

    return comparison;
}

// InteriorShader methods
InteriorShader::InteriorShader(
        const QByteArray &vertex,
        const QByteArray &fragment,
        char const *const *attributeNames,
        Uniform::Aspect aspect)
    : m_vertexShader(vertex)
    , m_fragmentShader(fragment)
    , m_attributeNames(attributeNames)
    , m_aspect(aspect)
    , id_positionMatrix(-1)
    , id_transformMatrix(-1)
    , id_sourceMatrix(-1)
    , id_patternMatrix(-1)
    , id_sourceTexture(-1)
    , id_patternTexture(-1)
    , id_clip(-1)
{
}

const char *InteriorShader::vertexShader() const
{
    return m_vertexShader.constData();
}

const char *InteriorShader::fragmentShader() const
{
    return m_fragmentShader.constData();
}

char const *const *InteriorShader::attributeNames() const
{
    return m_attributeNames;
}

void InteriorShader::updateState(
        const RenderState &state, QSGMaterial *newMaterial, QSGMaterial *oldMaterial)
{
    MaterialState *newState = &static_cast<InteriorMaterial *>(newMaterial)->state;
    const MaterialState *oldState = oldMaterial ? &static_cast<InteriorMaterial *>(oldMaterial)->state : nullptr;

    QOpenGLShaderProgram *program = QSGMaterialShader::program();
    QOpenGLFunctions *functions = QOpenGLContext::currentContext()->functions();

    QSize surfaceSize = QOpenGLContext::currentContext()->surface()->size();
    QSGTexture *source = newState->source ? newState->source->texture() : nullptr;
    QSGTexture *pattern = newState->pattern ? newState->pattern->texture() : nullptr;

    if (state.isMatrixDirty() && id_positionMatrix != -1) {
        program->setUniformValue(id_positionMatrix, state.combinedMatrix());
    }

    GLenum activeTexture = 0;

    if (id_sourceTexture != -1) {
        if (!oldState || oldState->source != newState->source) {
            functions->glActiveTexture(GL_TEXTURE0 + activeTexture);
            program->setUniformValue(id_sourceTexture, activeTexture);

            if (source) {
                source->setFiltering(QSGTexture::Linear);
                source->bind();
            } else {
                functions->glBindTexture(GL_TEXTURE_2D, 0);
            }
        }

        ++activeTexture;
    }

    qreal surfaceRatio = surfaceSize.width() / qreal(surfaceSize.height());
    bool mirrored = state.projectionMatrix()(1, 1) < 0;

    QMatrix4x4 transformMatrix;
    transformMatrix.translate(0.5f, 0.5f);
    transformMatrix.scale(0.5f, mirrored ? -0.5f : 0.5f);

    if (newState->sourceTransform) {
        QMatrix4x4 sourceTransform = mirrored
                ? newState->sourceTransform->matrix()
                : newState->sourceTransform->matrix().transposed();

        sourceTransform.setRow(3, QVector4D(0, 0, 0, 1));
        sourceTransform.setColumn(3, QVector4D(0, 0, 0, 1));
        transformMatrix *= sourceTransform;
        if (newState->fillMode == Background::PreserveAspectWidth && surfaceRatio >= 1.0) {
            transformMatrix.scale(1.0 / surfaceRatio, 1.0 / surfaceRatio);
        }
    }

    if (id_transformMatrix != -1) {
        QMatrix4x4 matrix = transformMatrix;
        matrix.scale(surfaceRatio, 1.f);
        program->setUniformValue(id_transformMatrix, matrix);
    }

    if (id_sourceMatrix == -1) {
        if (id_clip != -1) {
            program->setUniformValue(id_clip, QVector4D(0, 0, 0.5f, 0.5f));
        }
    } else {
        bool update = !oldState
                || oldState->source != newState->source
                || oldState->sourceTransform != newState->sourceTransform
                || oldState->fillMode != newState->fillMode;
        if (update) {
            QSizeF sourceSize = source ? source->textureSize() : QSizeF(1, 1);
            QRectF sourceSubRect = source ? source->normalizedTextureSubRect() : QRectF(0, 0, 1, 1);
            qreal sourceRatio = sourceSize.width() / sourceSize.height();
            qreal scaleX = 1.0;
            qreal scaleY = 1.0;

            switch (newState->fillMode)
            {
                case Background::Stretch:
                    break;
                case Background::PreserveAspectWidth:
                    scaleX = surfaceRatio / sourceRatio;
                    break;
                case Background::PreserveAspectSquare:
                    if (sourceSize.width() > sourceSize.height())
                    {
                        scaleX = qMin<qreal>(1.0, sourceRatio) * surfaceRatio;
                        scaleY = qMin<qreal>(1.0, sourceRatio) / sourceRatio;
                    } else {
                        scaleX = qMin<qreal>(1.0, sourceRatio) * surfaceRatio / sourceRatio;
                        scaleY = qMin<qreal>(1.0, sourceRatio);
                    }
                    break;
            }

            QMatrix4x4 sourceMatrix;
            sourceMatrix.translate(sourceSubRect.x(), sourceSubRect.y());
            sourceMatrix.scale(sourceSubRect.width(), sourceSubRect.height());

            sourceMatrix *= transformMatrix;
            sourceMatrix.scale(float(scaleX), float(scaleY));

            program->setUniformValue(id_sourceMatrix, sourceMatrix);

            if (id_clip != -1)
            {
                QPointF center = sourceSubRect.center();
                program->setUniformValue(id_clip, QVector4D(center.x(), center.y(), sourceSubRect.width() / 2, sourceSubRect.height() / 2));
            }
        }
    }

    if (id_patternTexture != -1)
    {
        if (!oldState || oldState->pattern != newState->pattern)
        {
            functions->glActiveTexture(GL_TEXTURE0 + activeTexture);
            program->setUniformValue(id_patternTexture, activeTexture);

            if (pattern)
            {
                if (pattern->isAtlasTexture())
                    pattern = pattern->removedFromAtlas();
                pattern->setFiltering(QSGTexture::Linear);
                pattern->setVerticalWrapMode(QSGTexture::Repeat);
                pattern->setHorizontalWrapMode(QSGTexture::Repeat);
                pattern->bind();
            } else {
                functions->glBindTexture(GL_TEXTURE_2D, 0);
            }
        }

        ++activeTexture;
    }

    if (id_patternMatrix != -1 && (!oldState || oldState->pattern != newState->pattern)) {
        QMatrix4x4 patternMatrix;

        QSizeF patternSize = newState->patternSize.isValid() || !pattern
                                ? newState->patternSize
                                : pattern->textureSize();

        if (patternSize.isValid())
        {
            patternMatrix.scale(1.0 / patternSize.width(), (mirrored ? -1.0 : 1.0) / patternSize.height());
            patternMatrix.scale(0.5 * surfaceSize.width(), 0.5 * surfaceSize.height());
        }

        program->setUniformValue(id_patternMatrix, patternMatrix);
    }

    if (!newState->resolved[m_aspect])
    {
        newState->resolved[m_aspect] = true;

        for (auto &uniform: newState->uniforms)
        {
            uniform.location[m_aspect] = program->uniformLocation(uniform.name);
        }
    }

    auto itNEW = newState->uniforms.begin();
    if (oldState) {
        auto oldIT = oldState->uniforms.begin();

        for (; itNEW != newState->uniforms.end() && oldIT != oldState->uniforms.end(); ++itNEW, ++oldIT) {
            if ((itNEW->location[m_aspect] == -1) || (itNEW->compare(*oldIT, m_aspect) == 0)) {
                continue;
            }

            itNEW->set(program, functions, activeTexture, m_aspect);
        }
    }

    for (; itNEW != newState->uniforms.end(); ++itNEW)
    {
        if (itNEW->location[m_aspect] != -1)
            itNEW->set(program, functions, activeTexture, m_aspect);
    }

    if (activeTexture > 1) {
        functions->glActiveTexture(GL_TEXTURE0);
    }
}

void InteriorShader::initialize()
{
    QOpenGLShaderProgram *program = QSGMaterialShader::program();

    id_positionMatrix = program->uniformLocation("positionMatrix");
    id_transformMatrix = program->uniformLocation("transformMatrix");
    id_sourceTexture = program->uniformLocation("sourceTexture");
    id_sourceMatrix = program->uniformLocation("sourceMatrix");
    id_patternTexture = program->uniformLocation("patternTexture");
    id_patternMatrix = program->uniformLocation("patternMatrix");
    id_clip = program->uniformLocation("silica_backgroundClip");
}

// InteriorMaterial methods
InteriorMaterial::InteriorMaterial(MaterialState &state, Uniform::Aspect aspect)
    : state(state)
    , m_aspect(aspect)
{

}

QSGMaterialType *InteriorMaterial::type() const
{
    return &state.shader->interiorType;
}

QSGMaterialShader *InteriorMaterial::createShader() const
{
    return const_cast<BackgroundState*>(state.shader.data())->createInteriorShader();
}

int InteriorMaterial::compare(const QSGMaterial *other) const
{
    return state.compare(static_cast<const InteriorMaterial *>(other)->state, m_aspect);
}

// InteriorAlphaShader methods
InteriorAlphaShader::InteriorAlphaShader(
        const QByteArray &vertex,
        const QByteArray &fragment,
        char const *const *attributeNames,
        Uniform::Aspect aspect)
    : InteriorShader(vertex, fragment, attributeNames, aspect)
    , id_opacity(-1)
{

}

void InteriorAlphaShader::updateState(
        const RenderState &state, QSGMaterial *newMaterial, QSGMaterial *oldMaterial)
{
    InteriorShader::updateState(state, newMaterial, oldMaterial);

    if (id_opacity != -1 && state.isOpacityDirty()) {
        program()->setUniformValue(id_opacity, state.opacity());
    }
}

void InteriorAlphaShader::initialize()
{
    InteriorShader::initialize();

    id_opacity = program()->uniformLocation("silica_opacity");
}

// InteriorAlphaMaterial methods
InteriorAlphaMaterial::InteriorAlphaMaterial(MaterialState &state, Uniform::Aspect aspect)
    : InteriorMaterial(state, aspect)
{
}

QSGMaterialType *InteriorAlphaMaterial::type() const
{
    return &state.shader->interiorAlphaType;
}

QSGMaterialShader *InteriorAlphaMaterial::createShader() const
{
    return state.shader->createInteriorAlphaShader();
}

// CornerShader methods
CornerShader::CornerShader(
        const QByteArray &vertex, const QByteArray &fragment, char const *const *attributeNames)
    : InteriorAlphaShader(vertex, fragment, attributeNames, Uniform::Corner)
    , id_edge(-1)
{
}

void CornerShader::updateState(
        const RenderState &state, QSGMaterial *newMaterial, QSGMaterial *oldMaterial)
{
    InteriorAlphaShader::updateState(state, newMaterial, oldMaterial);

    const float radius = static_cast<CornerMaterial *>(newMaterial)->state.radius;
    if (id_edge != -1
            && (!oldMaterial || static_cast<CornerMaterial *>(oldMaterial)->state.radius != radius)) {
        // Squared distances: the edge fades out over one pixel.
        const float outer = radius + 0.5f;
        const float inner = radius - 0.5f;
        program()->setUniformValue(id_edge, outer * outer, inner * inner);
    }
}

void CornerShader::initialize()
{
    InteriorAlphaShader::initialize();

    id_edge = program()->uniformLocation("silica_edge");
}

// CornerMaterial methods
CornerMaterial::CornerMaterial(MaterialState &state)
    : InteriorAlphaMaterial(state, Uniform::Corner)
{
}

QSGMaterialType *CornerMaterial::type() const
{
    return &state.shader->cornerType;
}

QSGMaterialShader *CornerMaterial::createShader() const
{
    return state.shader->createCornerShader();
}

int CornerMaterial::compare(const QSGMaterial *other) const
{
    const int comparison = InteriorAlphaMaterial::compare(other);
    return comparison != 0
            ? comparison
            : compareAttributes(state.radius, static_cast<const CornerMaterial *>(other)->state.radius);
}

// BackgroundNode methods
BackgroundNode::BackgroundNode(const BackgroundState::Pointer &shader)
    : m_materialState(shader)
{
    setFlag(UsePreprocess, true);
    appendChildNode(&m_interiorNode);

    m_interiorMaterial.setFlag(QSGMaterial::Blending, false);
    m_interiorAlphaMaterial.setFlag(QSGMaterial::Blending, true);
    m_cornerMaterial.setFlag(QSGMaterial::Blending, true);

    m_interiorNode.setOpaqueMaterial(&m_interiorMaterial);
    m_interiorNode.setMaterial(&m_interiorAlphaMaterial);
    m_interiorNode.setGeometry(&m_interiorGeometry);

    m_cornerNode.setMaterial(&m_cornerMaterial);
    m_cornerNode.setGeometry(&m_cornerGeometry);
}

BackgroundNode::~BackgroundNode()
{
    for (Uniform &uniform : m_materialState.uniforms) {
        uniform.releaseTexture();
    }
}

void BackgroundNode::setGeometry(const QRectF &rectangle, qreal radius, Corners::Flags corners)
{
    if (m_rectangle == rectangle && m_materialState.radius == float(radius) && m_corners == corners) {
        return;
    }

    const bool hadCorners = m_materialState.radius > 0;
    if (!corners) {
        radius = 0;
    }
    if (radius > 0 && !hadCorners) {
        appendChildNode(&m_cornerNode);
    } else if (radius <= 0 && hadCorners) {
        removeChildNode(&m_cornerNode);
    }

    m_rectangle = rectangle;
    m_corners = corners;
    m_materialState.radius = radius;

    const float r = radius;
    const float left = rectangle.x();
    const float top = rectangle.y();
    const float right = left + float(rectangle.width());
    const float bottom = top + float(rectangle.height());
    const float width = rectangle.width();
    const float height = rectangle.height();
    const bool normalized = m_materialState.shader->includeNormalizedPosition;

    // An octagon inside the rounded corners, as a triangle strip.
    const float interior[8][2] = {
        { right - r, top }, { left + r, top },
        { right, top + r }, { left, top + r },
        { right, bottom - r }, { left, bottom - r },
        { right - r, bottom }, { left + r, bottom }
    };
    for (int i = 0; i < 8; ++i) {
        const float x = interior[i][0];
        const float y = interior[i][1];
        if (normalized) {
            m_interiorGeometry.vertexDataAsTexturedPoint2D()[i].set(x, y, x / width, y / height);
        } else {
            m_interiorGeometry.vertexDataAsPoint2D()[i].set(x, y);
        }
    }
    m_interiorNode.markDirty(DirtyGeometry);

    // A triangle for each corner, joined by degenerate ones. The last two values are the
    // distance from the centre of the corner's circle.
    const float tl = corners & Corners::TopLeft ? r : 0;
    const float tr = corners & Corners::TopRight ? r : 0;
    const float br = corners & Corners::BottomRight ? r : 0;
    const float bl = corners & Corners::BottomLeft ? r : 0;
    const float corner[12][4] = {
        { left, top + r, 0, tl }, { left, top, tl, tl }, { left + r, top, tl, 0 },
        { right - r, top, tr, 0 }, { right, top, tr, tr }, { right, top + r, 0, tr },
        { right, bottom - r, 0, br }, { right, bottom, br, br }, { right - r, bottom, br, 0 },
        { left + r, bottom, bl, 0 }, { left, bottom, bl, bl }, { left, bottom - r, 0, bl }
    };
    for (int i = 0; i < 12; ++i) {
        const float *v = corner[i];
        if (normalized) {
            static_cast<CornerVertex *>(m_cornerGeometry.vertexData())[i].set(
                        v[0], v[1], v[0] / width, v[1] / height, v[2], v[3]);
        } else {
            m_cornerGeometry.vertexDataAsTexturedPoint2D()[i].set(v[0], v[1], v[2], v[3]);
        }
    }
    m_cornerNode.markDirty(DirtyGeometry);
}

void BackgroundNode::setBlending(bool blending)
{
    if (m_blending != blending) {
        m_blending = blending;
        m_interiorMaterial.setFlag(QSGMaterial::Blending, blending);
    }
}

bool BackgroundNode::setTransformItem(QQuickItem *transformItem)
{
    QSGTransformNode *transform = transformItem
            ? QQuickItemPrivate::get(transformItem)->itemNode()
            : nullptr;
    if (m_materialState.sourceTransform == transform) {
        return false;
    }
    m_materialState.sourceTransform = transform;
    return true;
}

bool BackgroundNode::setFillMode(Background::FillMode mode)
{
    if (m_materialState.fillMode == mode) {
        return false;
    }
    m_materialState.fillMode = mode;
    return true;
}

bool BackgroundNode::setPatternSize(const QSizeF &size)
{
    if (m_materialState.patternSize == size) {
        return false;
    }
    m_materialState.patternSize = size;
    return true;
}

bool BackgroundNode::setProvider(QSGTextureProvider **current, QQuickItem *item)
{
    QSGTextureProvider *provider = item && item->isTextureProvider()
            ? item->textureProvider()
            : nullptr;
    if (*current == provider) {
        return false;
    }
    if (*current) {
        disconnect(*current, &QSGTextureProvider::textureChanged, this, &BackgroundNode::materialChanged);
        disconnect(*current, &QObject::destroyed, this, &BackgroundNode::providerDestroyed);
    }
    *current = provider;
    if (provider) {
        connect(provider, &QSGTextureProvider::textureChanged, this, &BackgroundNode::materialChanged);
        connect(provider, &QObject::destroyed, this, &BackgroundNode::providerDestroyed);
    }
    return true;
}

bool BackgroundNode::setSource(QQuickItem *sourceItem)
{
    return setProvider(&m_materialState.source, sourceItem);
}

bool BackgroundNode::setPattern(QQuickItem *patternItem)
{
    return setProvider(&m_materialState.pattern, patternItem);
}

bool BackgroundNode::setUniforms(
        Material *material, Background *item, QQmlEngine *engine, QQuickWindow *window)
{
    const std::vector<Uniform> &shaderUniforms = m_materialState.shader->uniforms;
    if (shaderUniforms.empty()) {
        return false;
    }

    const QMetaObject * const materialMeta = material->metaObject();
    const QMetaObject * const itemMeta = item->metaObject();
    std::vector<Uniform> &uniforms = m_materialState.uniforms;
    bool changed = false;

    if (uniforms.empty()) {
        // Bind each uniform to a property which QML added to the material, or else to the item.
        changed = true;

        QObject::disconnect(item, nullptr, item, nullptr);

        const QMetaObject &materialBase = Material::staticMetaObject;
        const QMetaObject &itemBase = Background::staticMetaObject;
        const QMetaMethod updateMaterial = materialBase.method(materialBase.indexOfSlot("updateAttributes()"));
        const QMetaMethod updateItem = itemBase.method(itemBase.indexOfSlot("update()"));

        for (Uniform uniform : shaderUniforms) {
            uniform.propertyIndex = materialMeta->indexOfProperty(uniform.name);
            uniform.fromMaterial = uniform.propertyIndex >= materialBase.propertyCount();
            if (uniform.fromMaterial) {
                const QMetaProperty property = materialMeta->property(uniform.propertyIndex);
                if (property.hasNotifySignal()) {
                    QObject::connect(material, property.notifySignal(), material, updateMaterial, Qt::UniqueConnection);
                }
            } else {
                uniform.propertyIndex = itemMeta->indexOfProperty(uniform.name);
                if (uniform.propertyIndex < itemBase.propertyCount()) {
                    continue;
                }
                const QMetaProperty property = itemMeta->property(uniform.propertyIndex);
                if (property.hasNotifySignal()) {
                    QObject::connect(item, property.notifySignal(), item, updateItem);
                }
            }
            uniforms.push_back(uniform);
        }
    }

    for (Uniform &uniform : uniforms) {
        changed |= uniform.fromMaterial
                ? uniform.read(material, materialMeta, engine, window)
                : uniform.read(item, itemMeta, engine, window);
    }
    return changed;
}

void BackgroundNode::preprocess()
{
    const auto updateTexture = [](QSGTextureProvider *provider) {
        if (auto texture = qobject_cast<QSGDynamicTexture *>(provider ? provider->texture() : nullptr)) {
            texture->updateTexture();
        }
    };

    updateTexture(m_materialState.source);
    updateTexture(m_materialState.pattern);
    for (const Uniform &uniform : m_materialState.uniforms) {
        if (uniform.type == Uniform::Sampler2D) {
            updateTexture(uniform.texture.provider);
        }
    }
}

void BackgroundNode::materialChanged()
{
    m_interiorNode.markDirty(DirtyMaterial);
    m_cornerNode.markDirty(DirtyMaterial);
}

void BackgroundNode::providerDestroyed()
{
    const QObject * const provider = sender();
    bool changed = false;

    if (m_materialState.source == provider) {
        m_materialState.source = nullptr;
        changed = true;
    }
    if (m_materialState.pattern == provider) {
        m_materialState.pattern = nullptr;
        changed = true;
    }
    for (Uniform &uniform : m_materialState.uniforms) {
        if (uniform.type == Uniform::Sampler2D && uniform.texture.provider == provider) {
            uniform.texture = { nullptr, false };
            changed = true;
        }
    }
    if (changed) {
        materialChanged();
    }
}

// Material methods
static const QString &defaultVertexShader()
{
    static const QString shader = QStringLiteral(R"(
 attribute highp vec4 position;

 uniform highp mat4 positionMatrix;
 uniform highp mat4 sourceMatrix;
 uniform highp mat4 patternMatrix;

 varying highp vec2 sourceCoord;
 varying highp vec2 patternCoord;

 void backgroundMain() {
     gl_Position = positionMatrix * position;
     sourceCoord = (sourceMatrix * gl_Position).xy;
     patternCoord = (patternMatrix * gl_Position).xy;
 }
)");
    return shader;
}

static const QString &defaultFragmentShader()
{
    static const QString shader = QStringLiteral(R"(
 uniform lowp sampler2D sourceTexture;
 uniform lowp sampler2D patternTexture;

 varying highp vec2 sourceCoord;
 varying highp vec2 patternCoord;

 void backgroundMain() {
     lowp vec4 pattern = texture2D(patternTexture, patternCoord) * 0.1;

     gl_FragColor = background2D(sourceTexture, sourceCoord);
     gl_FragColor = (gl_FragColor * (1.0 - pattern.a)) + pattern;
 }
)");
    return shader;
}

Material::Material(QObject *parent)
    : QObject(parent)
    , m_vertexShader(defaultVertexShader())
    , m_fragmentShader(defaultFragmentShader())
{
}

Material::~Material()
{
}

void Material::markShaderChanged()
{
    if (!m_shaderChanged) {
        m_shaderChanged = true;
        if (!m_attributesChanged) {
            emit materialChanged();
        }
    }
}

void Material::updateAttributes()
{
    if (!m_attributesChanged) {
        m_attributesChanged = true;
        if (!m_shaderChanged) {
            emit materialChanged();
        }
    }
}

void Material::setVertexShader(const QString &shader)
{
    if (m_vertexShader != shader) {
        m_vertexShader = shader;
        emit vertexShaderChanged();
        markShaderChanged();
    }
}

void Material::resetVertexShader()
{
    setVertexShader(defaultVertexShader());
}

void Material::setFragmentShader(const QString &shader)
{
    if (m_fragmentShader != shader) {
        m_fragmentShader = shader;
        emit fragmentShaderChanged();
        markShaderChanged();
    }
}

void Material::resetFragmentShader()
{
    setFragmentShader(defaultFragmentShader());
}

void Material::setPatternSize(const QSizeF &size)
{
    if (m_patternSize != size) {
        m_patternSize = size;
        emit patternSizeChanged();
        updateAttributes();
    }
}

void Material::resetPatternSize()
{
    setPatternSize(QSizeF());
}

void Material::setBlending(bool blending)
{
    if (m_blending != blending) {
        m_blending = blending;
        emit blendingChanged();
        updateAttributes();
    }
}

void Material::addVisible()
{
    if (++m_visibleCount == 1) {
        emit visibleChanged();
    }
}

void Material::releaseVisible()
{
    if (--m_visibleCount == 0) {
        emit visibleChanged();
    }
}

QSGNode *Material::updatePaintNode(QSGNode *oldNode, Background *background)
{
    BackgroundNode *node = static_cast<BackgroundNode *>(oldNode);

    const QRectF rectangle = background->boundingRect();
    if (rectangle.isEmpty() || m_vertexShader.isEmpty() || m_fragmentShader.isEmpty()) {
        delete node;
        return nullptr;
    }

    if (m_shaderChanged) {
        m_shaderChanged = false;
        ++m_serial;
    }
    m_attributesChanged = false;

    if (!m_state || m_state->serial != m_serial) {
        m_state = new BackgroundState(m_vertexShader, m_fragmentShader, m_serial);
    }

    if (node && node->shaderSerial() != m_serial) {
        delete node;
        node = nullptr;
    }
    if (!node) {
        node = new BackgroundNode(m_state);
    }

    node->setGeometry(rectangle, background->radius(), background->roundedCorners());
    node->setBlending(m_blending);

    bool changed = node->setTransformItem(background->transformItem());
    changed |= node->setFillMode(background->fillMode());
    changed |= node->setPatternSize(m_patternSize);
    changed |= node->setSource(background->sourceItem());
    changed |= node->setPattern(background->patternItem());
    changed |= node->setUniforms(this, background, qmlEngine(background), background->window());

    if (changed) {
        node->materialChanged();
    }
    return node;
}

}}}
