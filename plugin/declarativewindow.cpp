// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativewindow.h"
#include "declarativecoverwindow.h"
#include "silicapalette.h"
#include "silicapalette_p.h"
#include "silicascreen.h"
#include "waylandblurmanager.h"

#include <MDConfItem>

#include <QCoreApplication>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QKeyEvent>
#include <QOpenGLContext>
#include <QPlatformSurfaceEvent>
#include <QScreen>
#include <QtMath>
#include <qpa/qplatformnativeinterface.h>
#include <qpa/qplatformwindow.h>

#include <wayland-client.h>

#include <cstdint>

namespace {

bool isWayland()
{
    static const bool wayland = QGuiApplication::platformName() == QLatin1String("wayland");
    return wayland;
}

void setWindowProperty(QWindow *window, const char *name, const QVariant &value)
{
    QGuiApplication::platformNativeInterface()->setWindowProperty(
                window->handle(), QString::fromLatin1(name), value);
}

// Whether the compositor keeps showing the cover after the application is gone.
void setRetainCover(QWindow *window, bool retain)
{
    if (window && window->handle())
        setWindowProperty(window, "SAILFISH_RETAIN_COVER", retain);
}

int configuredRotation()
{
    static const int rotation = [] {
        const int defaultAngle = 90;
        const QVariant value = MDConfItem(QStringLiteral("/desktop/jolla/components/screen_rotation_angle")).value();
        if (!value.isValid() || value.toInt() % 90 == 0)
            return value.isValid() ? value.toInt() : defaultAngle;
        qWarning("Invalid screen rotation angle configured: %d", value.toInt());
        return defaultAngle;
    }();
    return rotation;
}

DeclarativeOrientation::Orientations configuredOrientations()
{
    // Phones do not turn upside down by default.
    int orientations = Silica::Screen::instance()->sizeCategory() > Silica::Screen::Medium
            ? DeclarativeOrientation::All
            : DeclarativeOrientation::Portrait | DeclarativeOrientation::LandscapeMask;

    const QVariant value = MDConfItem(QStringLiteral("/desktop/sailfish/silica/default_allowed_orientations")).value();
    if (value.isValid()) {
        const int configured = value.toInt();
        if (configured > 0 && configured <= DeclarativeOrientation::All)
            orientations = configured;
        else
            qWarning("Invalid default allowed orientations configured, using %d", orientations);
    }
    return DeclarativeOrientation::Orientations(orientations);
}

int firstOrientation(int allowed)
{
    for (int orientation : { DeclarativeOrientation::Portrait, DeclarativeOrientation::Landscape,
                             DeclarativeOrientation::LandscapeInverted, DeclarativeOrientation::PortraitInverted }) {
        if (allowed & orientation)
            return orientation;
    }
    return DeclarativeOrientation::None;
}

}

DeclarativeWindow::DeclarativeWindow(QQuickItem *parent)
    : Silica::Control(parent)
    , m_background(new ApplicationBackground(this))
    , m_blurManager(new WaylandBlurManager(this))
    , m_defaultAllowedOrientations(configuredOrientations())
{
    if (QScreen *screen = QGuiApplication::primaryScreen()) {
        screen->setOrientationUpdateMask(Qt::PortraitOrientation | Qt::LandscapeOrientation
                | Qt::InvertedPortraitOrientation | Qt::InvertedLandscapeOrientation);
        m_deviceOrientation = DeclarativeOrientation::Orientation(screen->orientation());
        setSize(screen->size());
        connect(screen, &QScreen::geometryChanged, this, &DeclarativeWindow::screenGeometryChanged);
    }
    selectOrientation();

    setFlag(ItemIsFocusScope);
    setAcceptedMouseButtons(Qt::LeftButton);
    setFiltersChildMouseEvents(true);

    connect(qApp, &QCoreApplication::aboutToQuit, this, &DeclarativeWindow::aboutToQuit);

    connect(palette(), &Silica::Palette::colorSchemeChanged, this, [this] {
        const bool isExplicit = Silica::PalettePrivate::get(palette())->hasExplicitColorScheme();
        if (isExplicit || m_explicitColorScheme) {
            m_explicitColorScheme = isExplicit;
            scheduleBackgroundUpdate();
        }
    });
}

