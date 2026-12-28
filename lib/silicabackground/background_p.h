// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_BACKGROUND_BACKGROUND_P_H
#define SAILFISH_SILICA_BACKGROUND_BACKGROUND_P_H

#include <silicaitem.h>

#include "material_p.h"

namespace Sailfish { namespace Silica { namespace Background {

class Corners
{
    Q_GADGET
public:
    enum Corner {
        None        = 0x00,
        TopLeft     = 0x01,
        TopRight    = 0x02,
        BottomRight = 0x04,
        BottomLeft  = 0x08,
        All         = 0x0F
    };
    Q_DECLARE_FLAGS(Flags, Corner)
    Q_FLAG(Flags)
};

class SAILFISH_SILICA_EXPORT Background : public ::Silica::Item
{
    Q_OBJECT
    Q_PROPERTY(Sailfish::Silica::Background::Material *material READ material WRITE setMaterial NOTIFY materialChanged)
    Q_PROPERTY(QQuickItem *patternItem READ patternItem WRITE setPatternItem NOTIFY patternItemChanged)
    Q_PROPERTY(QQuickItem *sourceItem READ sourceItem WRITE setSourceItem NOTIFY sourceItemChanged)
    Q_PROPERTY(QQuickItem *transformItem READ transformItem WRITE setTransformItem NOTIFY transformItemChanged)
    Q_PROPERTY(qreal radius READ radius WRITE setRadius NOTIFY radiusChanged)
    Q_PROPERTY(Sailfish::Silica::Background::Corners::Flags roundedCorners READ roundedCorners WRITE setRoundedCorners NOTIFY roundedCornersChanged)
    Q_PROPERTY(FillMode fillMode READ fillMode WRITE setFillMode NOTIFY fillModeChanged)
public:
    enum FillMode {
        Stretch,
        PreserveAspectWidth,
        PreserveAspectSquare
    };
    Q_ENUM(FillMode)

    explicit Background(QQuickItem *parent = nullptr);
    ~Background() override;

    Material *material() const { return m_material; }
    void setMaterial(Material *material);

    QQuickItem *patternItem() const { return m_patternItem; }
    void setPatternItem(QQuickItem *item);

    QQuickItem *sourceItem() const { return m_sourceItem; }
    void setSourceItem(QQuickItem *item);

    QQuickItem *transformItem() const { return m_transformItem; }
    void setTransformItem(QQuickItem *item);

    qreal radius() const { return m_radius; }
    void setRadius(qreal radius);

    Corners::Flags roundedCorners() const { return m_roundedCorners; }
    void setRoundedCorners(Corners::Flags corners);

    FillMode fillMode() const { return m_fillMode; }
    void setFillMode(FillMode mode);

Q_SIGNALS:
    void materialChanged();
    void patternItemChanged();
    void sourceItemChanged();
    void transformItemChanged();
    void radiusChanged();
    void roundedCornersChanged();
    void fillModeChanged();

protected:
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    QSGNode *updatePaintNode(QSGNode *oldNode, UpdatePaintNodeData *) override;

private:
    void materialDestroyed();
    void patternItemDestroyed();
    void sourceItemDestroyed();
    void transformItemDestroyed();

    Material *m_material = nullptr;
    QQuickItem *m_patternItem = nullptr;
    QQuickItem *m_sourceItem = nullptr;
    QQuickItem *m_transformItem = nullptr;
    qreal m_radius = 0;
    Corners::Flags m_roundedCorners = Corners::All;
    FillMode m_fillMode = PreserveAspectWidth;
    bool m_materialChanged = true;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(Corners::Flags)

}}}

#endif
