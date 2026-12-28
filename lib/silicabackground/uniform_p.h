// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_BACKGROUND_UNIFORM_P_H
#define SAILFISH_SILICA_BACKGROUND_UNIFORM_P_H

#include <QByteArray>
#include <QOpenGLFunctions>
#include <QString>
#include <QVariant>

#include <vector>

QT_BEGIN_NAMESPACE
class QMetaObject;
class QOpenGLShaderProgram;
class QQmlEngine;
class QQuickWindow;
class QSGTextureProvider;
QT_END_NAMESPACE

namespace Sailfish { namespace Silica { namespace Background {

// Three-way comparison of pairs of values: the first pair that differs decides.
inline int compareAttributes() { return 0; }

template <typename T, typename... Rest>
int compareAttributes(const T &left, const T &right, const Rest &... rest)
{
    return left < right ? -1 : (right < left ? 1 : compareAttributes(rest...));
}

// A uniform of a material's shaders and the value of the property it is bound to.
class Uniform
{
public:
    enum Type { Float, Vec2, Vec3, Vec4, Mat4, Sampler2D };
    enum Aspect { Interior, InteriorAlpha, Corner };

    static std::vector<Uniform> parse(const QString &vertexShader, const QString &fragmentShader);

    int compare(const Uniform &other, Aspect aspect) const;
    void set(QOpenGLShaderProgram *program, QOpenGLFunctions *functions,
             GLuint &activeTexture, Aspect aspect) const;

    // These return true if the value changed.
    bool read(const QObject *object, const QMetaObject *metaObject, QQmlEngine *engine, QQuickWindow *window);
    bool setValue(const QVariant &value, QQmlEngine *engine, QQuickWindow *window);

    void releaseTexture();

    Type type = Float;
    bool fromMaterial = false;  // or from the filter; not from the item
    int location[3] = { -1, -1, -1 };
    int propertyIndex = -1;
    QByteArray name;
    union {
        float values[16];
        struct {
            QSGTextureProvider *provider;
            bool ownsProvider;
        } texture;
    };

    Uniform() : values {} {}

private:
    static void parse(std::vector<Uniform> *uniforms, const QString &shader);
    bool setValues(std::initializer_list<float> newValues);
};

}}}

#endif
