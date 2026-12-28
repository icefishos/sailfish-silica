// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativeconfig.h"
#include <MDConfItem>
#include <QGuiApplication>

static QList<QPointer<QQuickItem>> g_compositorWindows;

DeclarativeConfigApi::DeclarativeConfigApi(QObject *parent)
    : QObject(parent)
    , m_wayland(QGuiApplication::platformName() == QLatin1String("wayland"))
    , m_layoutGrid(MDConfItem(QStringLiteral("/sailfish/silica/layoutgrid")).value().toBool())
{
    const QVariant mode = MDConfItem(QStringLiteral("/sailfish/silica/demomode")).value();
    if (mode.type() == QVariant::Bool)
        m_demoMode = mode.toBool() ? Demo : Normal;
    else if (mode.toString() == QLatin1String("demo"))
        m_demoMode = Demo;
    else if (mode.toString() == QLatin1String("retail"))
        m_demoMode = Retail;
}

void DeclarativeConfigApi::setCompositorWindows(const QList<QObject*> &windows)
{
    g_compositorWindows.clear();
    for (QObject *window : windows) {
        if (auto *item = qobject_cast<QQuickItem *>(window))
            g_compositorWindows.append(item);
    }
}

QList<QPointer<QQuickItem>> DeclarativeConfigApi::compositorWindows()
{
    return g_compositorWindows;
}

// Singleton instance
static DeclarativeConfigApi *g_configInstance = nullptr;

DeclarativeConfigApi *DeclarativeConfigApi::instance()
{
    if (!g_configInstance) {
        g_configInstance = new DeclarativeConfigApi();
    }
    return g_configInstance;
}

DeclarativeConfigApi::DemoMode DeclarativeConfigApi::demoMode() const
{
    return m_wayland ? m_demoMode : Normal;
}
