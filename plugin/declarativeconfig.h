// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVECONFIG_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVECONFIG_H

#include <QObject>
#include <QPointer>
#include <QQuickItem>
#include <qqml.h>

class DeclarativeConfigApi : public QObject
{
    Q_OBJECT
    Q_PROPERTY(DemoMode demoMode READ demoMode CONSTANT)
    Q_PROPERTY(bool wayland READ wayland CONSTANT)
    Q_PROPERTY(bool desktop READ desktop CONSTANT)
    Q_PROPERTY(bool layoutGrid READ layoutGrid CONSTANT)
    Q_PROPERTY(double sailfishVersion READ sailfishVersion CONSTANT)
public:
    enum DemoMode {
        Normal,
        Demo,
        Retail
    };
    Q_ENUM(DemoMode)

    explicit DeclarativeConfigApi(QObject *parent = nullptr);

    // The home screen's windows from bottom to top
    Q_INVOKABLE void setCompositorWindows(const QList<QObject*> &windows);
    static QList<QPointer<QQuickItem>> compositorWindows();

    static DeclarativeConfigApi *instance();

    DemoMode demoMode() const;
    bool wayland() const { return m_wayland; }
    bool desktop() const { return false; }
    bool layoutGrid() const { return m_layoutGrid; }
    // The Silica generation, not the version of the system
    double sailfishVersion() const { return 3.1f; }

private:
    DemoMode m_demoMode = Normal;
    bool m_wayland;
    bool m_layoutGrid;
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVECONFIG_H
