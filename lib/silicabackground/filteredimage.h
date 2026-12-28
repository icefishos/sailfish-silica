// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_FILTEREDIMAGE_H
#define SAILFISH_SILICA_FILTEREDIMAGE_H

#include <private/qquickimagebase_p.h>
#include <QPointer>
#include <QQmlListProperty>

#include "fill.h"
#include "sequencefilter.h"

namespace Sailfish {
namespace Silica {
namespace Background {
class FilteredTextureProvider;
class PixmapProvider;

class FilteredImage : public QQuickImageBase
{
    Q_OBJECT
    Q_PROPERTY(QQuickItem *sourceItem READ sourceItem WRITE setSourceItem NOTIFY sourceItemChanged)
    Q_PROPERTY(Sailfish::Silica::Background::Fill::Mode fillMode READ fillMode WRITE setFillMode NOTIFY fillModeChanged)
    Q_PROPERTY(HAlignment horizontalAlignment READ horizontalAlignment WRITE setHorizontalAlignment NOTIFY horizontalAlignmentChanged)
    Q_PROPERTY(VAlignment verticalAlignment READ verticalAlignment WRITE setVerticalAlignment NOTIFY verticalAlignmentChanged)
    Q_PROPERTY(bool filtering READ filtering WRITE setFiltering NOTIFY filteringChanged)
    Q_PROPERTY(QQmlListProperty<Sailfish::Silica::Background::AbstractFilter> filters READ filters NOTIFY filtersChanged)

public:
    enum HAlignment { AlignLeft = Qt::AlignLeft, AlignRight = Qt::AlignRight, AlignHCenter = Qt::AlignHCenter };
    Q_ENUM(HAlignment)
    enum VAlignment { AlignTop = Qt::AlignTop, AlignBottom = Qt::AlignBottom, AlignVCenter = Qt::AlignVCenter };
    Q_ENUM(VAlignment)

    explicit FilteredImage(QQuickItem *parent = nullptr);
    ~FilteredImage() override;

    bool filtering() const { return m_filtering; }
    void setFiltering(bool filtering);

    QQmlListProperty<AbstractFilter> filters() { return m_filter.filterList(); }

    QQuickItem *sourceItem() const { return m_sourceItem; }
    void setSourceItem(QQuickItem *item);
    Fill::Mode fillMode() const { return m_fillMode; }
    void setFillMode(Fill::Mode mode);
    HAlignment horizontalAlignment() const { return m_horizontalAlignment; }
    void setHorizontalAlignment(HAlignment alignment);
    VAlignment verticalAlignment() const { return m_verticalAlignment; }
    void setVerticalAlignment(VAlignment alignment);

    bool isTextureProvider() const override { return true; }
    QSGTextureProvider *textureProvider() const override;

Q_SIGNALS:
    void filteringChanged();
    void filtersChanged();
    void sourceItemChanged();
    void fillModeChanged();
    void horizontalAlignmentChanged();
    void verticalAlignmentChanged();

public Q_SLOTS:
    void invalidateSceneGraph();

protected:
    void pixmapChange() override;
    void updatePolish() override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    void releaseResources() override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *data) override;

private:
    void updateImplicitSize();
    QRectF targetRect(const QSizeF &source) const;

    SequenceFilter m_filter;
    QPointer<QQuickItem> m_sourceItem;
    mutable FilteredTextureProvider *m_provider = nullptr;
    PixmapProvider *m_pixmapProvider = nullptr;     // stands in for sourceItem
    Fill::Mode m_fillMode = Fill::Stretch;
    HAlignment m_horizontalAlignment = AlignHCenter;
    VAlignment m_verticalAlignment = AlignVCenter;
    bool m_filtering = true;
    bool m_explicitFiltering = false;   // otherwise it follows the visibility
    bool m_pixmapChanged = true;
};

} // namespace Background
} // namespace Silica
} // namespace Sailfish

#endif // SAILFISH_SILICA_FILTEREDIMAGE_H
