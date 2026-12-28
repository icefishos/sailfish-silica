// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_HORIZONTALAUTOSCROLL_H
#define SAILFISH_SILICA_PLUGIN_HORIZONTALAUTOSCROLL_H

#include <qqml.h>

#include "autoscroll.h"

class HorizontalAutoScroll : public AutoScroll
{
    Q_OBJECT
    Q_PROPERTY(qreal leftMargin READ leftMargin WRITE setLeftMargin NOTIFY leftMarginChanged)
    Q_PROPERTY(qreal rightMargin READ rightMargin WRITE setRightMargin NOTIFY rightMarginChanged)

public:
    explicit HorizontalAutoScroll(QQuickItem *item) : AutoScroll(item, Qt::Horizontal) {}

    static HorizontalAutoScroll *qmlAttachedProperties(QObject *object);

    qreal leftMargin() const { return m_marginBefore; }
    void setLeftMargin(qreal margin);
    qreal rightMargin() const { return m_marginAfter; }
    void setRightMargin(qreal margin);

Q_SIGNALS:
    void leftMarginChanged();
    void rightMarginChanged();
};

QML_DECLARE_TYPEINFO(HorizontalAutoScroll, QML_HAS_ATTACHED_PROPERTIES)

#endif // SAILFISH_SILICA_PLUGIN_HORIZONTALAUTOSCROLL_H
