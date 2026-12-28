// SPDX-License-Identifier: LGPL-2.1-only

#include "filterprogram_p.h"

#include <QLoggingCategory>
#include <QMetaProperty>
#include <QMutex>
#include <QOpenGLContext>
#include <QOpenGLShaderProgram>
#include <QVector2D>
#include <QtMath>
#include <QtQml>

#include <algorithm>
#include <cmath>

namespace Sailfish { namespace Silica { namespace Background {

namespace {

Q_LOGGING_CATEGORY(lcFilters, "org.sailfishos.silica.background.filters", QtWarningMsg)

const char * const defaultVertexShader =
        "attribute highp vec4 position;\n"
        "attribute highp vec2 textureCoord;\n"
        "varying highp vec2 sourceCoord;\n"
        "void main() {\n"
        "    gl_Position = position;\n"
        "    sourceCoord = textureCoord;\n"
        "}\n";

const char * const defaultFragmentShader =
        "uniform sampler2D sourceTexture;\n"
        "varying highp vec2 sourceCoord;\n"
        "void main() {\n"
        "    gl_FragColor = texture2D(sourceTexture, sourceCoord);\n"
        "}\n";

// Stands in for a shader with errors.
const char * const errorFragmentShader =
        "uniform sampler2D sourceTexture;\n"
        "varying highp vec2 sourceCoord;\n"
        "void main() {\n"
        "    gl_FragColor = mix(vec4(1.0, 0.0, 1.0, 1.0), texture2D(sourceTexture, sourceCoord), 0.2);\n"
        "}\n";

// Triangle strips: x, y, texture x, texture y. The turned ones swap the axes. One after the
// other they give the original orientation.
const float plainQuad[] = {
    -1, -1, 0, 0,
     1, -1, 1, 0,
    -1,  1, 0, 1,
     1,  1, 1, 1
};
const float turnedQuad[] = {
    -1, -1, 1, 0,
     1, -1, 1, 1,
    -1,  1, 0, 0,
     1,  1, 0, 1
};
const float turnedBackQuad[] = {
    -1, -1, 0, 1,
     1, -1, 0, 0,
    -1,  1, 1, 1,
     1,  1, 1, 0
};

const int maximumPrograms = 16;

int scaled(int length, float scale)
{
    return int(length * scale + 0.5f);
}

// The smallest kernel which covers all pixels that a change of the scale merges.
Kernel scaleKernel(float scale)
{
    const int count = int(std::ceil(float(scale / 0.6))) - 1;
    int size = Kernel::SampleSize5;
    while (size < Kernel::SampleSize33 && Kernel::weightCountForSampleSize(Kernel::SampleSize(size)) < count) {
        ++size;
    }
    return Kernel::gaussian(Kernel::SampleSize(size), scale);
}

// Blurs along one axis. Linear filtering reads two samples at once, between their centres.
QByteArray convolutionShader(int pairs)
{
    QByteArray shader =
            "uniform sampler2D sourceTexture;\n"
            "uniform highp vec2 samples[" + QByteArray::number(pairs + 1) + "];\n"   // weight, distance
            "varying highp vec2 sourceCoord;\n"
            "void main() {\n"
            "    gl_FragColor = texture2D(sourceTexture, sourceCoord) * samples[0].x";
    for (int i = 1; i <= pairs; ++i) {
        const QByteArray sample = "samples[" + QByteArray::number(i) + "]";
        for (const char *sign : { "-", "+" }) {
            shader += QByteArray("\n        + texture2D(sourceTexture, vec2(sourceCoord.x ") + sign + ' ' + sample
                    + ".y, sourceCoord.y)) * " + sample + ".x";
        }
    }
    return shader + ";\n}\n";
}

QMutex renderersMutex;
QHash<QOpenGLContext *, FilterRenderer *> renderers;

}

QSize FilterProgram::Convolution::targetSize(const QSize &sourceSize) const
{
    if (size.isEmpty()) {
        return sourceSize;
    }
    switch (mode) {
    case Fill::PreserveAspectFit:
        return sourceSize.scaled(size, Qt::KeepAspectRatio);
    case Fill::PreserveAspectByExpanding:
        return sourceSize.scaled(size, Qt::KeepAspectRatioByExpanding);
    default:
        return size;
    }
}

QSize FilterProgram::targetSize(const QSize &sourceSize) const
{
    QSize size = sourceSize;
    for (const Convolution &convolution : convolutions) {
        size = convolution.targetSize(size);
    }
    return size;
}

FilterProgram::~FilterProgram()
{
    for (Shader &shader : shaders) {
        for (Uniform &uniform : shader.uniforms) {
            uniform.releaseTexture();
        }
    }
}

FilterProgram::Shader &FilterProgram::addShader(const QString &vertex, const QString &fragment)
{
    Shader shader;
    shader.vertex = vertex.isEmpty() ? QByteArray(defaultVertexShader) : vertex.toUtf8();
    shader.fragment = fragment.isEmpty() ? QByteArray(defaultFragmentShader) : fragment.toUtf8();
    shader.uniforms = Uniform::parse(vertex, fragment);

    steps.push_back({ Step::Shade, int(shaders.size()) });
    shaders.push_back(shader);
    return shaders.back();
}

void FilterProgram::addConvolution(const Convolution &convolution)
{
    steps.push_back({ Step::Convolve, int(convolutions.size()) });
    convolutions.push_back(convolution);
}

FilterTask::FilterTask(const FilterProgramPointer &program)
    : m_program(program)
{
    for (const FilterProgram::Shader &shader : program->shaders) {
        m_uniforms.push_back(shader.uniforms);
    }
}

FilterTask::~FilterTask()
{
    disconnectProperties();
    for (std::vector<Uniform> &uniforms : m_uniforms) {
        for (Uniform &uniform : uniforms) {
            if (!uniform.fromMaterial) {    // the program owns the others
                uniform.releaseTexture();
            }
        }
    }
}

void FilterTask::disconnectProperties()
{
    for (const QMetaObject::Connection &connection : m_connections) {
        QObject::disconnect(connection);
    }
    m_connections.clear();
}

void FilterTask::readProperties(QObject *properties, int propertyOffset, QQuickWindow *window, const QMetaMethod &update)
{
    disconnectProperties();
    if (!properties) {
        return;
    }

    const QMetaObject * const metaObject = properties->metaObject();
    QQmlEngine * const engine = qmlEngine(properties);
    for (std::vector<Uniform> &uniforms : m_uniforms) {
        for (Uniform &uniform : uniforms) {
            if (uniform.fromMaterial) {
                continue;
            }
            uniform.propertyIndex = metaObject->indexOfProperty(uniform.name);
            if (uniform.propertyIndex < propertyOffset) {
                continue;
            }
            m_dirty |= uniform.read(properties, metaObject, engine, window);

            const QMetaProperty property = metaObject->property(uniform.propertyIndex);
            if (update.isValid() && property.hasNotifySignal()) {
                m_connections.push_back(QObject::connect(
                            properties, property.notifySignal(), properties, update));
            }
        }
    }
}

void FilterTask::readProperties(const QVariantMap &properties)
{
    for (std::vector<Uniform> &uniforms : m_uniforms) {
        for (Uniform &uniform : uniforms) {
            const auto it = properties.constFind(QString::fromUtf8(uniform.name));
            if (!uniform.fromMaterial && it != properties.constEnd()) {
                m_dirty |= uniform.setValue(*it, nullptr, nullptr);
            }
        }
    }
}

bool FilterTask::takeDirty()
{
    const bool dirty = m_dirty;
    m_dirty = false;
    return dirty;
}

QSize FilterTask::targetSize(const QSize &sourceSize) const
{
    return m_program->targetSize(sourceSize);
}

void FilterTask::execute(const TextureInfo &source, const TextureInfo &target)
{
    if (FilterRenderer *renderer = FilterRenderer::current()) {
        renderer->execute(*m_program, m_uniforms, source, target);
    }
}

FilterRenderer *FilterRenderer::current()
{
    QOpenGLContext * const context = QOpenGLContext::currentContext();
    if (!context) {
        return nullptr;
    }

    QMutexLocker locker(&renderersMutex);
    FilterRenderer *&renderer = renderers[context];
    if (!renderer) {
        renderer = new FilterRenderer(context);
        QObject::connect(context, &QOpenGLContext::aboutToBeDestroyed, context, [context] {
            QMutexLocker locker(&renderersMutex);
            delete renderers.take(context);
        }, Qt::DirectConnection);
    }
    return renderer;
}

FilterRenderer::FilterRenderer(QOpenGLContext *context)
    : m_context(context)
    , m_functions(context->functions())
{
    m_functions->glGenFramebuffers(1, &m_framebuffer);
}

FilterRenderer::~FilterRenderer()
{
    for (const Program &program : qAsConst(m_programs)) {
        delete program.program;
    }
    // The names mean nothing in another context.
    if (QOpenGLContext::currentContext() == m_context) {
        for (const Texture &texture : m_textures) {
            m_functions->glDeleteTextures(1, &texture.id);
        }
        m_functions->glDeleteFramebuffers(1, &m_framebuffer);
    }
}

void FilterRenderer::execute(const FilterProgram &program, std::vector<std::vector<Uniform>> &uniforms,
                             const TextureInfo &source, const TextureInfo &target)
{
    if (source.size.isEmpty() || target.size.isEmpty()) {
        return;
    }

    const GLenum switches[] = { GL_BLEND, GL_SCISSOR_TEST, GL_DEPTH_TEST, GL_STENCIL_TEST, GL_CULL_FACE };
    bool enabled[5];
    for (int i = 0; i < 5; ++i) {
        enabled[i] = m_functions->glIsEnabled(switches[i]);
        m_functions->glDisable(switches[i]);
    }
    GLint viewport[4];
    m_functions->glGetIntegerv(GL_VIEWPORT, viewport);
    GLint framebuffer = 0;
    m_functions->glGetIntegerv(GL_FRAMEBUFFER_BINDING, &framebuffer);

    ++m_use;
    m_target = target;
    m_drawn = false;
    m_functions->glActiveTexture(GL_TEXTURE0);
    m_functions->glBindBuffer(GL_ARRAY_BUFFER, 0);
    m_functions->glBindFramebuffer(GL_FRAMEBUFFER, m_framebuffer);
    upload(source);

    for (size_t i = 0; i < program.steps.size(); ++i) {
        const FilterProgram::Step &step = program.steps[i];
        const bool last = i + 1 == program.steps.size();
        if (step.type == FilterProgram::Step::Shade) {
            shade(program.shaders[step.index], uniforms[step.index], last);
        } else {
            convolve(program.convolutions[step.index], last);
        }
    }

    if (!m_drawn || m_current.size != target.size || (target.id && m_current.id != target.id)) {
        copy(target.size, true);
    }
    if (target.pixelData) {
        m_functions->glPixelStorei(GL_PACK_ALIGNMENT, 1);
        m_functions->glReadPixels(0, 0, target.size.width(), target.size.height(),
                                  target.format, GL_UNSIGNED_BYTE, target.pixelData);
        m_functions->glPixelStorei(GL_PACK_ALIGNMENT, 4);
    }

    m_functions->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, 0, 0);
    m_functions->glBindTexture(GL_TEXTURE_2D, 0);
    m_functions->glUseProgram(0);
    m_functions->glBindFramebuffer(GL_FRAMEBUFFER, framebuffer);
    m_functions->glViewport(viewport[0], viewport[1], viewport[2], viewport[3]);
    for (int i = 0; i < 5; ++i) {
        if (enabled[i]) {
            m_functions->glEnable(switches[i]);
        }
    }
    removeUnused();
}

void FilterRenderer::upload(const TextureInfo &source)
{
    m_current = source;
    m_current.pixelData = nullptr;
    if (source.id || !source.pixelData) {
        return;
    }

    Texture texture = { 0, source.format, source.size, 0 };     // not used again
    m_functions->glGenTextures(1, &texture.id);
    m_functions->glBindTexture(GL_TEXTURE_2D, texture.id);
    m_functions->glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    m_functions->glTexImage2D(GL_TEXTURE_2D, 0, source.format, source.size.width(), source.size.height(), 0,
                              source.format, GL_UNSIGNED_BYTE, source.pixelData);
    m_functions->glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    m_textures.push_back(texture);
    m_current.id = texture.id;
}

FilterRenderer::Program &FilterRenderer::program(const QByteArray &vertex, const QByteArray &fragment)
{
    const QByteArray key = vertex + '\0' + fragment;
    auto it = m_programs.find(key);
    if (it == m_programs.end()) {
        Program program;
        program.program = new QOpenGLShaderProgram;
        QOpenGLShaderProgram * const shaders = program.program;

        bool valid = shaders->addShaderFromSourceCode(QOpenGLShader::Vertex, vertex)
                && shaders->addShaderFromSourceCode(QOpenGLShader::Fragment, fragment)
                && shaders->link();
        if (!valid) {
            qCWarning(lcFilters) << "Filter shader failed to compile:" << shaders->log();
        } else {
            program.position = shaders->attributeLocation("position");
            program.textureCoord = shaders->attributeLocation("textureCoord");
            if (program.position == -1) {
                qCWarning(lcFilters) << "Filter vertex shader has no attribute called position";
                valid = false;
            }
        }
        if (!valid) {
            delete program.program;
            program.program = nullptr;
        }
        it = m_programs.insert(key, program);
    }
    it->lastUse = m_use;
    return *it;
}

void FilterRenderer::begin(const Program &program)
{
    program.program->bind();
    m_functions->glActiveTexture(GL_TEXTURE0);
    program.program->setUniformValue("sourceTexture", 0);
}

void FilterRenderer::draw(const Program &program, const float *quad, const QSize &size, bool last)
{
    TextureInfo output(0, m_target.format, size);
    if (last && m_target.id && size == m_target.size) {
        output.id = m_target.id;
    } else {
        for (Texture &texture : m_textures) {
            if (texture.id != m_current.id && texture.size == size && texture.format == output.format && texture.lastUse) {
                texture.lastUse = m_use;
                output.id = texture.id;
                break;
            }
        }
    }
    if (!output.id) {
        m_functions->glGenTextures(1, &output.id);
        m_functions->glBindTexture(GL_TEXTURE_2D, output.id);
        m_functions->glTexImage2D(GL_TEXTURE_2D, 0, output.format, size.width(), size.height(), 0,
                                  output.format, GL_UNSIGNED_BYTE, nullptr);
        m_functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        m_functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        m_functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        m_functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        m_textures.push_back({ output.id, output.format, size, m_use });
    }

    m_functions->glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, output.id, 0);
    m_functions->glViewport(0, 0, size.width(), size.height());

