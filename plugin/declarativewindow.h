// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVEWINDOW_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVEWINDOW_H

#include <QColor>
#include <QPointer>
#include <QQuickWindow>
#include <QRectF>
#include <silicacontrol.h>

#include "applicationbackground.h"
#include "declarativeorientation.h"

class WaylandBlurManager;

class DeclarativeWindow : public Silica::Control
{
    Q_OBJECT
    Q_PROPERTY(DeclarativeOrientation::Orientation orientation READ orientation WRITE setExplicitOrientation RESET resetOrientation NOTIFY orientationChanged)
    Q_PROPERTY(DeclarativeOrientation::Orientation _pageOrientation READ orientation WRITE setPageOrientation NOTIFY orientationChanged)
    Q_PROPERTY(DeclarativeOrientation::Orientation deviceOrientation READ deviceOrientation WRITE setDeviceOrientation NOTIFY deviceOrientationChanged)
    Q_PROPERTY(DeclarativeOrientation::Orientations defaultAllowedOrientations READ defaultAllowedOrientations CONSTANT)
    Q_PROPERTY(DeclarativeOrientation::Orientations _allowedOrientations READ allowedOrientations WRITE setAllowedOrientations NOTIFY _allowedOrientationsChanged)
    Q_PROPERTY(int screenRotation READ screenRotation NOTIFY screenRotationChanged)
    Q_PROPERTY(ApplicationBackground *background READ background CONSTANT)
    Q_PROPERTY(bool _backgroundVisible READ backgroundVisible WRITE setBackgroundVisible NOTIFY backgroundVisibleChanged)
    Q_PROPERTY(bool _opaque READ opaque WRITE setExplicitOpaque RESET resetOpaque NOTIFY opaqueChanged)
    Q_PROPERTY(bool _persistentOpenGLContext READ persistentOpenGLContext WRITE setPersistentOpenGLContext)
    Q_PROPERTY(bool _persistentSceneGraph READ persistentSceneGraph WRITE setPersistentSceneGraph)
    Q_PROPERTY(bool _haveCoverHint READ haveCoverHint WRITE setHaveCoverHint NOTIFY haveCoverChanged)
    Q_PROPERTY(QColor _backgroundColor READ backgroundColor WRITE setBackgroundColor NOTIFY backgroundColorChanged)
    Q_PROPERTY(bool _coverIsPrimaryWindow READ coverIsPrimaryWindow WRITE setCoverIsPrimaryWindow NOTIFY coverIsPrimaryWindowChanged)
    Q_PROPERTY(bool _coverVisible READ coverVisible WRITE setExplicitCoverVisible RESET resetCoverVisible NOTIFY coverVisibleChanged)
    Q_PROPERTY(QQuickWindow *_proxyWindow READ proxyWindow WRITE setProxyWindow NOTIFY proxyWindowChanged)
    Q_PROPERTY(QWindow *_mainWindow READ mainWindow WRITE setMainWindow NOTIFY mainWindowChanged)
    Q_PROPERTY(qreal _windowOpacity READ windowOpacity WRITE setWindowOpacity NOTIFY windowOpacityChanged)
    Q_PROPERTY(QRectF _backgroundRect READ backgroundRect WRITE setBackgroundRect NOTIFY backgroundRectChanged)

public:
    explicit DeclarativeWindow(QQuickItem *parent = nullptr);
    ~DeclarativeWindow() override;

    DeclarativeOrientation::Orientation orientation() const { return m_orientation; }
    void setExplicitOrientation(DeclarativeOrientation::Orientation orientation);
    void resetOrientation();
    void setPageOrientation(DeclarativeOrientation::Orientation orientation);
    DeclarativeOrientation::Orientation deviceOrientation() const { return m_deviceOrientation; }
    void setDeviceOrientation(DeclarativeOrientation::Orientation orientation);
    DeclarativeOrientation::Orientations defaultAllowedOrientations() const { return m_defaultAllowedOrientations; }
    DeclarativeOrientation::Orientations allowedOrientations() const { return m_allowedOrientations; }
    void setAllowedOrientations(DeclarativeOrientation::Orientations orientations);
    int screenRotation() const;

    ApplicationBackground *background() const { return m_background; }
    void scheduleBackgroundUpdate();

