// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVECOVERWINDOW_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVECOVERWINDOW_H

#include <QPointer>
#include <QQuickWindow>

#include "declarativecover.h"

class DeclarativeWindow;

class DeclarativeCoverWindow : public QQuickWindow
{
    Q_OBJECT
    Q_PROPERTY(DeclarativeCover *cover READ cover WRITE setCover NOTIFY coverChanged)
    Q_PROPERTY(QObject *mainWindow READ mainWindow WRITE setMainWindow NOTIFY mainWindowChanged)

public:
    explicit DeclarativeCoverWindow(QWindow *parent = nullptr);
    ~DeclarativeCoverWindow() override;

    DeclarativeCover *cover() const { return m_cover; }
    void setCover(DeclarativeCover *cover);

    QObject *mainWindow() const;
    void setMainWindow(QObject *window);

    // How a window property names another window.
    static QVariant windowReference(QWindow *window);

public Q_SLOTS:
    void setContentSize(qreal w, qreal h);
    void updateWindowProperties();

Q_SIGNALS:
    void mainWindowChanged();
    void coverChanged();

protected:
    void resizeEvent(QResizeEvent *event) override;

private Q_SLOTS:
    void coverDestroyed();
    void updateCoverVisibility(bool visible);

private:
    void hideCoverOfVisibleWindow();

    QPointer<DeclarativeWindow> m_mainWindow;
    DeclarativeCover *m_cover = nullptr;
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVECOVERWINDOW_H
