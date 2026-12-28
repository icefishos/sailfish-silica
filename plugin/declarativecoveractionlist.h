// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVECOVERACTIONLIST_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVECOVERACTIONLIST_H

#include <QDBusContext>
#include <QObject>
#include <QPointer>
#include <QQmlListProperty>
#include <QQmlParserStatus>
#include <QTimer>
#include <QWindow>

class DeclarativeCoverAction;
class DeclarativeWindow;

// The buttons the home screen shows on an application's cover. It learns about them from
// a window property and reports presses over D-Bus.
class DeclarativeCoverActionList : public QObject, public QQmlParserStatus, public QDBusContext
{
    Q_OBJECT
    Q_INTERFACES(QQmlParserStatus)
    Q_CLASSINFO("DefaultProperty", "actions")
    Q_PROPERTY(QQmlListProperty<DeclarativeCoverAction> actions READ actions CONSTANT)
    Q_PROPERTY(bool enabled READ isEnabled WRITE setEnabled NOTIFY enabledChanged)
    Q_PROPERTY(bool iconBackground READ iconBackground WRITE setIconBackground NOTIFY iconBackgroundChanged)
    Q_PROPERTY(QWindow *window READ window WRITE setExplicitWindow NOTIFY windowChanged)

public:
    explicit DeclarativeCoverActionList(QObject *parent = nullptr);
    ~DeclarativeCoverActionList() override;

    QQmlListProperty<DeclarativeCoverAction> actions();
    bool isEnabled() const { return m_enabled; }
    void setEnabled(bool enabled);
    bool iconBackground() const { return m_iconBackground; }
    void setIconBackground(bool background);
    QWindow *window() const { return m_window; }
    void setExplicitWindow(QWindow *window);

    void classBegin() override {}
    void componentComplete() override;
    bool eventFilter(QObject *object, QEvent *event) override;

public Q_SLOTS:
    void trigger(int id);

Q_SIGNALS:
    void enabledChanged();
    void iconBackgroundChanged();
    void windowChanged(QWindow *window);

private Q_SLOTS:
    void switcherWindowChanged();
    void coversUpdated();
    void enableActiveCovers();

private:
    static void appendAction(QQmlListProperty<DeclarativeCoverAction> *property, DeclarativeCoverAction *action);
    static int actionCount(QQmlListProperty<DeclarativeCoverAction> *property);
    static DeclarativeCoverAction *actionAt(QQmlListProperty<DeclarativeCoverAction> *property, int index);
    static void clearActions(QQmlListProperty<DeclarativeCoverAction> *property);

    void setWindow(QWindow *window);
    void disableActiveCovers();
    bool canChangeProperty() const;
    QString publishedActions() const;
    bool isOwn(const QString &actions) const;
    void publishActions(const QString &actions);
    void registerService();
    bool isCallerAllowed() const;

    QList<DeclarativeCoverAction *> m_actions;
    QPointer<QWindow> m_window;
    QPointer<DeclarativeWindow> m_applicationWindow;
    QString m_service;
    QString m_path;
    QTimer m_updateTimer;
    bool m_enabled = true;
    bool m_wayland;
    bool m_followSwitcherWindow = true;
    bool m_iconBackground = false;
    bool m_registered = false;
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVECOVERACTIONLIST_H
