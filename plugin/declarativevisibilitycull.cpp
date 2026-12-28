// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativevisibilitycull.h"

#include <QQuickWindow>
#include <private/qquickitem_p.h>

// Leaves "visible" as it is, only the drawing is switched off.
static void setDrawn(QQuickItem *item, bool drawn)
{
    auto *d = QQuickItemPrivate::get(item);
    d->extra.value().hideRefCount += drawn ? -1 : 1;
    d->dirty(QQuickItemPrivate::HideReference);
}

DeclarativeVisibilityCull::DeclarativeVisibilityCull(QQuickItem *parent)
    : QQuickItem(parent)
{
}

DeclarativeVisibilityCull::~DeclarativeVisibilityCull()
{
    showAll();
}

void DeclarativeVisibilityCull::setTarget(QQuickItem *target)
{
    if (m_target != target) {
        showAll();
        m_target = target;
        emit targetChanged();
    }
}

void DeclarativeVisibilityCull::setEnabled(bool enabled)
{
    if (m_enabled != enabled) {
        m_enabled = enabled;
        if (!m_enabled)
            showAll();
        emit enabledChanged();
    }
}

void DeclarativeVisibilityCull::itemChange(ItemChange change, const ItemChangeData &value)
{
    if (change == ItemSceneChange) {
        if (window())
            disconnect(window(), nullptr, this, nullptr);
        if (value.window) {
            // The GUI thread is waiting then, so its items can be used.
            connect(value.window, &QQuickWindow::beforeSynchronizing,
                    this, &DeclarativeVisibilityCull::sync, Qt::DirectConnection);
        }
    }
    QQuickItem::itemChange(change, value);
}

void DeclarativeVisibilityCull::showAll()
{
    for (const QPointer<QQuickItem> &item : qAsConst(m_hidden)) {
        if (item)
            setDrawn(item, true);
    }
    m_hidden.clear();
}

void DeclarativeVisibilityCull::sync()
{
    if (!m_enabled || !m_target || !window())
        return;

    const QRectF visible = m_target->mapRectFromScene(QRectF(QPointF(), window()->size()));
    const auto children = m_target->childItems();
    for (auto it = m_hidden.begin(); it != m_hidden.end();) {
        if (*it && (*it)->parentItem() == m_target) {
            ++it;
        } else {
            if (*it)
                setDrawn(*it, true);
            it = m_hidden.erase(it);
        }
    }
    for (QQuickItem *child : children) {
        const QRectF area = child->mapRectToItem(m_target, QRectF(0, 0, child->width(), child->height()));
        const bool drawn = visible.intersects(area);
        if (drawn != m_hidden.contains(child))
            continue;
        setDrawn(child, drawn);
        if (drawn)
            m_hidden.remove(child);
        else
            m_hidden.insert(child, child);
    }
}
