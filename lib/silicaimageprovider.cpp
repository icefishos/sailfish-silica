// SPDX-License-Identifier: LGPL-2.1-only

#include "silicaimageprovider.h"
#include "silicaimageprovider_p.h"
#include "logging.h"
#include "silicatheme.h"
#include "silicathemeiconresolver.h"

#include <QAtomicInteger>
#include <QImageReader>
#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQuickTextureFactory>
#include <QQuickWindow>
#include <QSGTexture>

using namespace Silica;

namespace {

// The theme's primary colour, for the render thread
QAtomicInteger<QRgb> themeColor;

// Uses the image as a mask: its alpha, or how bright it is without one.
QImage tinted(const QImage &source, QRgb color)
{
    const bool alpha = source.hasAlphaChannel();
    const QImage image = source.convertToFormat(alpha ? QImage::Format_ARGB32 : QImage::Format_RGB32);
    QImage result(image.size(), QImage::Format_ARGB32_Premultiplied);

    QRgb table[256];
    for (int i = 0; i < 256; ++i)
        table[i] = qRgba(qRed(color) * i / 255, qGreen(color) * i / 255, qBlue(color) * i / 255, i);

    for (int y = 0; y < image.height(); ++y) {
        const auto *from = reinterpret_cast<const QRgb *>(image.constScanLine(y));
        auto *to = reinterpret_cast<QRgb *>(result.scanLine(y));
        for (int x = 0; x < image.width(); ++x)
            to[x] = table[alpha ? qAlpha(from[x]) : qGray(from[x])];
    }
    return result;
}

// Follows the theme's primary colour without loading the image again.
class ThemedTexture : public QSGTexture
{
public:
    explicit ThemedTexture(const QImage &image) : m_image(image) {}
    ~ThemedTexture() override
    {
        if (m_id && QOpenGLContext::currentContext())
            QOpenGLContext::currentContext()->functions()->glDeleteTextures(1, &m_id);
    }

    int textureId() const override
    {
        if (!m_id)
            QOpenGLContext::currentContext()->functions()->glGenTextures(1, &m_id);
        return m_id;
    }
    QSize textureSize() const override { return m_image.size(); }
    bool hasAlphaChannel() const override { return true; }
    bool hasMipmaps() const override { return false; }

    void bind() override
    {
        QOpenGLFunctions *functions = QOpenGLContext::currentContext()->functions();
        functions->glBindTexture(GL_TEXTURE_2D, textureId());
        const QRgb color = themeColor.loadRelaxed();
        const bool first = !m_uploaded;
        if (first || m_color != color) {
            const QImage image = tinted(m_image, color).convertToFormat(QImage::Format_RGBA8888_Premultiplied);
            functions->glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, image.width(), image.height(), 0,
                                    GL_RGBA, GL_UNSIGNED_BYTE, image.constBits());
            m_color = color;
            m_uploaded = true;
        }
        updateBindOptions(first);
    }

private:
    const QImage m_image;
    mutable GLuint m_id = 0;
    QRgb m_color = 0;
    bool m_uploaded = false;
};

class ThemedTextureFactory : public QQuickTextureFactory
{
public:
    explicit ThemedTextureFactory(const QImage &image) : m_image(image) {}

    QSGTexture *createTexture(QQuickWindow *window) const override
    {
        if (!QOpenGLContext::currentContext())
            return window->createTextureFromImage(image());
        QObject::connect(Theme::instance(), &Theme::primaryColorChanged, window, &QQuickWindow::update,
                         Qt::UniqueConnection);
        return new ThemedTexture(m_image);
    }
    QSize textureSize() const override { return m_image.size(); }
    int textureByteCount() const override { return m_image.width() * m_image.height() * 4; }
    QImage image() const override { return tinted(m_image, themeColor.loadRelaxed()); }

private:
    const QImage m_image;
};

}

#ifdef UNIT_TEST
QImage Silica::ImageProvider::colorize(QImage &image, QColor color)
{
    return tinted(image, color.rgb());
}
#endif

ImageProvider::ImageProvider(InitFlags initFlags)
    : QQuickImageProvider(QQuickImageProvider::Texture)
    , d_ptr(new ImageProviderPrivate(initFlags & LoadDefaultTheme
            ? ThemeIconResolver::LoadDefaultTheme : ThemeIconResolver::NoContent))
{
    Theme *theme = Theme::instance();
    themeColor = theme->primaryColor().rgb();
    QObject::connect(theme, &Theme::primaryColorChanged, theme, [theme] {
        themeColor = theme->primaryColor().rgb();
    });
}

ImageProvider::~ImageProvider()
{
    delete d_ptr;
}

void ImageProvider::addIconRoot(const QString &path)
{
    d_ptr->iconResolver.addIconRoot(path);
}

// The id is a name, optionally followed by "?" and a colour, and then by "&grayscale_only"
// if icons that have colours should keep them.
QQuickTextureFactory *ImageProvider::requestTexture(const QString &id, QSize *size, const QSize &requestedSize)
{
    const int query = id.indexOf(QLatin1Char('?'));
    const QColor color = query >= 0 ? QColor(id.mid(query + 1).section(QLatin1Char('&'), 0, 0)) : QColor();
    const bool grayscaleOnly = id.endsWith(QLatin1String("&grayscale_only"));

    const IconInfo icon = d_ptr->iconResolver.resolveIcon(id.left(query));
    const bool monochrome = icon.iconType() == IconInfo::MonochromeIcon;
    if (icon.filePath().isEmpty()) {
        qCWarning(lcSilicaCoreLog) << "Image file path failed to resolve for" << id;
        return nullptr;
    }

    QImageReader reader(icon.filePath());
    if (requestedSize.width() > 0 && requestedSize.height() > 0)
        reader.setScaledSize(requestedSize);
    const QImage image = reader.read();
    if (image.isNull()) {
        qCWarning(lcSilicaCoreLog) << "Failed to load" << reader.fileName() << reader.errorString();
        return nullptr;
    }
    if (size)
        *size = image.size();

    if (color.isValid() && (monochrome || !grayscaleOnly))
        return QQuickTextureFactory::textureFactoryForImage(tinted(image, color.rgb()));
    if (monochrome && !color.isValid())
        return new ThemedTextureFactory(image);
    return QQuickTextureFactory::textureFactoryForImage(image);
}