    m_functions->glBindTexture(GL_TEXTURE_2D, m_current.id);
    m_functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    m_functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    m_functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    m_functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    program.program->enableAttributeArray(program.position);
    program.program->setAttributeArray(program.position, quad, 2, 4 * sizeof(float));
    if (program.textureCoord != -1) {
        program.program->enableAttributeArray(program.textureCoord);
        program.program->setAttributeArray(program.textureCoord, quad + 2, 2, 4 * sizeof(float));
    }
    m_functions->glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    program.program->disableAttributeArray(program.position);
    if (program.textureCoord != -1) {
        program.program->disableAttributeArray(program.textureCoord);
    }

    m_current = output;
    m_drawn = true;
}

void FilterRenderer::shade(const FilterProgram::Shader &shader, std::vector<Uniform> &uniforms, bool last)
{
    const Program &shaders = program(shader.vertex, shader.fragment);
    if (!shaders.program) {
        const Program &error = program(defaultVertexShader, errorFragmentShader);
        begin(error);
        draw(error, plainQuad, m_current.size, last);
        return;
    }

    begin(shaders);
    GLuint activeTexture = 1;
    for (Uniform &uniform : uniforms) {
        uniform.location[Uniform::Interior] = shaders.program->uniformLocation(uniform.name);
        if (uniform.location[Uniform::Interior] != -1) {
            uniform.set(shaders.program, m_functions, activeTexture, Uniform::Interior);
        }
    }
    m_functions->glActiveTexture(GL_TEXTURE0);
    draw(shaders, plainQuad, m_current.size, last);
}

void FilterRenderer::copy(const QSize &size, bool last)
{
    const Program &shaders = program(defaultVertexShader, defaultFragmentShader);
    begin(shaders);
    draw(shaders, plainQuad, size, last);
}

void FilterRenderer::convolve(const FilterProgram::Convolution &convolution, bool last)
{
    const QSize target = convolution.targetSize(m_current.size);
    const QSize source = m_current.size;
    const float maximum = convolution.maximumScale;

    // A large change of the size is done in steps, from the target back to the source.
    std::vector<QSize> sizes = { target };
    QSize next = target;
    Kernel stepKernel = convolution.kernel;
    if (maximum > 1) {
        const bool shrink = target.width() * maximum < source.width() || target.height() * maximum < source.height();
        const bool grow = !shrink
                && (int(target.width() / maximum) > source.width() || int(target.height() / maximum) > source.height());
        if (shrink || grow) {
            const float factor = shrink ? maximum : 1 / maximum;
            if (stepKernel.isNull()) {
                stepKernel = scaleKernel(maximum);
            }
            next = QSize(scaled(target.width(), factor), scaled(target.height(), factor));
            do {
                sizes.push_back(next);
                next = QSize(scaled(next.width(), factor), scaled(next.height(), factor));
            } while (shrink ? next.width() < source.width() && next.height() < source.height()
                            : next.width() > source.width() && next.height() > source.height());
        }
    }

    // The first step makes up for the rest of the scale.
    Kernel kernel = convolution.kernel;
    if (kernel.isNull()) {
        if (next == source) {
            // As in Jolla's library: the final copy changes the size, without a blur.
            return;
        }
        const float x = float(qMax(next.width(), source.width())) / qMin(next.width(), source.width());
        kernel = stepKernel.isNull() ? scaleKernel(x) : Kernel::gaussian(stepKernel.sampleSize(), x);
    }

    while (!sizes.empty()) {
        const QSize size = sizes.back();
        sizes.pop_back();
        blurAndResize(kernel, size, last && sizes.empty());
        kernel = stepKernel;
    }
}

void FilterRenderer::blurAndResize(const Kernel &kernel, const QSize &size, bool last)
{
    const int pairs = kernel.weightCount() / 2;
    const Program &shaders = program(defaultVertexShader, convolutionShader(pairs));
    if (!shaders.program) {
        copy(size, last);
        return;
    }
    begin(shaders);

    // Each pass blurs along the x axis of its source and swaps the axes.
    const int samplesLocation = shaders.program->uniformLocation("samples");
    const float * const weights = kernel.weights();
    for (bool second : { false, true }) {
        const float pixel = 1.f / m_current.size.width();
        QVector<QVector2D> samples = { QVector2D(weights[0], 0) };
        for (int i = 1; i < kernel.weightCount(); i += 2) {
            const float weight = weights[i] + weights[i + 1];
            const float distance = weight > 0 ? (i * weights[i] + (i + 1) * weights[i + 1]) / weight : 0;
            samples.append(QVector2D(weight, distance * pixel));
        }
        shaders.program->setUniformValueArray(samplesLocation, samples.constData(), samples.size());

        if (second) {
            draw(shaders, turnedBackQuad, size, last);
        } else {
            draw(shaders, turnedQuad, QSize(m_current.size.height(), size.width()), false);
        }
    }
}

void FilterRenderer::removeUnused()
{
    // Keep what this run and the one before it used, so that an animation reuses its textures.
    const auto end = std::remove_if(m_textures.begin(), m_textures.end(), [this](const Texture &texture) {
        if (texture.lastUse >= m_use - 1 && texture.lastUse > 0) {
            return false;
        }
        m_functions->glDeleteTextures(1, &texture.id);
        return true;
    });
    m_textures.erase(end, m_textures.end());

    while (m_programs.size() > maximumPrograms) {
        const auto oldest = std::min_element(m_programs.begin(), m_programs.end(),
                [](const Program &left, const Program &right) { return left.lastUse < right.lastUse; });
        if (oldest->lastUse == m_use) {
            break;
        }
        delete oldest->program;
        m_programs.erase(oldest);
    }
}

}}}
