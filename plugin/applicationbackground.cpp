// SPDX-License-Identifier: LGPL-2.1-only

#include "applicationbackground.h"
#include "declarativewindow.h"
#include "wallpaperwindow.h"
#include "silicatheme.h"
#include <QQmlContext>
#include <QQmlEngine>

using Silica::Theme;

ApplicationBackground::ApplicationBackground(DeclarativeWindow *window)
    : QObject(window)
    , m_window(window)
{
    resetFilter();
    resetColor();
    resetMaterial();

    Theme *theme = Theme::instance();
    connect(theme, &Theme::wallpaperFilterChanged, this, [this] {
        if (!m_explicitFilter)
            resetFilter();
    });
    connect(theme, &Theme::wallpaperOverlayColorChanged, this, [this] {
        if (!m_explicitColor)
            resetColor();
    });
    connect(theme, &Theme::backgroundMaterialChanged, this, [this] {
        if (!m_explicitMaterial)
            resetMaterial();
    });
}

ApplicationBackground::~ApplicationBackground()
{
}

void ApplicationBackground::setWallpaper(const QJSValue &wallpaper)
{
    if (m_wallpaper.strictlyEquals(wallpaper))
        return;

    m_wallpaper = wallpaper;
    emit wallpaperChanged();
    if (m_completed)
        createWallpaperWindow();
}

void ApplicationBackground::setImage(const QUrl &image)
{
    if (m_image == image)
        return;

    m_image = image;
    emit imageChanged();
}

void ApplicationBackground::setFilter(const QString &filter, bool isExplicit)
{
    const bool changed = m_filter != filter;
    if (m_explicitFilter != isExplicit || (isExplicit && changed))
        updateWindow();
    m_explicitFilter = isExplicit;

    if (changed) {
        m_filter = filter;
        emit filterChanged();
    }
}

void ApplicationBackground::resetFilter()
{
    const QString filter = Theme::instance()->wallpaperFilter();
    setFilter(filter.isEmpty() ? QStringLiteral("glassBlur") : filter, false);
}

void ApplicationBackground::setColor(const QColor &color, bool isExplicit)
{
    const bool changed = m_color != color;
    if (m_explicitColor != isExplicit || (isExplicit && changed))
        updateWindow();
    m_explicitColor = isExplicit;

    if (changed) {
        m_color = color;
        emit colorChanged();
    }
}

void ApplicationBackground::resetColor()
{
    setColor(Theme::instance()->wallpaperOverlayColor(), false);
}

void ApplicationBackground::setMaterial(const QString &material, bool isExplicit)
{
    const bool changed = m_material != material;
    if (m_explicitMaterial != isExplicit || (isExplicit && changed))
        updateWindow();
    m_explicitMaterial = isExplicit;

    if (changed) {
        m_material = material;
        emit materialChanged();
    }
}

void ApplicationBackground::resetMaterial()
{
    const QString material = Theme::instance()->backgroundMaterial();
    setMaterial(material.isEmpty() ? QStringLiteral("glass") : material, false);
}

void ApplicationBackground::setWindowComponent(QQmlComponent *component)
{
    if (m_windowComponent == component)
        return;

    m_windowComponent = component;
    emit windowComponentChanged();
}

void ApplicationBackground::setApplicationWindow(QQuickWindow *window)
{
    m_applicationWindow = window;
    if (m_wallpaperWindow)
        m_wallpaperWindow->setParentWindow(window);
}

void ApplicationBackground::complete()
{
    m_completed = true;
    createWallpaperWindow();
}

void ApplicationBackground::updateWindow()
{
    if (m_window)
        m_window->scheduleBackgroundUpdate();
}

// Only applications with their own wallpaper need a window for it.
void ApplicationBackground::createWallpaperWindow()
{
    if (m_wallpaperWindow || !m_windowComponent || m_wallpaper.isUndefined())
        return;

    QObject *object = m_windowComponent->beginCreate(qmlContext(m_windowComponent));
    m_wallpaperWindow.reset(qobject_cast<WallpaperWindow *>(object));
    if (m_wallpaperWindow)
        m_wallpaperWindow->setParentWindow(m_applicationWindow);
    m_windowComponent->completeCreate();
    if (!m_wallpaperWindow)
        delete object;
}