DeclarativeWindow::~DeclarativeWindow()
{
    // Items update their mouse filters when they lose the scene. Do that while the list still exists.
    setParentItem(nullptr);
}

void DeclarativeWindow::setExplicitOrientation(DeclarativeOrientation::Orientation orientation)
{
    m_explicitOrientation = true;
    setOrientation(orientation);
}

void DeclarativeWindow::resetOrientation()
{
    if (m_explicitOrientation) {
        m_explicitOrientation = false;
        selectOrientation();
    }
}

void DeclarativeWindow::setPageOrientation(DeclarativeOrientation::Orientation orientation)
{
    if (orientation != DeclarativeOrientation::None)
        setOrientation(orientation);
}

void DeclarativeWindow::setOrientation(DeclarativeOrientation::Orientation orientation)
{
    if (m_orientation == orientation)
        return;

    m_orientation = orientation;
    reportOrientation();
    emit orientationChanged();
}

void DeclarativeWindow::setDeviceOrientation(DeclarativeOrientation::Orientation orientation)
{
    if (m_deviceOrientation == orientation)
        return;

    m_deviceOrientation = orientation;
    emit deviceOrientationChanged();
    if (!m_explicitOrientation)
        selectOrientation();
}

void DeclarativeWindow::setScreenOrientation(Qt::ScreenOrientation orientation)
{
    setDeviceOrientation(DeclarativeOrientation::Orientation(orientation));
}

void DeclarativeWindow::setAllowedOrientations(DeclarativeOrientation::Orientations orientations)
{
    if (!orientations) {
        qWarning("Invalid allowedOrientations value: %x", uint(orientations));
        return;
    }
    if (m_allowedOrientations == orientations)
        return;

    m_allowedOrientations = orientations;
    emit _allowedOrientationsChanged();
    if (!m_explicitOrientation)
        selectOrientation();
}

int DeclarativeWindow::_selectOrientation(int allowed, int suggested) const
{
    if (suggested == -1)
        suggested = m_deviceOrientation;
    if (allowed & suggested)
        return suggested;
    if (allowed & m_orientation)
        return m_orientation;
    return firstOrientation(allowed);
}

void DeclarativeWindow::selectOrientation()
{
    const int orientation = _selectOrientation(m_allowedOrientations);
    if (orientation != DeclarativeOrientation::None)
        setOrientation(DeclarativeOrientation::Orientation(orientation));
}

void DeclarativeWindow::reportOrientation()
{
    if (!window())
        return;

    switch (m_orientation) {
    case DeclarativeOrientation::Portrait:
    case DeclarativeOrientation::Landscape:
    case DeclarativeOrientation::PortraitInverted:
    case DeclarativeOrientation::LandscapeInverted:
        window()->reportContentOrientationChange(Qt::ScreenOrientation(m_orientation));
        break;
    default:
        break;
    }
}

int DeclarativeWindow::screenRotation() const
{
    return configuredRotation();
}

void DeclarativeWindow::screenGeometryChanged(const QRect &geometry)
{
    setSize(geometry.size());
}

void DeclarativeWindow::scheduleBackgroundUpdate()
{
    m_backgroundChanged = true;
    polish();
}

void DeclarativeWindow::updatePolish()
{
    updateWindowProperties();
}

void DeclarativeWindow::setBackgroundVisible(bool visible)
{
    if (m_backgroundVisible == visible)
        return;

    m_backgroundVisible = visible;
    emit backgroundVisibleChanged();
    if (!m_explicitOpaque && m_opaque == visible) {
        m_opaque = !visible;
        emit opaqueChanged();
    }
    updateWindowProperties();
}

void DeclarativeWindow::setOpaque(bool opaque, bool isExplicit)
{
    m_explicitOpaque = isExplicit;
    if (m_opaque == opaque)
        return;

    m_opaque = opaque;
    emit opaqueChanged();
    updateWindowProperties();
}

