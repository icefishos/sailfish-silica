// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativecoverwindow.h"
#include "declarativewindow.h"
#include "silicatheme.h"

#include <QGuiApplication>
#include <QResizeEvent>
#include <qpa/qplatformnativeinterface.h>

DeclarativeCoverWindow::DeclarativeCoverWindow(QWindow *parent)
    : QQuickWindow(parent)
{
    if (QGuiApplication::platformName() != QLatin1String("wayland"))
        return;

    setObjectName(QStringLiteral("CoverWindow"));
    setFlags(flags() | Qt::CoverWindow | Qt::FramelessWindowHint);
    if (requestedFormat().alphaBufferSize() > 0) {
        setColor(Qt::transparent);
    } else {
        qWarning("The cover has no alpha channel and will be black: "
                 "call QQuickWindow::setDefaultAlphaBuffer(true) before creating windows");
        setColor(Qt::black);
    }
}

DeclarativeCoverWindow::~DeclarativeCoverWindow()
{
}

QVariant DeclarativeCoverWindow::windowReference(QWindow *window)
{
    return QStringLiteral("__winref:%1").arg(window->winId());
}

void DeclarativeCoverWindow::setCover(DeclarativeCover *cover)
{
    if (m_cover == cover)
        return;

    if (m_cover) {
        disconnect(m_cover, &DeclarativeCover::requestResize, this, &DeclarativeCoverWindow::setContentSize);
        disconnect(m_cover, &QObject::destroyed, this, &DeclarativeCoverWindow::coverDestroyed);
        disconnect(m_cover, &DeclarativeCover::transparentChanged, this, &DeclarativeCoverWindow::updateWindowProperties);
        disconnect(this, &QWindow::visibleChanged, this, &DeclarativeCoverWindow::updateCoverVisibility);
    }

    m_cover = cover;
    setContentSize(width(), height());
    if (m_cover) {
        connect(m_cover, &DeclarativeCover::requestResize, this, &DeclarativeCoverWindow::setContentSize);
        connect(m_cover, &QObject::destroyed, this, &DeclarativeCoverWindow::coverDestroyed);
        connect(m_cover, &DeclarativeCover::transparentChanged, this, &DeclarativeCoverWindow::updateWindowProperties);
        connect(this, &QWindow::visibleChanged, this, &DeclarativeCoverWindow::updateCoverVisibility);
    }
    hideCoverOfVisibleWindow();
    emit coverChanged();
}

QObject *DeclarativeCoverWindow::mainWindow() const
{
    return m_mainWindow;
}

void DeclarativeCoverWindow::setMainWindow(QObject *object)
{
    if (m_mainWindow == object)
        return;

    if (m_mainWindow) {
        disconnect(m_mainWindow, &DeclarativeWindow::coverIsPrimaryWindowChanged,
                   this, &DeclarativeCoverWindow::updateWindowProperties);
    }
    m_mainWindow = qobject_cast<DeclarativeWindow *>(object);
    if (m_mainWindow) {
        connect(m_mainWindow, &DeclarativeWindow::coverIsPrimaryWindowChanged,
                this, &DeclarativeCoverWindow::updateWindowProperties);
        hideCoverOfVisibleWindow();
    }
    emit mainWindowChanged();
}

// Until the first visibility change the cover follows the main window.
void DeclarativeCoverWindow::hideCoverOfVisibleWindow()
{
    if (m_mainWindow && m_cover)
        m_cover->setVisible(!m_mainWindow->isVisible());
}

void DeclarativeCoverWindow::coverDestroyed()
{
    m_cover = nullptr;
    emit coverChanged();
}

void DeclarativeCoverWindow::updateCoverVisibility(bool visible)
{
    if (m_cover)
        m_cover->setVisible(visible);
}

void DeclarativeCoverWindow::resizeEvent(QResizeEvent *event)
{
    setContentSize(event->size().width(), event->size().height());
}

// Covers that cannot be resized keep the large size and are scaled to the window instead.
void DeclarativeCoverWindow::setContentSize(qreal w, qreal h)
{
    if (!m_cover)
        return;

    const QSize largeSize = Silica::Theme::instance()->coverSizeLarge();
    const bool resize = m_cover->allowResize();
    const QSizeF size = resize ? QSizeF(int(w), int(h)) : QSizeF(largeSize);

    QQuickItem *content = contentItem();
    content->setX(resize ? 0 : int((w - largeSize.width()) * 0.5));
    content->setY(resize ? 0 : int((h - largeSize.height()) * 0.5));
    content->setWidth(size.width());
    content->setHeight(size.height());
    content->setScale(resize ? 1 : w / size.width());

    m_cover->setSize(resize && w < largeSize.width() ? DeclarativeCover::Small : DeclarativeCover::Large,
                     size.width(), size.height());
}

void DeclarativeCoverWindow::updateWindowProperties()
{
    if (!handle())
        return;

    QPlatformNativeInterface *native = QGuiApplication::platformNativeInterface();
    const auto setProperty = [&](const char *name, const QVariant &value) {
        native->setWindowProperty(handle(), QString::fromLatin1(name), value);
    };

    setProperty("TRANSPARENT", m_cover && m_cover->transparent());
    setProperty("WINID", uint(winId()));
    if (m_mainWindow && m_mainWindow->coverIsPrimaryWindow()) {
        QWindow *window = m_mainWindow->proxyWindow();
        setProperty("CATEGORY", QStringLiteral("silica-cover"));
        setProperty("SAILFISH_COVER_WINDOW", windowReference(this));
        setProperty("SAILFISH_APPLICATION_WINDOW", window ? windowReference(window) : QVariant());
    } else {
        setProperty("CATEGORY", QStringLiteral("cover"));
    }
}
