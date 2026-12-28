// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativecoveractionarea.h"
#include "silicatheme.h"

DeclarativeCoverActionArea::DeclarativeCoverActionArea(QQuickItem *parent)
    : QQuickItem(parent)
{
    if (parent) {
        connect(parent, &QQuickItem::widthChanged, this, &DeclarativeCoverActionArea::updateGeometry);
        connect(parent, &QQuickItem::heightChanged, this, &DeclarativeCoverActionArea::updateGeometry);
        updateGeometry();
    }
}

void DeclarativeCoverActionArea::updateGeometry()
{
    QQuickItem *cover = parentItem();
    if (!cover)
        return;

    Silica::Theme *theme = Silica::Theme::instance();
    const qreal scale = cover->width() / int(theme->coverSizeLarge().width());
    setWidth(cover->width());
    setHeight(qMin(int(scale * theme->itemSizeSmall()), qRound(width() * 0.5)));
    setY(cover->height() - height());
}
