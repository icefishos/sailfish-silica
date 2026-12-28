#include "mousearea.h"
#include "mousearea_p.h"

namespace Silica {

MouseArea::MouseArea(QQuickItem *parent)
    : QQuickMouseArea(parent)
    , d_ptr(new MouseAreaPrivate(this))
{
    if (parent)
        d_ptr->updateControl(this);
}

MouseArea::~MouseArea() = default;

bool MouseArea::isHighlighted() const
{
    Q_D(const MouseArea);
    return d->m_highlighted;
}

void MouseArea::setHighlighted(bool highlighted)
{
    Q_D(MouseArea);
    d->setHighlighted(highlighted, true);
}

void MouseArea::resetHighlighted()
{
    d_ptr->resetHighlighted();
}

Silica::Palette *MouseArea::palette() const
{
    Q_D(const MouseArea);
    return const_cast<Palette*>(&d->m_palette);
}

void MouseArea::itemChange(ItemChange change, const ItemChangeData &value)
{
    QQuickMouseArea::itemChange(change, value);

    if ((change == ItemSceneChange && value.window) || (change == ItemParentHasChanged && value.item))
        d_ptr->updateControl(this);
}

MouseAreaPrivate::MouseAreaPrivate(MouseArea *q)
    : ControlPrivate(nullptr)
{
    q_ptr = q;
}

MouseAreaPrivate::~MouseAreaPrivate() = default;

void MouseAreaPrivate::highlightedChanged()
{
    Q_Q(MouseArea);
    emit q->highlightedChanged();
    propagateHighlight();
}

} // namespace Silica
