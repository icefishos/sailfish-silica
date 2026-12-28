// SPDX-License-Identifier: LGPL-2.1-only

#include "filteredimage.h"
#include "task.h"

#include <private/qquickimagebase_p_p.h>
#include <private/qquickwindow_p.h>
#include <private/qsgcontext_p.h>

#include <QOpenGLContext>
#include <QOpenGLFunctions>
#include <QQuickWindow>
#include <QSGDynamicTexture>
#include <QSGGeometryNode>
#include <QSGTextureMaterial>
#include <QSGTextureProvider>

namespace Sailfish {
namespace Silica {
namespace Background {

// The result of the filters. It is drawn when someone is about to use it.
class FilteredTexture : public QSGDynamicTexture
{
public:
    FilteredTexture() { setFiltering(Linear); }

    ~FilteredTexture() override
    {
        QOpenGLContext * const context = QOpenGLContext::currentContext();
        if (m_id && context) {
            context->functions()->glDeleteTextures(1, &m_id);
        }
    }

    int textureId() const override
    {
        if (!m_id) {
            QOpenGLContext::currentContext()->functions()->glGenTextures(1, &m_id);
        }
        return m_id;
    }

    QSize textureSize() const override
    {
        return source && task ? task->targetSize(source->textureSize()) : QSize();
    }

    bool hasAlphaChannel() const override { return source && source->hasAlphaChannel(); }
    bool hasMipmaps() const override { return false; }

    void bind() override
    {
        QOpenGLContext::currentContext()->functions()->glBindTexture(GL_TEXTURE_2D, textureId());
        updateBindOptions();
    }

    bool updateTexture() override
    {
        QSGDynamicTexture * const dynamicSource = qobject_cast<QSGDynamicTexture *>(source);
        if (dynamicSource && dynamicSource->updateTexture()) {
            dirty = true;
        }
        const QSize size = textureSize();
        if (!dirty || size.isEmpty()) {
            return false;
        }
        dirty = false;

        const GLenum format = hasAlphaChannel() ? GL_RGBA : GL_RGB;
        if (m_size != size || m_format != format) {
            QOpenGLFunctions * const functions = QOpenGLContext::currentContext()->functions();
            functions->glBindTexture(GL_TEXTURE_2D, textureId());
            functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
            functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
            functions->glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
            functions->glTexImage2D(GL_TEXTURE_2D, 0, format, size.width(), size.height(), 0,
                                    format, GL_UNSIGNED_BYTE, nullptr);
            m_size = size;
            m_format = format;
        }

        // Binding it uploads the texture if that has not happened yet.
        QSGTexture * const whole = source->isAtlasTexture() ? source->removedFromAtlas() : source;
        whole->setFiltering(Linear);
        whole->bind();
        task->execute(TextureInfo(whole->textureId(), format, source->textureSize()),
                      TextureInfo(textureId(), format, size));
        return true;
    }

    QSGTexture *source = nullptr;
    Task *task = nullptr;
    bool dirty = true;

private:
    mutable GLuint m_id = 0;
    QSize m_size;
    GLenum m_format = 0;
};

// Gives the filtered texture, or that of the source if there is no filter.
class FilteredTextureProvider : public QSGTextureProvider
{
public:
    ~FilteredTextureProvider() override { delete m_texture.task; }

    QSGTexture *texture() const override
    {
        return m_texture.task ? const_cast<FilteredTexture *>(&m_texture)
                              : m_source ? m_source->texture() : nullptr;
    }

    Task *task() const { return m_texture.task; }

    // Takes the ownership. The previous task is gone already, or is the same one.
    void setTask(Task *task)
    {
        const bool changed = m_texture.task != task;
        m_texture.task = task;
        if ((task && task->takeDirty()) || changed) {
            m_texture.dirty = true;
            emit textureChanged();
        }
    }

    void setSource(QSGTextureProvider *source)
    {
        if (m_source == source) {
            return;
        }
        if (m_source) {
            disconnect(m_source, nullptr, this, nullptr);
        }
        m_source = source;
        if (source) {
            connect(source, &QSGTextureProvider::textureChanged, this, &FilteredTextureProvider::sourceChanged,
                    Qt::DirectConnection);
            connect(source, &QObject::destroyed, this, [this] {
                m_source = nullptr;
                sourceChanged();
            }, Qt::DirectConnection);
        }
        sourceChanged();
    }

private:
    void sourceChanged()
    {
        m_texture.source = m_source ? m_source->texture() : nullptr;
        m_texture.dirty = true;
        emit textureChanged();
    }

