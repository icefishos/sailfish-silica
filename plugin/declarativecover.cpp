// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativecover.h"
#include "declarativecoveractionarea.h"

#include <QDBusConnection>

DeclarativeCover::DeclarativeCover(QQuickItem *parent)
    : Silica::Control(parent)
    , m_actionArea(new DeclarativeCoverActionArea(this))
{
    // The home screen tells when covers come into view.
    QDBusConnection::sessionBus().connect(
                QStringLiteral("com.jolla.lipstick"), QStringLiteral("/com/jolla/lipstick"),
                QStringLiteral("com.jolla.lipstick"), QStringLiteral("coverstatus"),
                this, SLOT(setStatus(int)));
}

void DeclarativeCover::setStatus(int status)
{
    if (status < Inactive || status > Deactivating) {
        qWarning("Invalid cover status: %d", status);
        return;
    }
    if (m_status != status) {
        m_status = Status(status);
        emit statusChanged();
    }
}

void DeclarativeCover::setAllowResize(bool allow)
{
    if (m_allowResize != allow) {
        m_allowResize = allow;
        emit allowResizeChanged();
    }
}

void DeclarativeCover::setSize(Size size, qreal width, qreal height)
{
    const bool changed = m_size != size;
    m_size = size;
    setWidth(width);
    setHeight(height);
    if (changed)
        emit sizeChanged();
}

void DeclarativeCover::setTransparent(bool transparent)
{
    if (m_transparent != transparent) {
        m_transparent = transparent;
        emit transparentChanged();
    }
}

QQuickItem *DeclarativeCover::coverActionArea() const
{
    return m_actionArea;
}

void DeclarativeCover::tryResize(bool allowResize, qreal w, qreal h)
{
    setAllowResize(allowResize);
    emit requestResize(w, h);
}
