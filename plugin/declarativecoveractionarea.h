// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVECOVERACTIONAREA_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVECOVERACTIONAREA_H

#include <QQuickItem>

// The space at the bottom of a cover where the home screen draws the action buttons.
class DeclarativeCoverActionArea : public QQuickItem
{
    Q_OBJECT

public:
    explicit DeclarativeCoverActionArea(QQuickItem *parent = nullptr);

private Q_SLOTS:
    void updateGeometry();
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVECOVERACTIONAREA_H