    QSGTextureProvider *m_source = nullptr;
    FilteredTexture m_texture;
};

class PixmapProvider : public QSGTextureProvider
{
public:
    QSGTexture *texture() const override { return m_texture; }

    void setTexture(QSGTexture *texture)
    {
        if (m_texture != texture) {
            m_texture = texture;
            emit textureChanged();
        }
    }

private:
    QSGTexture *m_texture = nullptr;    // belongs to the render context
};

class FilteredImageNode : public QObject, public QSGGeometryNode
{
public:
    explicit FilteredImageNode(FilteredTextureProvider *provider)
        : m_provider(provider)
        , m_geometry(QSGGeometry::defaultAttributes_TexturedPoint2D(), 4)
    {
        setFlag(UsePreprocess);
        setGeometry(&m_geometry);
        setMaterial(&m_material);
        m_material.setFiltering(QSGTexture::Linear);
        connect(provider, &QSGTextureProvider::textureChanged, this, &FilteredImageNode::textureChanged,
                Qt::DirectConnection);
        connect(provider, &QObject::destroyed, this, [this] {
            m_provider = nullptr;
            textureChanged();
        }, Qt::DirectConnection);
        textureChanged();
    }

    bool isSubtreeBlocked() const override { return !m_material.texture(); }

    void preprocess() override
    {
        QSGDynamicTexture * const texture = qobject_cast<QSGDynamicTexture *>(m_provider ? m_provider->texture() : nullptr);
        if (texture && texture->updateTexture()) {
            markDirty(DirtyMaterial);
        }
    }

    FilteredTextureProvider *provider() const { return m_provider; }

    void setRect(const QRectF &rect)
    {
        QSGGeometry::updateTexturedRectGeometry(&m_geometry, rect, QRectF(0, 0, 1, 1));
        markDirty(DirtyGeometry);
    }

private:
    void textureChanged()
    {
        QSGTexture *texture = m_provider ? m_provider->texture() : nullptr;
        if (texture && texture->isAtlasTexture()) {
            texture = texture->removedFromAtlas();
        }
        const bool blocked = isSubtreeBlocked();
        if (texture != m_material.texture()) {
            m_material.setTexture(texture);
        }
        markDirty(DirtyMaterial);
        if (blocked != isSubtreeBlocked()) {
            markDirty(DirtySubtreeBlocked);
        }
    }

