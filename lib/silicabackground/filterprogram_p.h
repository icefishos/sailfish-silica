// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_BACKGROUND_FILTERPROGRAM_P_H
#define SAILFISH_SILICA_BACKGROUND_FILTERPROGRAM_P_H

#include "abstractfilter.h"
#include "fill.h"
#include "kernel.h"
#include "task.h"
#include "uniform_p.h"

#include <QHash>
#include <QMetaObject>
#include <QSharedData>

#include <vector>

QT_BEGIN_NAMESPACE
class QOpenGLContext;
class QOpenGLShaderProgram;
QT_END_NAMESPACE

namespace Sailfish { namespace Silica { namespace Background {

// The flat list of drawing steps which a filter and its children stand for.
class FilterProgram : public QSharedData
{
public:
    struct Shader
    {
        QByteArray vertex;
        QByteArray fragment;
        std::vector<Uniform> uniforms;  // those from the filter's own properties have their values
    };

    struct Convolution
    {
        Kernel kernel;
        QSize size;     // not positive: keep the size
        Fill::Mode mode;
        int maximumScale;

        QSize targetSize(const QSize &sourceSize) const;
    };

    struct Step
    {
        enum Type { Shade, Convolve };

        Type type;
        int index;
    };

    ~FilterProgram();

    Shader &addShader(const QString &vertex, const QString &fragment);
    void addConvolution(const Convolution &convolution);
    QSize targetSize(const QSize &sourceSize) const;

    std::vector<Step> steps;
    std::vector<Shader> shaders;
    std::vector<Convolution> convolutions;
};

typedef QExplicitlySharedDataPointer<FilterProgram> FilterProgramPointer;

// A program with the values of its uniforms.
class FilterTask : public Task
{
public:
    explicit FilterTask(const FilterProgramPointer &program);
    ~FilterTask() override;

    const FilterProgramPointer &program() const { return m_program; }

    void readProperties(QObject *properties, int propertyOffset, QQuickWindow *window, const QMetaMethod &update);
    void readProperties(const QVariantMap &properties);

    bool takeDirty() override;
    QSize targetSize(const QSize &sourceSize) const override;
    void execute(const TextureInfo &source, const TextureInfo &target) override;

private:
    void disconnectProperties();

    const FilterProgramPointer m_program;
    std::vector<std::vector<Uniform>> m_uniforms;  // of each shader
    std::vector<QMetaObject::Connection> m_connections;
    bool m_dirty = true;
};

// Draws filters in one OpenGL context. It keeps the shaders and intermediate textures.
class FilterRenderer
{
public:
    static FilterRenderer *current();
    ~FilterRenderer();

    void execute(const FilterProgram &program, std::vector<std::vector<Uniform>> &uniforms,
                 const TextureInfo &source, const TextureInfo &target);

private:
    struct Texture
    {
        GLuint id;
        GLenum format;
        QSize size;
        int lastUse;
    };

    struct Program
    {
        QOpenGLShaderProgram *program = nullptr;    // null if it did not compile
        int position = -1;
        int textureCoord = -1;
        int lastUse = 0;
    };

    explicit FilterRenderer(QOpenGLContext *context);

    void upload(const TextureInfo &source);
    void shade(const FilterProgram::Shader &shader, std::vector<Uniform> &uniforms, bool last);
    void convolve(const FilterProgram::Convolution &convolution, bool last);
    void blurAndResize(const Kernel &kernel, const QSize &size, bool last);
    void copy(const QSize &size, bool last);

    Program &program(const QByteArray &vertex, const QByteArray &fragment);
    void begin(const Program &program);
    void draw(const Program &program, const float *quad, const QSize &size, bool last);
    void removeUnused();

    QOpenGLContext * const m_context;
    QOpenGLFunctions * const m_functions;
    GLuint m_framebuffer = 0;
    std::vector<Texture> m_textures;
    QHash<QByteArray, Program> m_programs;
    TextureInfo m_current;      // the result of the steps so far
    TextureInfo m_target;
    bool m_drawn = false;
    int m_use = 0;
};

}}}

#endif