void DeclarativeWindow::setPersistentOpenGLContext(bool persistent)
{
    if (m_persistentOpenGLContext == persistent)
        return;

    m_persistentOpenGLContext = persistent;
    if (window())
        window()->setPersistentOpenGLContext(persistent);
}

void DeclarativeWindow::setPersistentSceneGraph(bool persistent)
{
    if (m_persistentSceneGraph == persistent)
        return;

    m_persistentSceneGraph = persistent;
    if (window())
        window()->setPersistentSceneGraph(persistent);
}

void DeclarativeWindow::setHaveCoverHint(bool haveCover)
{
    if (m_haveCoverHint == haveCover)
        return;

    m_haveCoverHint = haveCover;
    emit haveCoverChanged();
    updateWindowProperties();
}

void DeclarativeWindow::setBackgroundColor(const QColor &color)
{
    if (m_backgroundColor == color)
        return;

    m_backgroundColor = color;
    emit backgroundColorChanged();
    if (isWayland() && m_window) {
        applyBackgroundColor();
        m_window->update();
    }
}

void DeclarativeWindow::applyBackgroundColor()
{
    const int alpha = m_backgroundColor.alpha();
    if (alpha != 255) {
        m_window->setColor(QColor(m_backgroundColor.red() * alpha / 255, m_backgroundColor.green() * alpha / 255,
                                  m_backgroundColor.blue() * alpha / 255, alpha));
    } else {
        // An opaque colour makes Qt drop the alpha channel, which other parts still need.
        m_window->setColor(m_backgroundColor);
        QSurfaceFormat format = m_window->requestedFormat();
        format.setAlphaBufferSize(8);
        m_window->setFormat(format);
    }
}

void DeclarativeWindow::setWindowOpacity(qreal opacity)
{
    if (m_windowOpacity == opacity)
        return;

    m_windowOpacity = opacity;
    emit windowOpacityChanged();
    updateWindowProperties();
}

void DeclarativeWindow::setBackgroundRect(const QRectF &rect)
{
    if (m_backgroundRect == rect)
        return;

    m_backgroundRect = rect;
    emit backgroundRectChanged();
    updateWindowProperties();
}

void DeclarativeWindow::setCoverIsPrimaryWindow(bool primary)
{
    if (m_coverIsPrimaryWindow == primary)
        return;

    m_coverIsPrimaryWindow = primary;
    emit coverIsPrimaryWindowChanged();
    updateWindowProperties();
}

QQuickWindow *DeclarativeWindow::proxyWindow() const
{
    return m_proxyWindow ? m_proxyWindow : m_window.data();
}

void DeclarativeWindow::setProxyWindow(QQuickWindow *window)
{
    if (m_proxyWindow == window)
        return;

    if (m_proxyWindow) {
        m_proxyWindow->removeEventFilter(this);
        disconnect(m_proxyWindow, &QObject::destroyed, this, &DeclarativeWindow::proxyWindowDestroyed);
    }
    m_proxyWindow = window;
    if (m_proxyWindow) {
        m_proxyWindow->installEventFilter(this);
        connect(m_proxyWindow, &QObject::destroyed, this, &DeclarativeWindow::proxyWindowDestroyed);
    }
    emit proxyWindowChanged();
    _updateCoverVisibility();
}

void DeclarativeWindow::proxyWindowDestroyed()
{
    m_proxyWindow = nullptr;
    emit proxyWindowChanged();
    updateWindowProperties();
    _updateCoverVisibility();
}

QWindow *DeclarativeWindow::switcherWindow() const
{
    return m_coverIsPrimaryWindow ? m_coverWindow : targetWindow();
}