    FilteredTextureProvider *m_provider;
    QSGGeometry m_geometry;
    QSGTextureMaterial m_material;
};

FilteredImage::FilteredImage(QQuickItem *parent)
    : QQuickImageBase(parent)
{
    setFlag(ItemHasContents);
    connect(&m_filter, &SequenceFilter::filtersChanged, this, &FilteredImage::filtersChanged);
    connect(&m_filter, &AbstractFilter::filterChanged, this, &QQuickItem::polish);
}

FilteredImage::~FilteredImage()
{
    releaseResources();
}

void FilteredImage::releaseResources()
{
    for (QObject *provider : { static_cast<QObject *>(m_provider), static_cast<QObject *>(m_pixmapProvider) }) {
        if (provider && window()) {
            QQuickWindowQObjectCleanupJob::schedule(window(), provider);
        } else {
            delete provider;
        }
    }
    m_provider = nullptr;
    m_pixmapProvider = nullptr;
}

void FilteredImage::invalidateSceneGraph()
{
    delete m_provider;
    m_provider = nullptr;
    delete m_pixmapProvider;
    m_pixmapProvider = nullptr;
}

void FilteredImage::setFiltering(bool filtering)
{
    m_explicitFiltering = true;
    if (m_filtering == filtering)
        return;
    m_filtering = filtering;
    Q_EMIT filteringChanged();
    update();
}

void FilteredImage::itemChange(ItemChange change, const ItemChangeData &data)
{
    QQuickImageBase::itemChange(change, data);
    if (change == ItemVisibleHasChanged && !m_explicitFiltering && m_filtering != data.boolValue) {
        m_filtering = data.boolValue;
        Q_EMIT filteringChanged();
        update();
    }
}

void FilteredImage::geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry)
{
    QQuickImageBase::geometryChanged(newGeometry, oldGeometry);
    if (newGeometry.size() != oldGeometry.size()) {
        update();
    }
}

void FilteredImage::pixmapChange()
{
    m_pixmapChanged = true;
    updateImplicitSize();
}

void FilteredImage::updatePolish()
{
    QQuickImageBase::updatePolish();
    updateImplicitSize();
}

// The size of the source after the filters.
void FilteredImage::updateImplicitSize()
{
    QSize size;
    if (m_sourceItem) {
        size = QSize(qRound(m_sourceItem->implicitWidth()), qRound(m_sourceItem->implicitHeight()));
    } else {
        const QQuickPixmap &pixmap = static_cast<QQuickImageBasePrivate *>(QQuickItemPrivate::get(this))->pix;
        if (pixmap.isReady()) {
            size = QSize(pixmap.width(), pixmap.height());
        }
    }
    if (!size.isEmpty()) {
        size = m_filter.targetSize(size);
    }
    setImplicitSize(qMax(0, size.width()), qMax(0, size.height()));
    update();
}

void FilteredImage::setSourceItem(QQuickItem *item)
{
    if (m_sourceItem == item)
        return;
    if (m_sourceItem)
        disconnect(m_sourceItem, nullptr, this, nullptr);
    m_sourceItem = item;
    if (item) {
        connect(item, &QQuickItem::implicitWidthChanged, this, &QQuickItem::polish);
        connect(item, &QQuickItem::implicitHeightChanged, this, &QQuickItem::polish);
        connect(item, &QObject::destroyed, this, &QQuickItem::polish);
    }
    Q_EMIT sourceItemChanged();
    polish();
}

void FilteredImage::setFillMode(Fill::Mode mode)
{
    if (m_fillMode == mode)
        return;
    m_fillMode = mode;
    Q_EMIT fillModeChanged();
    update();
}

void FilteredImage::setHorizontalAlignment(HAlignment alignment)
{
    if (m_horizontalAlignment == alignment)
        return;
    m_horizontalAlignment = alignment;
    Q_EMIT horizontalAlignmentChanged();
    update();
}

void FilteredImage::setVerticalAlignment(VAlignment alignment)
{
    if (m_verticalAlignment == alignment)
        return;
    m_verticalAlignment = alignment;
    Q_EMIT verticalAlignmentChanged();
    update();
}

QSGTextureProvider *FilteredImage::textureProvider() const
{
    if (!m_provider) {
        m_provider = new FilteredTextureProvider;
    }
    return m_provider;
}

QRectF FilteredImage::targetRect(const QSizeF &source) const
{
    const Qt::AspectRatioMode modes[] = { Qt::IgnoreAspectRatio, Qt::KeepAspectRatio, Qt::KeepAspectRatioByExpanding };
    const QSizeF size = source.scaled(width(), height(), modes[m_fillMode]);
    const qreal x = m_horizontalAlignment == AlignLeft ? 0 : (width() - size.width()) / (m_horizontalAlignment == AlignRight ? 1 : 2);
    const qreal y = m_verticalAlignment == AlignTop ? 0 : (height() - size.height()) / (m_verticalAlignment == AlignBottom ? 1 : 2);
    return QRectF(QPointF(x, y), size);
}

QSGNode *FilteredImage::updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *)
{
    textureProvider();

    QSGTextureProvider *source = m_sourceItem && m_sourceItem->isTextureProvider() ? m_sourceItem->textureProvider() : nullptr;
    if (!source) {
        if (!m_pixmapProvider) {
            m_pixmapProvider = new PixmapProvider;
            m_pixmapChanged = true;
        }
        if (m_pixmapChanged) {
            m_pixmapChanged = false;
            const QQuickPixmap &pixmap = static_cast<QQuickImageBasePrivate *>(QQuickItemPrivate::get(this))->pix;
            QQuickTextureFactory * const factory = pixmap.isReady() ? pixmap.textureFactory() : nullptr;
            m_pixmapProvider->setTexture(factory
                    ? QQuickItemPrivate::get(this)->sceneGraphRenderContext()->textureForFactory(factory, window())
                    : nullptr);
        }
        source = m_pixmapProvider;
    }
    m_provider->setSource(source);

    if (m_filtering && !m_filter.filters().isEmpty()) {
        static const QMetaMethod update = QQuickItem::staticMetaObject.method(
                    QQuickItem::staticMetaObject.indexOfSlot("update()"));
        m_provider->setTask(m_filter.updateTask(
                    m_provider->task(), this, staticMetaObject.propertyCount(), window(), update));
    } else {
        delete m_provider->task();
        m_provider->setTask(nullptr);
    }

    FilteredImageNode *node = static_cast<FilteredImageNode *>(oldNode);
    if (!node || node->provider() != m_provider) {
        delete node;
        node = new FilteredImageNode(m_provider);
    }

    // Some sources, such as ShaderEffectSource, have no implicit size.
    QSizeF size(implicitWidth(), implicitHeight());
    if (size.isEmpty() && m_provider->texture()) {
        size = m_provider->texture()->textureSize();
    }
    node->setRect(targetRect(size));
    return node;
}

} // namespace Background
} // namespace Silica
} // namespace Sailfish
