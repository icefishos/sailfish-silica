#ifndef HIGHLIGHTIMAGEBASE_H
#define HIGHLIGHTIMAGEBASE_H

#include <QColor>
#include <private/qquickimage_p.h>
#include <silicaitem_p.h>

namespace Silica {

// An image that is drawn in the highlight colour, or in one of its own.
class SAILFISH_SILICA_EXPORT HighlightImageBase : public QQuickImageBase, public AbstractItemPrivate
{
    Q_OBJECT
    Q_PROPERTY(Silica::Palette *palette READ palette CONSTANT)
    Q_PROPERTY(bool highlighted READ isHighlighted WRITE setHighlighted RESET resetHighlighted NOTIFY highlightedChanged)
    Q_PROPERTY(QColor color READ color WRITE setColor RESET resetColor NOTIFY colorChanged)
    Q_PROPERTY(QColor highlightColor READ highlightColor WRITE setHighlightColor NOTIFY highlightColorChanged)
    Q_PROPERTY(qreal colorWeight READ colorWeight WRITE setColorWeight NOTIFY colorWeightChanged)
    Q_PROPERTY(qreal monochromeWeight READ monochromeWeight WRITE setMonochromeWeight NOTIFY monochromeWeightChanged)
    Q_PROPERTY(QQuickImage::FillMode fillMode READ fillMode WRITE setFillMode NOTIFY fillModeChanged)
    Q_PROPERTY(QQuickImage::HAlignment horizontalAlignment READ horizontalAlignment WRITE setHorizontalAlignment NOTIFY horizontalAlignmentChanged)
    Q_PROPERTY(QQuickImage::VAlignment verticalAlignment READ verticalAlignment WRITE setVerticalAlignment NOTIFY verticalAlignmentChanged)

public:
    explicit HighlightImageBase(QQuickItem *parent = nullptr);
    ~HighlightImageBase() override;

    Silica::Palette *palette() { return &m_palette; }
    void setHighlighted(bool highlighted) { AbstractItemPrivate::setHighlighted(highlighted); }
    void resetHighlighted() { AbstractItemPrivate::resetHighlighted(); }

    QColor color() const { return m_color; }
    void setColor(const QColor &color);
    void resetColor();
    QColor highlightColor() const { return m_highlightColor; }
    void setHighlightColor(const QColor &color);
    qreal colorWeight() const { return m_colorWeight; }
    void setColorWeight(qreal weight);
    qreal monochromeWeight() const { return m_monochromeWeight; }
    void setMonochromeWeight(qreal weight);
    QQuickImage::FillMode fillMode() const { return m_fillMode; }
    void setFillMode(QQuickImage::FillMode mode);
    QQuickImage::HAlignment horizontalAlignment() const { return m_horizontalAlignment; }
    void setHorizontalAlignment(QQuickImage::HAlignment alignment);
    QQuickImage::VAlignment verticalAlignment() const { return m_verticalAlignment; }
    void setVerticalAlignment(QQuickImage::VAlignment alignment);

Q_SIGNALS:
    void highlightedChanged() override;
    void colorChanged();
    void highlightColorChanged();
    void colorWeightChanged();
    void monochromeWeightChanged();
    void fillModeChanged();
    void horizontalAlignmentChanged();
    void verticalAlignmentChanged();

protected:
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    void geometryChanged(const QRectF &newGeometry, const QRectF &oldGeometry) override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;
    void pixmapChange() override;

private:
    QSizeF pixmapSize() const;
    void updateImplicitSize();
    QRectF paintedRect() const;

    QColor m_color = Qt::transparent;
    QColor m_highlightColor = Qt::white;
    qreal m_colorWeight = 0.4;
    qreal m_monochromeWeight = 1;
    QQuickImage::FillMode m_fillMode = QQuickImage::Stretch;
    QQuickImage::HAlignment m_horizontalAlignment = QQuickImage::AlignHCenter;
    QQuickImage::VAlignment m_verticalAlignment = QQuickImage::AlignVCenter;
    bool m_explicitColor = false;
};

} // namespace Silica

#endif // HIGHLIGHTIMAGEBASE_H