    bool backgroundVisible() const { return m_backgroundVisible; }
    void setBackgroundVisible(bool visible);
    bool opaque() const { return m_opaque; }
    void setExplicitOpaque(bool opaque) { setOpaque(opaque, true); }
    void resetOpaque() { setOpaque(!m_backgroundVisible, false); }
    bool persistentOpenGLContext() const { return m_persistentOpenGLContext; }
    void setPersistentOpenGLContext(bool persistent);
    bool persistentSceneGraph() const { return m_persistentSceneGraph; }
    void setPersistentSceneGraph(bool persistent);
    bool haveCoverHint() const { return m_haveCoverHint; }
    void setHaveCoverHint(bool haveCover);
    QColor backgroundColor() const { return m_backgroundColor; }
    void setBackgroundColor(const QColor &color);
    bool coverIsPrimaryWindow() const { return m_coverIsPrimaryWindow; }
    void setCoverIsPrimaryWindow(bool primary);
    bool coverVisible() const { return m_coverVisible; }
    void setExplicitCoverVisible(bool visible);
    void resetCoverVisible();
    QWindow *mainWindow() const { return m_mainWindow; }
    void setMainWindow(QWindow *window);
    QQuickWindow *proxyWindow() const;
    void setProxyWindow(QQuickWindow *window);
    QWindow *switcherWindow() const;
    qreal windowOpacity() const { return m_windowOpacity; }
    void setWindowOpacity(qreal opacity);
    QRectF backgroundRect() const { return m_backgroundRect; }
    void setBackgroundRect(const QRectF &rect);

    Q_INVOKABLE void activate();
    Q_INVOKABLE void deactivate();
    Q_INVOKABLE void _processPendingDeletions();
    Q_INVOKABLE int _selectOrientation(int allowed, int suggested = -1) const;
    Q_INVOKABLE void _setCover(QObject *cover);
    Q_INVOKABLE void _updateCoverVisibility();

    // Filters see the mouse events of all items in the window, through QObject::eventFilter().
    void addMouseFilter(QObject *filter) { m_mouseFilters.append(filter); }
    void removeMouseFilter(QObject *filter) { m_mouseFilters.removeAll(filter); }
    static DeclarativeWindow *find(const QQuickItem *item);
    // Between the screen's native orientation, as rotated by the configuration, and orientation.
    static int screenAngle(DeclarativeOrientation::Orientation orientation);

Q_SIGNALS:
    void orientationChanged();
    void deviceOrientationChanged();
    void _allowedOrientationsChanged();
    void _orientationLockedChanged();
    void screenRotationChanged();
    void backgroundColorChanged();
    void backgroundVisibleChanged();
    void opaqueChanged();
    void coverIsPrimaryWindowChanged();
    void coverVisibleChanged();
    void proxyWindowChanged();
    void mainWindowChanged();
    void switcherWindowChanged(QWindow *window);
    void haveCoverChanged();
    void windowOpacityChanged();
    void backgroundRectChanged();

protected:
    bool childMouseEventFilter(QQuickItem *item, QEvent *event) override;
    void componentComplete() override;
    bool eventFilter(QObject *object, QEvent *event) override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    void keyReleaseEvent(QKeyEvent *event) override;
    void updatePolish() override;

private Q_SLOTS:
    void setScreenOrientation(Qt::ScreenOrientation orientation);
    void glContextDestroyed();
    void aboutToQuit();
    void screenGeometryChanged(const QRect &geometry);
    void coverWindowDestroyed();
    void mainWindowDestroyed();
    void proxyWindowDestroyed();
    void updateVisibility(bool visible);

private:
    void setOrientation(DeclarativeOrientation::Orientation orientation);
    void selectOrientation();
    void reportOrientation();
    void setOpaque(bool opaque, bool isExplicit);
    void setCoverVisible(bool visible);
    void setTargetVisible(bool visible);
    void setCoverParent(QWindow *window);
    void setWindow(QQuickWindow *window);
    void applyBackgroundColor();
    void updateWindowProperties();
    void updateMainWindowProperties(QWindow *window);
    void updateOpaqueRegion(QWindow *window);
    QWindow *targetWindow() const { return m_mainWindow ? m_mainWindow : m_window.data(); }

    QPointer<QQuickWindow> m_window;
    QList<QPointer<QObject>> m_mouseFilters;
    ApplicationBackground *m_background;
    WaylandBlurManager *m_blurManager;
    QQuickWindow *m_coverWindow = nullptr;
    QWindow *m_mainWindow = nullptr;
    QQuickWindow *m_proxyWindow = nullptr;
    DeclarativeOrientation::Orientation m_orientation = DeclarativeOrientation::Portrait;
    DeclarativeOrientation::Orientation m_deviceOrientation = DeclarativeOrientation::Portrait;
    DeclarativeOrientation::Orientations m_defaultAllowedOrientations;
    DeclarativeOrientation::Orientations m_allowedOrientations = DeclarativeOrientation::All;
    QRectF m_backgroundRect;
    QColor m_backgroundColor = Qt::transparent;
    qreal m_windowOpacity = 1;
    bool m_explicitOrientation = false;
    bool m_backgroundVisible = true;
    bool m_opaque = false;
    bool m_explicitOpaque = false;
    bool m_persistentOpenGLContext = false;
    bool m_persistentSceneGraph = false;
    bool m_coverIsPrimaryWindow = false;
    bool m_coverVisible = false;
    bool m_targetVisible = false;
    bool m_explicitCoverVisible = false;
    bool m_haveCoverHint = false;
    bool m_quitting = false;
    bool m_backgroundChanged = false;
    bool m_explicitColorScheme = false;
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVEWINDOW_H