void DeclarativeWindow::setMainWindow(QWindow *window)
{
    if (m_mainWindow == window)
        return;

    if (m_mainWindow) {
        m_mainWindow->removeEventFilter(this);
        disconnect(m_mainWindow, &QObject::destroyed, this, &DeclarativeWindow::mainWindowDestroyed);
    } else if (m_window) {
        m_window->removeEventFilter(this);
    }

    m_mainWindow = window;
    if (m_mainWindow) {
        m_mainWindow->installEventFilter(this);
        connect(m_mainWindow, &QObject::destroyed, this, &DeclarativeWindow::mainWindowDestroyed);
    } else if (m_window) {
        m_window->installEventFilter(this);
    }

    setCoverParent(targetWindow());
    updateWindowProperties();
    emit mainWindowChanged();
}

void DeclarativeWindow::mainWindowDestroyed()
{
    m_mainWindow = nullptr;
    if (m_window)
        m_window->installEventFilter(this);
    setCoverParent(m_window);
    emit mainWindowChanged();
}

void DeclarativeWindow::_setCover(QObject *cover)
{
    if (m_coverWindow) {
        m_coverWindow->removeEventFilter(this);
        disconnect(m_coverWindow, &QObject::destroyed, this, &DeclarativeWindow::coverWindowDestroyed);
    }

    m_coverWindow = qobject_cast<QQuickWindow *>(cover);
    if (m_coverWindow) {
        m_coverWindow->installEventFilter(this);
        connect(m_coverWindow, &QObject::destroyed, this, &DeclarativeWindow::coverWindowDestroyed);
        if (QWindow *window = targetWindow())
            setCoverParent(window);
    }

    updateWindowProperties();
    _updateCoverVisibility();
    if (m_coverIsPrimaryWindow)
        emit switcherWindowChanged(m_coverWindow);
}

void DeclarativeWindow::coverWindowDestroyed()
{
    m_coverWindow = nullptr;
    updateWindowProperties();
}

void DeclarativeWindow::setCoverParent(QWindow *window)
{
    if (m_coverWindow) {
        m_coverWindow->setTransientParent(window);
        m_targetVisible = window && window->handle();
    }
    if (!m_explicitCoverVisible)
        setCoverVisible(m_targetVisible);
}

void DeclarativeWindow::setExplicitCoverVisible(bool visible)
{
    m_explicitCoverVisible = true;
    setCoverVisible(visible);
}

void DeclarativeWindow::resetCoverVisible()
{
    m_explicitCoverVisible = false;
    setCoverVisible(m_targetVisible);
}

void DeclarativeWindow::setTargetVisible(bool visible)
{
    m_targetVisible = visible;
    if (!m_explicitCoverVisible)
        setCoverVisible(visible);
}

void DeclarativeWindow::setCoverVisible(bool visible)
{
    if (m_coverVisible == visible)
        return;

    m_coverVisible = visible;
    emit coverVisibleChanged();
    _updateCoverVisibility();
}

void DeclarativeWindow::_updateCoverVisibility()
{
    if (!m_coverWindow)
        return;

    if (m_coverVisible) {
        // show() would make it fullscreen on platforms where that is the default.
        m_coverWindow->showNormal();
    } else if (m_coverWindow->handle()) {
        // Let the compositor know before the surface goes away.
        setRetainCover(m_coverWindow, false);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
        if (m_coverWindow)
            m_coverWindow->close();
    }
}

void DeclarativeWindow::updateVisibility(bool visible)
{
    setVisible(visible);
}

void DeclarativeWindow::aboutToQuit()
{
    m_quitting = true;
    if (m_window) {
        setRetainCover(m_window, false);
        setRetainCover(m_coverWindow, false);
        QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    }
}

void DeclarativeWindow::activate()
{
    if (m_window) {
        m_window->showFullScreen();
        m_window->requestActivate();
        m_window->raise();
    }
}

void DeclarativeWindow::deactivate()
{
    if (QWindow *window = targetWindow())
        window->lower();
}

void DeclarativeWindow::_processPendingDeletions()
{
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
}

void DeclarativeWindow::updateWindowProperties()
{
    if (!isWayland())
        return;

    QWindow *window = targetWindow();
    if (window && window->handle())
        updateMainWindowProperties(window);

    // The cover can be on screen without the main window.
    if (auto *cover = qobject_cast<DeclarativeCoverWindow *>(m_coverWindow))
        cover->updateWindowProperties();
}

