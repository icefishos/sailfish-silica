// SPDX-License-Identifier: LGPL-2.1-only

#include "uniform_p.h"

#include <QColor>
#include <QCoreApplication>
#include <QMatrix4x4>
#include <QMetaProperty>
#include <QOpenGLShaderProgram>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSGTexture>
#include <QSGTextureProvider>
#include <QUrl>
#include <QVector2D>
#include <QVector3D>
#include <QVector4D>

#include <private/qquickpixmapcache_p.h>

#include <algorithm>

namespace Sailfish { namespace Silica { namespace Background {

namespace {

const int valueCounts[] = { 1, 2, 3, 4, 16 };

// Names which are set by the material itself.
const char * const reservedNames[] = {
    "silica_opacity",
    "silica_edge",
    "silica_corner",
    "silica_c",
    "silica_backgroundClip",
    "position",
    "positionMatrix",
    "transformMatrix",
    "backgroundTexture",
    "backgroundMatrix",
    "patternTexture",
    "patternMatrix",
    "sourceCoord",
    "sourceTexture",
    "textureCoord"
};

// QQuickPixmap belongs to the GUI thread, its texture to the render thread.
class Pixmap : public QObject
{
public:
    QQuickPixmap pixmap;
};

class PixmapTextureProvider : public QSGTextureProvider
{
public:
    explicit PixmapTextureProvider(QQuickWindow *window)
        : m_window(window)
        , m_pixmap(new Pixmap)
    {
        m_pixmap->moveToThread(QCoreApplication::instance()->thread());
    }

    ~PixmapTextureProvider() override
    {
        delete m_texture;
        m_pixmap->deleteLater();
    }

    bool load(QQmlEngine *engine, const QUrl &url)
    {
        if (m_url == url) {
            return false;
        }

        delete m_texture;
        m_texture = nullptr;
        m_url = url;
        m_pixmap->pixmap.load(engine, url);

        if (m_window && m_pixmap->pixmap.isReady()) {
            if (QQuickTextureFactory *factory = m_pixmap->pixmap.textureFactory()) {
                m_texture = factory->createTexture(m_window);
            }
        }
        return true;
    }

