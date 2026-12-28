// SPDX-License-Identifier: LGPL-2.1-only

#include "roundedwindowcorners.h"

#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQuickWindow>
#include <QRunnable>
#include <QSurface>
#include <QVector>

#include "logging.h"

namespace {

// "corner" is the distance from the centre of the corner's circle.
const char *vertexShader =
    "attribute highp vec4 vertex;\n"
    "varying highp vec2 corner;\n"
    "void main() {\n"
    "    gl_Position = vec4(vertex.xy, 0.0, 1.0);\n"
    "    corner = vertex.zw;\n"
    "}\n";

const char *fragmentShader =
    "varying highp vec2 corner;\n"
    "uniform highp vec2 edge;\n"
    "void main() {\n"
    "    gl_FragColor = vec4(1.0 - smoothstep(edge.x, edge.y, dot(corner, corner)));\n"
    "}\n";

class CleanupJob : public QRunnable
{
public:
    CleanupJob(QOpenGLShaderProgram *program, QOpenGLBuffer *buffer)
        : m_program(program)
        , m_buffer(buffer)
    {
    }

    ~CleanupJob() override
    {
        delete m_program;
        delete m_buffer;
    }

    void run() override {}

private:
    QOpenGLShaderProgram *m_program;
    QOpenGLBuffer *m_buffer;
};

} // namespace

RoundedWindowCorners::RoundedWindowCorners(QQuickItem *parent)
    : QQuickItem(parent)
{
    setFlag(ItemHasContents);
}

void RoundedWindowCorners::setRadius(qreal radius)
{
    if (m_radius != radius) {
        m_radius = radius;
        update();
        emit radiusChanged();
    }
}

void RoundedWindowCorners::setCorners(Corners corners)
{
    if (m_corners != corners) {
        m_corners = corners;
        update();
        emit cornersChanged();
    }
}

void RoundedWindowCorners::itemChange(ItemChange change, const ItemChangeData &value)
{
    if (change == ItemSceneChange) {
        if (window())
            disconnect(window(), nullptr, this, nullptr);
        if (value.window) {
            connect(value.window, &QQuickWindow::afterRendering,
                    this, &RoundedWindowCorners::render, Qt::DirectConnection);
            connect(value.window, &QQuickWindow::sceneGraphInvalidated,
                    this, &RoundedWindowCorners::invalidateSceneGraph, Qt::DirectConnection);
        }
    }
    QQuickItem::itemChange(change, value);
}

void RoundedWindowCorners::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickItem::geometryChanged(newGeometry, oldGeometry);
    update();
}

// Nothing is drawn with the scene, this only hands the values to the render thread.
QSGNode *RoundedWindowCorners::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    delete oldNode;
    m_renderRadius = m_radius;
    m_renderCorners = m_corners;
    m_renderRect = mapRectToScene(boundingRect());
    m_dirty = true;
    return nullptr;
}

void RoundedWindowCorners::releaseResources()
{
    if ((m_program || m_buffer) && window()) {
        window()->scheduleRenderJob(new CleanupJob(m_program, m_buffer),
                                    QQuickWindow::AfterSynchronizingStage);
        m_program = nullptr;
        m_buffer = nullptr;
    }
}

void RoundedWindowCorners::invalidateSceneGraph()
{
    delete m_program;
    m_program = nullptr;
    delete m_buffer;
    m_buffer = nullptr;
}

bool RoundedWindowCorners::createProgram()
{
    m_program = new QOpenGLShaderProgram;
    m_program->addShaderFromSourceCode(QOpenGLShader::Vertex, vertexShader);
    m_program->addShaderFromSourceCode(QOpenGLShader::Fragment, fragmentShader);
    if (!m_program->link()) {
        qCWarning(lcSilicaCoreLog) << "RoundedWindowCorners:" << m_program->log();
        return false;
    }
    m_positionLocation = m_program->attributeLocation("vertex");
    m_edgeLocation = m_program->uniformLocation("edge");
    return true;
}

void RoundedWindowCorners::uploadVertices()
{
    const float width = m_renderSize.width() / 2.f;
    const float height = m_renderSize.height() / 2.f;
    const float radius = m_renderRadius;

    QVector<float> vertices;
    vertices.reserve(4 * 3 * 4);
    // One triangle over the outer half of the corner's square.
    const auto append = [&](Corner corner, const QPointF &tip, int right, int down) {
        if (!m_renderCorners.testFlag(corner))
            return;
        const float x = tip.x() / width - 1;
        const float y = 1 - tip.y() / height;
        const float innerX = (tip.x() + right * radius) / width - 1;
        const float innerY = 1 - (tip.y() + down * radius) / height;
        vertices << x << innerY << radius << 0
                 << x << y << radius << radius
                 << innerX << y << 0 << radius;
    };
    append(TopLeft, m_renderRect.topLeft(), 1, 1);
    append(TopRight, m_renderRect.topRight(), -1, 1);
    append(BottomRight, m_renderRect.bottomRight(), -1, -1);
    append(BottomLeft, m_renderRect.bottomLeft(), 1, -1);

    m_vertexCount = vertices.count() / 4;
    m_buffer->allocate(vertices.constData(), vertices.count() * int(sizeof(float)));
}

void RoundedWindowCorners::render()
{
    if (m_renderRadius <= 0 || !m_renderCorners || !isVisible())
        return;
    QOpenGLContext *context = QOpenGLContext::currentContext();
    if (!context || (!m_program && !createProgram()) || !m_program->isLinked())
        return;

    if (!m_buffer) {
        m_buffer = new QOpenGLBuffer(QOpenGLBuffer::VertexBuffer);
        if (!m_buffer->create())
            return;
        m_dirty = true;
    }
    if (!m_buffer->isCreated())
        return;

    QOpenGLFunctions *gl = context->functions();
    m_program->bind();
    m_buffer->bind();
    const QSize size = context->surface()->size();
    if (m_dirty || size != m_renderSize) {
        m_dirty = false;
        m_renderSize = size;
        uploadVertices();
    }

    m_program->setAttributeBuffer(m_positionLocation, GL_FLOAT, 0, 4);
    m_program->enableAttributeArray(m_positionLocation);
    const float inner = m_renderRadius - 0.5;
    const float outer = m_renderRadius + 0.5;
    m_program->setUniformValue(m_edgeLocation, inner * inner, outer * outer);
    m_buffer->release();

    // Scale what is already drawn by the shader's alpha
    gl->glDisable(GL_DEPTH_TEST);
    gl->glDisable(GL_SCISSOR_TEST);
    gl->glDisable(GL_STENCIL_TEST);
    gl->glDisable(GL_CULL_FACE);
    gl->glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    gl->glEnable(GL_BLEND);
    gl->glBlendFunc(GL_ZERO, GL_SRC_ALPHA);
    gl->glDrawArrays(GL_TRIANGLES, 0, m_vertexCount);
    gl->glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    m_program->disableAttributeArray(m_positionLocation);
    m_program->release();
}
