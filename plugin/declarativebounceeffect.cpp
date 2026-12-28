// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativebounceeffect.h"
#include "declarativewindow.h"

#include <QGuiApplication>
#include <QMouseEvent>
#include <QQuickWindow>
#include <QStyleHints>
#include <private/qquickflickable_p.h>

DeclarativeBounceEffect::DeclarativeBounceEffect(QObject *parent)
    : QObject(parent)
{
    if (auto *flickable = qobject_cast<QQuickFlickable *>(parent))
        setFlickable(flickable);
}

DeclarativeBounceEffect::~DeclarativeBounceEffect()
{
    stopFiltering();
}

QQuickFlickable *DeclarativeBounceEffect::flickable() const
{
    return m_flickable;
}

void DeclarativeBounceEffect::setFlickable(QQuickFlickable *flickable)
{
    if (m_flickable == flickable)
        return;

    stopFiltering();
    if (m_flickable)
        disconnect(m_flickable, nullptr, this, nullptr);
    m_flickable = flickable;
    if (m_flickable) {
        connect(m_flickable, &QQuickItem::visibleChanged, this, &DeclarativeBounceEffect::activeFlickableChanged);
        connect(m_flickable, &QQuickItem::enabledChanged, this, &DeclarativeBounceEffect::activeFlickableChanged);
        connect(m_flickable, &QQuickFlickable::interactiveChanged, this, &DeclarativeBounceEffect::activeFlickableChanged);
        // The flickable may not be in its window yet, find that again when it is.
        connect(m_flickable, &QQuickItem::windowChanged, this, [this] {
            stopFiltering();
            activeFlickableChanged();
        });
        activeFlickableChanged();
    }
    emit flickableChanged();
}

QQmlListProperty<QObject> DeclarativeBounceEffect::data()
{
    return QQmlListProperty<QObject>(this, &m_data);
}

void DeclarativeBounceEffect::stopFiltering()
{
    if (m_window)
        m_window->removeMouseFilter(this);
    m_window = nullptr;
    m_filtering = false;
}

void DeclarativeBounceEffect::activeFlickableChanged()
{
    if (!m_flickable)
        return;

    const bool usable = m_flickable->isVisible() && m_flickable->isEnabled() && m_flickable->isInteractive();
    if (!usable) {
        stopFiltering();
        handleRelease();
    } else if (!m_filtering) {
        m_window = DeclarativeWindow::find(m_flickable);
        if (m_window) {
            m_window->addMouseFilter(this);
            m_filtering = true;
        }
    }
}

Qt::Orientations DeclarativeBounceEffect::directions() const
{
    Qt::Orientations directions;
    if (!m_flickable)
        return directions;

    // As in Flickable: automatic directions are those where the content has another size.
    const auto allowed = m_flickable->flickableDirection();
    const auto differs = [](qreal content, qreal size) { return content > 0 && content != size; };
    if ((allowed & QQuickFlickable::HorizontalFlick) || differs(m_flickable->contentWidth(), m_flickable->width()))
        directions |= Qt::Horizontal;
    if ((allowed & QQuickFlickable::VerticalFlick) || differs(m_flickable->contentHeight(), m_flickable->height()))
        directions |= Qt::Vertical;
    return directions;
}

bool DeclarativeBounceEffect::isAtEnd() const
{
    const Qt::Orientations possible = directions();
    return ((possible & Qt::Vertical) && (m_flickable->isAtYBeginning() || m_flickable->isAtYEnd()))
            || ((possible & Qt::Horizontal) && (m_flickable->isAtXBeginning() || m_flickable->isAtXEnd()));
}

void DeclarativeBounceEffect::handlePress(const QPointF &position)
{
    m_pressPosition = position;
    m_origin = position;
    m_pressed = m_flickable && m_flickable->contains(position);
}

void DeclarativeBounceEffect::handleRelease()
{
    if (!m_active)
        return;

    m_origin = m_pressPosition;
    m_active = false;
    emit activeChanged();
    m_difference = 0;
    emit differenceChanged();
}

void DeclarativeBounceEffect::handleMove(const QPointF &position)
{
    if (!m_flickable || !m_filtering)
        return;

    const int distance = QGuiApplication::styleHints()->startDragDistance();
    const Qt::Orientations possible = directions();
    const QPointF moved = position - m_origin;
    QPointF origin = position;
    qreal difference = 0;

    // Short content only moves for the sake of a menu on that side.
    if (possible & Qt::Vertical) {
        const bool scrolls = m_flickable->contentHeight() > m_flickable->height();
        if (moved.y() > 0 && m_flickable->isAtYBeginning()
                && (scrolls || m_flickable->property("pullDownMenu").value<QObject *>())) {
            difference = moved.y();
            origin.ry() += qMax<qreal>(0, difference - distance);
        } else if (moved.y() < 0 && m_flickable->isAtYEnd()
                   && (scrolls || m_flickable->property("pushUpMenu").value<QObject *>())) {
            difference = -moved.y();
            origin.ry() -= qMax<qreal>(0, difference - distance);
        }
    }
    if ((possible & Qt::Horizontal) && m_flickable->contentWidth() > m_flickable->width()) {
        if (moved.x() > difference && m_flickable->isAtXBeginning()) {
            difference = moved.x();
            origin.rx() += qMax<qreal>(0, difference - distance);
        } else if (-moved.x() > difference && m_flickable->isAtXEnd()) {
            difference = -moved.x();
            origin.rx() -= qMax<qreal>(0, difference - distance);
        }
    }

    if (m_active) {
        if (m_difference != difference) {
            m_difference = difference;
            emit differenceChanged();
        }
    } else if (difference >= distance) {
        m_active = true;
        m_origin = origin;
        m_difference = difference - distance;
        emit activeChanged();
    }
}

bool DeclarativeBounceEffect::eventFilter(QObject *, QEvent *event)
{
    if (event->type() != QEvent::MouseButtonPress && !m_pressed)
        return false;

    if (!m_flickable || !m_flickable->window() || !m_window || !isAtEnd()) {
        handleRelease();
        return false;
    }

    QQuickItem *grabber = m_flickable->window()->mouseGrabberItem();
    if (grabber && grabber != m_flickable && grabber->keepMouseGrab()) {
        handleRelease();
        m_pressed = false;
        return false;
    }

    const auto position = [&] {
        return m_flickable->mapFromScene(static_cast<QMouseEvent *>(event)->windowPos());
    };
    switch (event->type()) {
    case QEvent::MouseButtonPress:
        if (!m_pressed)
            handlePress(position());
        break;
    case QEvent::MouseMove:
        handleMove(position());
        break;
    case QEvent::UngrabMouse:
        // The flickable taking over from an item in it is no end of the drag.
        if (!grabber || grabber == m_flickable || m_flickable->isAncestorOf(grabber))
            break;
        Q_FALLTHROUGH();
    case QEvent::MouseButtonRelease:
    case QEvent::TouchEnd:
        m_pressed = false;
        handleRelease();
        break;
    default:
        break;
    }
    return false;
}
