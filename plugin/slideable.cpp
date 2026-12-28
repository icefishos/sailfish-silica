// SPDX-License-Identifier: LGPL-2.1-only

#include "slideable.h"

#include <QQmlEngine>
#include <QTimerEvent>

static Slide *slideOf(QQuickItem *item)
{
    return item ? qobject_cast<Slide *>(qmlAttachedPropertiesObject<Slide>(item, true)) : nullptr;
}

Slide::Slide(QObject *parent)
    : QObject(parent)
    , m_item(qobject_cast<QQuickItem *>(parent))
{
    if (m_item) {
        connect(m_item, &QQuickItem::xChanged, this, &Slide::updateOffset);
        connect(m_item, &QQuickItem::yChanged, this, &Slide::updateOffset);
    }
}

Slide::~Slide()
{
}

Slide *Slide::qmlAttachedProperties(QObject *object)
{
    return new Slide(object);
}

Slideable *Slide::view() const
{
    return static_cast<Slideable *>(m_view.data());
}

void Slide::setView(Slideable *view)
{
    if (m_view != view) {
        m_view = view;
        emit viewChanged();
    }
}

void Slide::setBackward(QQuickItem *backward)
{
    if (m_backward == backward)
        return;
    m_backward = backward;
    if (!m_explicitFirst)
        updateFirst(!backward);
    emit backwardItemChanged();
}

void Slide::setForward(QQuickItem *forward)
{
    if (m_forward == forward)
        return;
    m_forward = forward;
    if (!m_explicitLast)
        updateLast(!forward);
    emit forwardItemChanged();
}

void Slide::setOffset(qreal offset)
{
    if (m_offset != offset) {
        m_offset = offset;
        emit offsetChanged();
    }
}

void Slide::updateOffset()
{
    if (m_view && m_item)
        setOffset(view()->flow() % 180 == 0 ? m_item->x() : m_item->y());
}

void Slide::setRoles(bool current, bool alternate)
{
    const bool wasExposed = isExposed();
    const bool wasCurrent = m_isCurrent;
    m_isCurrent = current;
    m_isAlternate = alternate;
    if (isExposed() != wasExposed)
        emit exposedChanged();
    if (m_isCurrent != wasCurrent)
        emit currentItemChanged();
}

void Slide::updateFirst(bool first)
{
    if (m_isFirst != first) {
        m_isFirst = first;
        emit firstItemChanged();
    }
}

void Slide::setIsFirst(bool first)
{
    m_explicitFirst = true;
    updateFirst(first);
}

void Slide::resetIsFirst()
{
    m_explicitFirst = false;
    updateFirst(!m_backward);
}

void Slide::updateLast(bool last)
{
    if (m_isLast != last) {
        m_isLast = last;
        emit lastItemChanged();
    }
}

void Slide::setIsLast(bool last)
{
    m_explicitLast = true;
    updateLast(last);
}

void Slide::resetIsLast()
{
    m_explicitLast = false;
    updateLast(!m_forward);
}

void Slide::setInCache(bool inCache)
{
    if (m_inCache != inCache) {
        m_inCache = inCache;
        emit inCacheChanged();
    }
}

void Slide::setKeepAlive(bool keepAlive)
{
    if (m_keepAlive != keepAlive) {
        m_keepAlive = keepAlive;
        emit keepAliveChanged();
    }
}

Slideable::Slideable(QQuickItem *parent)
    : Silica::Control(parent)
{
}

Slideable::~Slideable()
{
}

QQuickItem *Slideable::currentItem() const
{
    return m_current ? m_current->item() : nullptr;
}

void Slideable::setCurrentItem(QQuickItem *item)
{
    if (currentItem() == item)
        return;

    if (Slide *previous = m_current)
        previous->setRoles(false, previous->isAlternate());

    m_current = slideOf(item);
    if (m_current) {
        enter(m_current);
        cache(item);
        m_current->setRoles(true, m_current->isAlternate());
    }
    emit currentItemChanged();
}

QQuickItem *Slideable::alternateItem() const
{
    return m_alternate ? m_alternate->item() : nullptr;
}

void Slideable::setAlternateItem(QQuickItem *item)
{
    if (alternateItem() == item)
        return;

    if (Slide *previous = m_alternate)
        previous->setRoles(previous->isCurrent(), false);

    m_alternate = slideOf(item);
    if (m_alternate) {
        m_cacheTimer.stop();
        enter(m_alternate);
        cache(item);
        m_alternate->setRoles(m_alternate->isCurrent(), true);
    } else {
        m_cacheTimer.start(m_cacheExpiry, this);
    }
    emit alternateItemChanged();
}

void Slideable::enter(Slide *slide)
{
    slide->setView(this);
    slide->updateOffset();
}

void Slideable::setFlow(Slide::Flow flow)
{
    if (m_flow == flow)
        return;
    m_flow = flow;
    if (m_alternate)
        m_alternate->updateOffset();
    if (m_current)
        m_current->updateOffset();
    emit flowChanged();
}

void Slideable::setCacheSize(int size)
{
    if (m_cacheSize != size) {
        m_cacheSize = size;
        emit cacheSizeChanged();
    }
}

void Slideable::setCacheExpiry(int expiry)
{
    if (m_cacheExpiry != expiry) {
        m_cacheExpiry = expiry;
        if (m_cacheTimer.isActive())
            m_cacheTimer.start(m_cacheExpiry, this);
        emit cacheExpiryChanged();
    }
}

void Slideable::cache(QQuickItem *item)
{
    Slide *slide = slideOf(item);
    if (!slide)
        return;

    m_cache.removeAll(slide);
    m_cache.prepend(slide);
    slide->setInCache(true);

    // Nothing is dropped while two pages are on the screen.
    if (!m_alternate && !m_cacheTimer.isActive())
        m_cacheTimer.start(m_cacheExpiry, this);
}

void Slideable::timerEvent(QTimerEvent *event)
{
    if (event->timerId() == m_cacheTimer.timerId()) {
        m_cacheTimer.stop();
        trimCache();
    } else {
        Silica::Control::timerEvent(event);
    }
}

void Slideable::trimCache()
{
    m_cache.removeAll(QPointer<Slide>());

    QList<QPointer<Slide>> dropped;
    for (int i = m_cache.count() - 1; i >= qMax(0, m_cacheSize); --i) {
        if (m_cache.at(i) != m_current && m_cache.at(i) != m_alternate)
            dropped.prepend(m_cache.takeAt(i));
    }

    // The handlers may destroy pages.
    for (const QPointer<Slide> &slide : qAsConst(dropped)) {
        if (slide && slide->inCache()) {
            emit slide->remove();
            if (slide)
                slide->setInCache(false);
        }
    }
}