    QSGTexture *texture() const override { return m_texture; }

private:
    QQuickWindow * const m_window;
    Pixmap * const m_pixmap;
    QSGTexture *m_texture = nullptr;
    QUrl m_url;
};

}

std::vector<Uniform> Uniform::parse(const QString &vertexShader, const QString &fragmentShader)
{
    std::vector<Uniform> uniforms;
    parse(&uniforms, vertexShader);
    parse(&uniforms, fragmentShader);
    return uniforms;
}

void Uniform::parse(std::vector<Uniform> *uniforms, const QString &shader)
{
    static const QRegularExpression expression(QStringLiteral(
                "uniform\\s+(?:(?:lowp|mediump|highp)\\s+)?(float|vec2|vec3|vec4|mat4|sampler2D)\\s+(\\w+)\\s*;"));
    static const char * const typeNames[] = { "float", "vec2", "vec3", "vec4", "mat4", "sampler2D" };

    QRegularExpressionMatchIterator it = expression.globalMatch(shader);
    while (it.hasNext()) {
        const QRegularExpressionMatch match = it.next();

        Uniform uniform;
        uniform.name = match.captured(2).toUtf8();
        for (int i = 0; i <= Sampler2D; ++i) {
            if (match.captured(1) == QLatin1String(typeNames[i])) {
                uniform.type = Type(i);
            }
        }
        if (uniform.type == Sampler2D) {
            uniform.texture = { nullptr, false };
        }

        const auto hasName = [&](const Uniform &other) { return other.name == uniform.name; };
        const auto isName = [&](const char *name) { return uniform.name == name; };
        if (std::none_of(std::begin(reservedNames), std::end(reservedNames), isName)
                && std::none_of(uniforms->begin(), uniforms->end(), hasName)) {
            uniforms->push_back(uniform);
        }
    }
}

int Uniform::compare(const Uniform &other, Aspect aspect) const
{
    int comparison = compareAttributes(int(type), int(other.type));
    if (comparison != 0) {
        return comparison;
    }

    // Jolla's library compares the addresses here, so resolved uniforms of two nodes always
    // differ. Samplers depend on it: each must be set again to keep its texture unit.
    if (location[aspect] != -1 && other.location[aspect] != -1) {
        comparison = compareAttributes(&location[0], &other.location[0]);
    } else {
        comparison = qstrcmp(name.constData(), other.name.constData());
    }

    if (type == Sampler2D) {
        return comparison != 0 ? comparison : compareAttributes(texture.provider, other.texture.provider);
    }
    for (int i = 0; comparison == 0 && i < valueCounts[type]; ++i) {
        comparison = compareAttributes(values[i], other.values[i]);
    }
    return comparison;
}

void Uniform::set(QOpenGLShaderProgram *program, QOpenGLFunctions *functions,
                  GLuint &activeTexture, Aspect aspect) const
{
    const int id = location[aspect];

    switch (type) {
    case Float:
        program->setUniformValue(id, values[0]);
        break;
    case Vec2:
        program->setUniformValue(id, values[0], values[1]);
        break;
    case Vec3:
        program->setUniformValue(id, values[0], values[1], values[2]);
        break;
    case Vec4:
        program->setUniformValue(id, values[0], values[1], values[2], values[3]);
        break;
    case Mat4:
        program->setUniformValue(id, reinterpret_cast<const GLfloat (*)[4]>(values));
        break;
    case Sampler2D: {
        functions->glActiveTexture(GL_TEXTURE0 + activeTexture);
        program->setUniformValue(id, activeTexture);
        ++activeTexture;

        QSGTexture *source = texture.provider ? texture.provider->texture() : nullptr;
        if (source) {
            if (source->isAtlasTexture()) {
                source = source->removedFromAtlas();
            }
            source->setHorizontalWrapMode(QSGTexture::Repeat);
            source->setVerticalWrapMode(QSGTexture::Repeat);
            source->setFiltering(QSGTexture::Linear);
            source->bind();
        } else {
            functions->glBindTexture(GL_TEXTURE_2D, 0);
        }
        break;
    }
    }
}

bool Uniform::read(const QObject *object, const QMetaObject *metaObject, QQmlEngine *engine, QQuickWindow *window)
{
    return setValue(metaObject->property(propertyIndex).read(object), engine, window);
}

bool Uniform::setValues(std::initializer_list<float> newValues)
{
    if (std::equal(newValues.begin(), newValues.end(), values)) {
        return false;
    }
    std::copy(newValues.begin(), newValues.end(), values);
    return true;
}

bool Uniform::setValue(const QVariant &value, QQmlEngine *engine, QQuickWindow *window)
{
    switch (type) {
    case Float:
        return setValues({ value.toFloat() });
    case Vec2:
        switch (value.userType()) {
        case QMetaType::QSize:
        case QMetaType::QSizeF: {
            const QSizeF size = value.toSizeF();
            return setValues({ float(size.width()), float(size.height()) });
        }
        case QMetaType::QPoint:
        case QMetaType::QPointF: {
            const QPointF point = value.toPointF();
            return setValues({ float(point.x()), float(point.y()) });
        }
        default: {
            const QVector2D vector = value.userType() == QMetaType::QVector2D
                    ? value.value<QVector2D>() : QVector2D();
            return setValues({ vector.x(), vector.y() });
        }
        }
    case Vec3: {
        const QVector3D vector = value.userType() == QMetaType::QVector3D
                ? value.value<QVector3D>() : QVector3D();
        return setValues({ vector.x(), vector.y(), vector.z() });
    }
    case Vec4: {
        QVector4D vector;
        if (value.userType() == QMetaType::QColor) {
            const QColor color = value.value<QColor>();
            const float alpha = color.alphaF();
            vector = QVector4D(alpha * color.redF(), alpha * color.greenF(), alpha * color.blueF(), alpha);
        } else if (value.userType() == QMetaType::QVector4D) {
            vector = value.value<QVector4D>();
        }
        return setValues({ vector.x(), vector.y(), vector.z(), vector.w() });
    }
    case Mat4: {
        if (value.userType() != QMetaType::QMatrix4x4) {
            return false;
        }
        // Row by row, as in Jolla's library, although GL reads it column by column.
        float matrix[16];
        value.value<QMatrix4x4>().copyDataTo(matrix);
        if (std::equal(std::begin(matrix), std::end(matrix), values)) {
            return false;
        }
        std::copy(std::begin(matrix), std::end(matrix), values);
        return true;
    }
    case Sampler2D: {
        QSGTextureProvider * const oldProvider = texture.provider;

        if (value.userType() == QMetaType::QUrl) {
            if (!texture.ownsProvider || !texture.provider) {
                texture = { new PixmapTextureProvider(window), true };
            }
            return static_cast<PixmapTextureProvider *>(texture.provider)->load(engine, value.toUrl())
                    || texture.provider != oldProvider;
        }

        releaseTexture();
        for (const QMetaObject *type = QMetaType::metaObjectForType(value.userType());
                    type; type = type->superClass()) {
            if (type == &QQuickItem::staticMetaObject) {
                QQuickItem *item = value.value<QQuickItem *>();
                texture.provider = item && item->isTextureProvider() ? item->textureProvider() : nullptr;
                break;
            }
        }
        return texture.provider != oldProvider;
    }
    }
    return false;
}

void Uniform::releaseTexture()
{
    if (type == Sampler2D && texture.ownsProvider) {
        delete texture.provider;
        texture = { nullptr, false };
    }
}

}}}
