// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativecoveractionlist.h"
#include "declarativecoveraction.h"
#include "declarativewindow.h"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusError>
#include <QFileInfo>
#include <QGuiApplication>
#include <QPlatformSurfaceEvent>
#include <QQmlContext>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <qpa/qplatformnativeinterface.h>

namespace {

// Four lines for every action and a last one for the icon background.
const QString ActionsProperty = QStringLiteral("_APP_COVER_ACTION");
const QString HomeService = QStringLiteral("com.jolla.lipstick");
const int MaximumNameLength = 184;

QString newServiceName()
{
    static int lastId = 0;
    const int id = ++lastId;
    const qint64 pid = QCoreApplication::applicationPid();

    const QString organization = QCoreApplication::organizationName();
    const QString application = QCoreApplication::applicationName().replace(QLatin1Char('-'), QLatin1Char('_'));
    static const QRegularExpression organizationName(
                QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*(\\.[A-Za-z_][A-Za-z0-9_-]*)*$"));
    static const QRegularExpression applicationName(QStringLiteral("^[A-Za-z_][A-Za-z0-9_]*$"));

    if (organization.length() + application.length() <= MaximumNameLength
            && organizationName.match(organization).hasMatch() && applicationName.match(application).hasMatch()) {
        return QStringLiteral("org.sailfishos.coveraction.%1.%2.pid%3.id%4")
                .arg(organization, application).arg(pid).arg(id);
    }

    // Process ids can repeat between sandboxes, a random number tells those apart.
    static const int uid = QRandomGenerator::global()->bounded(1, 0x7fffffff);
    return QStringLiteral("org.sailfishos.coveraction.uid%1.pid%2.id%3").arg(uid).arg(pid).arg(id);
}

}

DeclarativeCoverActionList::DeclarativeCoverActionList(QObject *parent)
    : QObject(parent)
    , m_service(newServiceName())
    , m_path(QLatin1Char('/') + QString(m_service).replace(QLatin1Char('.'), QLatin1Char('/')).remove(QLatin1Char('-')))
    , m_wayland(QGuiApplication::platformName() == QLatin1String("wayland"))
{
    m_updateTimer.setSingleShot(true);
    m_updateTimer.setInterval(0);
    connect(&m_updateTimer, &QTimer::timeout, this, &DeclarativeCoverActionList::enableActiveCovers);
}

DeclarativeCoverActionList::~DeclarativeCoverActionList()
{
    if (canChangeProperty())
        disableActiveCovers();
    if (m_registered) {
        QDBusConnection::sessionBus().unregisterService(m_service);
        QDBusConnection::sessionBus().unregisterObject(m_path);
    }
}

QQmlListProperty<DeclarativeCoverAction> DeclarativeCoverActionList::actions()
{
    return QQmlListProperty<DeclarativeCoverAction>(this, nullptr, &appendAction, &actionCount, &actionAt, &clearActions);
}

void DeclarativeCoverActionList::appendAction(QQmlListProperty<DeclarativeCoverAction> *property, DeclarativeCoverAction *action)
{
    auto *list = static_cast<DeclarativeCoverActionList *>(property->object);
    if (!action)
        return;
    list->m_actions.append(action);
    connect(action, &DeclarativeCoverAction::iconSourceChanged, list, &DeclarativeCoverActionList::coversUpdated);
    list->coversUpdated();
}

int DeclarativeCoverActionList::actionCount(QQmlListProperty<DeclarativeCoverAction> *property)
{
    return static_cast<DeclarativeCoverActionList *>(property->object)->m_actions.count();
}

DeclarativeCoverAction *DeclarativeCoverActionList::actionAt(QQmlListProperty<DeclarativeCoverAction> *property, int index)
{
    return static_cast<DeclarativeCoverActionList *>(property->object)->m_actions.value(index);
}

void DeclarativeCoverActionList::clearActions(QQmlListProperty<DeclarativeCoverAction> *property)
{
    auto *list = static_cast<DeclarativeCoverActionList *>(property->object);
    for (DeclarativeCoverAction *action : qAsConst(list->m_actions))
        action->disconnect(list);
    list->m_actions.clear();
    list->disableActiveCovers();
}

void DeclarativeCoverActionList::setEnabled(bool enabled)
{
    if (m_enabled == enabled)
        return;

    m_enabled = enabled;
    if (enabled)
        coversUpdated();
    else
        disableActiveCovers();
    emit enabledChanged();
}

void DeclarativeCoverActionList::setIconBackground(bool background)
{
    if (m_iconBackground == background)
        return;

    m_iconBackground = background;
    coversUpdated();
    emit iconBackgroundChanged();
}

void DeclarativeCoverActionList::setExplicitWindow(QWindow *window)
{
    m_followSwitcherWindow = false;
    setWindow(window);
}

void DeclarativeCoverActionList::setWindow(QWindow *window)
{
    if (m_window == window)
        return;

    if (m_window) {
        m_window->removeEventFilter(this);
        if (m_enabled)
            disableActiveCovers();
    }
    m_window = window;
    if (m_window) {
        m_window->installEventFilter(this);
        if (m_enabled)
            coversUpdated();
    }
    emit windowChanged(window);
}

void DeclarativeCoverActionList::componentComplete()
{
    QQmlContext *context = qmlContext(this);
    if (!context)
        return;

    m_applicationWindow = qobject_cast<DeclarativeWindow *>(
                context->contextProperty(QStringLiteral("__silica_applicationwindow_instance")).value<QObject *>());
    if (m_applicationWindow) {
        connect(m_applicationWindow, &DeclarativeWindow::switcherWindowChanged,
                this, &DeclarativeCoverActionList::switcherWindowChanged);
        switcherWindowChanged();
    }
}

void DeclarativeCoverActionList::switcherWindowChanged()
{
    if (m_followSwitcherWindow)
        setWindow(m_applicationWindow ? m_applicationWindow->switcherWindow() : nullptr);
}

bool DeclarativeCoverActionList::eventFilter(QObject *, QEvent *event)
{
    if (event->type() == QEvent::PlatformSurface
            && static_cast<QPlatformSurfaceEvent *>(event)->surfaceEventType() == QPlatformSurfaceEvent::SurfaceCreated) {
        coversUpdated();
    }
    return false;
}

void DeclarativeCoverActionList::coversUpdated()
{
    m_updateTimer.start();
}

void DeclarativeCoverActionList::enableActiveCovers()
{
    if (!m_enabled || m_actions.isEmpty() || !canChangeProperty())
        return;

    QStringList lines;
    for (int i = 0; i < m_actions.count(); ++i)
        lines << m_service << QStringLiteral("trigger") << QString::number(i) << m_actions.at(i)->iconSource().toString();
    lines << QString::number(m_iconBackground);
    publishActions(lines.join(QLatin1Char('\n')));
    registerService();
}

void DeclarativeCoverActionList::disableActiveCovers()
{
    if (canChangeProperty() && isOwn(publishedActions()))
        publishActions(QString());
}

bool DeclarativeCoverActionList::canChangeProperty() const
{
    return m_wayland && m_window && m_window->handle();
}

QString DeclarativeCoverActionList::publishedActions() const
{
    return QGuiApplication::platformNativeInterface()->windowProperty(m_window->handle(), ActionsProperty).toString();
}

bool DeclarativeCoverActionList::isOwn(const QString &actions) const
{
    return actions.startsWith(m_service + QLatin1Char('\n'));
}

// Another list may have its actions on the same window, those stay in front of ours.
void DeclarativeCoverActionList::publishActions(const QString &actions)
{
    QStringList all;
    const QString published = publishedActions();
    if (!published.isEmpty() && !isOwn(published))
        all << published;
    if (!actions.isEmpty())
        all << actions;
    QGuiApplication::platformNativeInterface()->setWindowProperty(
                m_window->handle(), ActionsProperty,
                all.isEmpty() ? QVariant() : QVariant(all.join(QLatin1Char('\n'))));
}

void DeclarativeCoverActionList::registerService()
{
    if (m_registered)
        return;

    QDBusConnection bus = QDBusConnection::sessionBus();
    if (!bus.isConnected()) {
        qWarning("Cover actions: no connection to the session bus");
    } else if (!bus.registerObject(m_path, QStringLiteral("org.sailfishos.silica.coveraction"),
                                   this, QDBusConnection::ExportAllSlots)
               || !bus.registerService(m_service)) {
        qWarning("Cover actions: cannot register %s: %s", qPrintable(m_service), qPrintable(bus.lastError().message()));
    } else {
        m_registered = true;
    }
}

// Only the home screen and privileged processes may press the buttons.
bool DeclarativeCoverActionList::isCallerAllowed() const
{
    if (!calledFromDBus())
        return true;

    QDBusConnectionInterface *bus = connection().interface();
    const uint pid = bus->servicePid(message().service());
    if (bus->isServiceRegistered(HomeService).value() && pid == bus->servicePid(HomeService))
        return true;

    const QFileInfo process(QStringLiteral("/proc/%1").arg(pid));
    if (process.exists() && (process.group() == QLatin1String("privileged") || process.owner() == QLatin1String("root")))
        return true;

    sendErrorReply(QDBusError::AccessDenied,
                   QStringLiteral("PID %1 is not the owner of '%2' or in privileged group").arg(pid).arg(HomeService));
    return false;
}

void DeclarativeCoverActionList::trigger(int id)
{
    if (isCallerAllowed() && id >= 0 && id < m_actions.count())
        emit m_actions.at(id)->triggered();
}
