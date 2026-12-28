// SPDX-License-Identifier: LGPL-2.1-only

#include "wallpaperwindow.h"
#include <QCoreApplication>
#include <QGuiApplication>
#include <QPlatformSurfaceEvent>
#include <qpa/qplatformnativeinterface.h>

WallpaperWindow::WallpaperWindow(QWindow *parent)
    : QQuickWindow(parent)
{
}

void WallpaperWindow::setWindowVisible(bool visible)
{
    if (m_windowVisible == visible)
        return;

    m_windowVisible = visible;
    scheduleUpdate();
    emit windowVisibleChanged();
}

void WallpaperWindow::setParentWindow(QQuickWindow *window)
{
    if (m_parentWindow == window)
        return;

    if (m_parentWindow) {
        m_parentWindow->removeEventFilter(this);
        disconnect(m_parentWindow, &QWindow::visibleChanged, this, &WallpaperWindow::updateVisible);
    }

    m_parentWindow = window;
    emit parentWindowChanged();

    setTransientParent(window);
    if (window) {
        window->installEventFilter(this);
        connect(window, &QWindow::visibleChanged, this, &WallpaperWindow::updateVisible);
    }
    updateVisible();
}

void WallpaperWindow::setWindowWidth(qreal width)
{
    if (width <= 0 || this->width() == width)
        return;

    setWidth(int(width));
    scheduleUpdate();
    emit windowWidthChanged();
}

void WallpaperWindow::setWindowHeight(qreal height)
{
    if (height <= 0 || this->height() == height)
        return;

    setHeight(int(height));
    scheduleUpdate();
    emit windowHeightChanged();
}

bool WallpaperWindow::event(QEvent *event)
{
    if (event->type() == QEvent::PolishRequest) {
        m_updateScheduled = false;
        updateVisible();
    } else if (event->type() == QEvent::PlatformSurface && handle()
               && static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated) {
        QGuiApplication::platformNativeInterface()->setWindowProperty(
                    handle(), QStringLiteral("CATEGORY"), QStringLiteral("wallpaper"));
    }
    return QQuickWindow::event(event);
}

bool WallpaperWindow::eventFilter(QObject *watched, QEvent *event)
{
    if (watched == m_parentWindow && event->type() == QEvent::PlatformSurface
            && static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated) {
        updateVisible();
    }
    return QQuickWindow::eventFilter(watched, event);
}

void WallpaperWindow::scheduleUpdate()
{
    if (!m_updateScheduled) {
        m_updateScheduled = true;
        QCoreApplication::postEvent(this, new QEvent(QEvent::PolishRequest));
    }
}

void WallpaperWindow::updateVisible()
{
    setVisible(m_windowVisible && width() > 0 && height() > 0
               && m_parentWindow && m_parentWindow->isVisible() && m_parentWindow->handle());
}