void DeclarativeWindow::updateMainWindowProperties(QWindow *window)
{
    // The compositor ties an application's windows together by their ids.
    setWindowProperty(window, "BACKGROUND_VISIBLE", m_backgroundVisible);
    setWindowProperty(window, "WINID", uint(window->winId()));
    setWindowProperty(window, "SAILFISH_COVER_WINDOW",
                m_coverWindow ? DeclarativeCoverWindow::windowReference(m_coverWindow) : QVariant());
    setWindowProperty(window, "SAILFISH_HAVE_COVER", m_haveCoverHint);
    if (m_coverIsPrimaryWindow)
        setWindowProperty(window, "CATEGORY", QStringLiteral("silica"));
    setWindowProperty(window, "WINDOW_OPACITY", float(m_windowOpacity));
    if (m_backgroundRect.width() > 0 && m_backgroundRect.height() > 0)
        setWindowProperty(window, "BACKGROUND_RECT", m_backgroundRect);

    if (m_backgroundChanged) {
        m_backgroundChanged = false;

        QJsonObject attributes;
        if (m_explicitColorScheme)
            attributes.insert(QStringLiteral("colorScheme"), int(palette()->colorScheme()));
        if (m_background->hasColor())
            attributes.insert(QStringLiteral("color"), m_background->color().name(QColor::HexArgb));
        if (m_background->hasMaterial())
            attributes.insert(QStringLiteral("backgroundMaterial"), m_background->material());
        setWindowProperty(window, "BACKGROUND_ATTRIBUTES", attributes.isEmpty()
                    ? QVariant() : QVariant(QString::fromUtf8(QJsonDocument(attributes).toJson())));
    }

    updateOpaqueRegion(window);

    if (m_window)
        m_blurManager->setupBlurBehind(m_window);
}

// Lets the compositor skip drawing what is behind an opaque background.
void DeclarativeWindow::updateOpaqueRegion(QWindow *window)
{
    QPlatformNativeInterface *native = QGuiApplication::platformNativeInterface();
    auto *surface = static_cast<wl_surface *>(native->nativeResourceForWindow("surface", window));
    auto *compositor = static_cast<wl_compositor *>(native->nativeResourceForIntegration("compositor"));
    if (!surface || !compositor)
        return;

    const bool hasRect = m_backgroundRect.width() > 0 && m_backgroundRect.height() > 0;
    if (m_opaque && !hasRect) {
        wl_surface_set_opaque_region(surface, nullptr);
        return;
    }

    wl_region *region = wl_compositor_create_region(compositor);
    if (m_opaque) {
        const int left = qMax(0, qCeil(m_backgroundRect.x()));
        const int top = qMax(0, qCeil(m_backgroundRect.y()));
        const int right = qFloor(m_backgroundRect.x() + m_backgroundRect.width());
        const int bottom = qFloor(m_backgroundRect.y() + m_backgroundRect.height());
        wl_region_add(region, left, top, qMax(0, right - left), qMax(0, bottom - top));
    }
    wl_surface_set_opaque_region(surface, region);
    wl_region_destroy(region);
}

void DeclarativeWindow::componentComplete()
{
    Silica::Control::componentComplete();
    m_background->complete();
}

DeclarativeWindow *DeclarativeWindow::find(const QQuickItem *item)
{
    for (QQuickItem *parent = item ? item->parentItem() : nullptr; parent; parent = parent->parentItem()) {
        if (auto *window = qobject_cast<DeclarativeWindow *>(parent))
            return window;
    }
    return nullptr;
}

int DeclarativeWindow::screenAngle(DeclarativeOrientation::Orientation orientation)
{
    const QScreen *screen = QGuiApplication::primaryScreen();
    return (screen ? screen->angleBetween(Qt::ScreenOrientation(orientation), Qt::PrimaryOrientation) : 0)
            - configuredRotation();
}

bool DeclarativeWindow::childMouseEventFilter(QQuickItem *item, QEvent *event)
{
    switch (event->type()) {
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::MouseMove:
    case QEvent::UngrabMouse: {
        // Filters may remove themselves or others
        const auto filters = m_mouseFilters;
        for (const QPointer<QObject> &filter : filters) {
            if (filter && m_mouseFilters.contains(filter))
                filter->eventFilter(item, event);
        }
        break;
    }
    default:
        break;
    }
    return false;
}

void DeclarativeWindow::keyReleaseEvent(QKeyEvent *event)
{
    // The system's back button puts the application in the background.
    if (!isWayland() || event->key() != Qt::Key_Back)
        return;

    QWindow *window = targetWindow();
    if (window && !(window->flags() & Qt::WindowOverridesSystemGestures))
        window->lower();
}

bool DeclarativeWindow::eventFilter(QObject *object, QEvent *event)
{
    QWindow *target = targetWindow();

    switch (event->type()) {
    case QEvent::Show:
        if (object == target)
            setTargetVisible(true);
        break;
    case QEvent::Hide:
    case QEvent::Close:
        if (object == m_window && !m_persistentSceneGraph && !m_persistentOpenGLContext) {
            if (QOpenGLContext *context = m_window->openglContext()) {
                connect(context, &QOpenGLContext::aboutToBeDestroyed,
                        this, &DeclarativeWindow::glContextDestroyed,
                        Qt::ConnectionType(Qt::DirectConnection | Qt::UniqueConnection));
            }
        }
        if (event->type() == QEvent::Close) {
            if (object == target)
                setTargetVisible(false);
            else if (object == m_coverWindow && target)
                target->close();
        }
        break;
    case QEvent::PlatformSurface:
        if (static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated) {
            if (object == m_window)
                m_backgroundChanged = true;
            updateWindowProperties();
        }
        break;
    default:
        break;
    }
    return false;
}

// Without its context a hidden window cannot free the buffers it still holds.
void DeclarativeWindow::glContextDestroyed()
{
    if (window() && window()->handle())
        window()->handle()->invalidateSurface();
}

void DeclarativeWindow::itemChange(ItemChange change, const ItemChangeData &data)
{
    if (change == ItemSceneChange)
        setWindow(data.window);
    Silica::Control::itemChange(change, data);
}

void DeclarativeWindow::setWindow(QQuickWindow *window)
{
    if (m_window) {
        disconnect(m_window->screen(), &QScreen::orientationChanged, this, &DeclarativeWindow::setScreenOrientation);
        disconnect(m_window, &QWindow::visibleChanged, this, &DeclarativeWindow::updateVisibility);
        if (!m_mainWindow)
            m_window->removeEventFilter(this);
        m_blurManager->reset();
    }

    m_window = window;
    m_background->setApplicationWindow(window);

    if (window) {
        window->setObjectName(QStringLiteral("ApplicationWindow"));
        if (!m_mainWindow) {
            window->installEventFilter(this);
            setCoverParent(window);
        }

        if (isWayland()) {
            applyBackgroundColor();
            window->setPersistentOpenGLContext(m_persistentOpenGLContext);
            window->setPersistentSceneGraph(m_persistentSceneGraph);
            updateWindowProperties();
        }

        connect(window, &QWindow::visibleChanged, this, &DeclarativeWindow::updateVisibility);

        QScreen *screen = window->screen();
        screen->setOrientationUpdateMask(Qt::PortraitOrientation | Qt::LandscapeOrientation
                | Qt::InvertedPortraitOrientation | Qt::InvertedLandscapeOrientation);
        connect(screen, &QScreen::orientationChanged, this, &DeclarativeWindow::setScreenOrientation);
        setScreenOrientation(screen->orientation());
        reportOrientation();
    } else if (!m_quitting) {
        qWarning("DeclarativeWindow: the item does not belong to a window");
    }

    if (!m_coverIsPrimaryWindow)
        emit switcherWindowChanged(window);
    if (!m_proxyWindow)
        emit proxyWindowChanged();
}
