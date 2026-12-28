// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVECOVER_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVECOVER_H

#include <silicacontrol.h>

class DeclarativeCoverActionArea;

class DeclarativeCover : public Silica::Control
{
    Q_OBJECT
    Q_PROPERTY(DeclarativeCover::Status status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool allowResize READ allowResize WRITE setAllowResize NOTIFY allowResizeChanged)
    Q_PROPERTY(DeclarativeCover::Size size READ size NOTIFY sizeChanged)
    Q_PROPERTY(bool transparent READ transparent WRITE setTransparent NOTIFY transparentChanged)
    Q_PROPERTY(QQuickItem *coverActionArea READ coverActionArea CONSTANT)

public:
    enum Status {
        Inactive,
        Activating,
        Active,
        Deactivating
    };
    Q_ENUM(Status)

    enum Size {
        Small,
        Large
    };
    Q_ENUM(Size)

    explicit DeclarativeCover(QQuickItem *parent = nullptr);

    Status status() const { return m_status; }
    bool allowResize() const { return m_allowResize; }
    void setAllowResize(bool allow);
    Size size() const { return m_size; }
    void setSize(Size size, qreal width, qreal height);
    bool transparent() const { return m_transparent; }
    void setTransparent(bool transparent);
    QQuickItem *coverActionArea() const;

    Q_INVOKABLE void tryResize(bool allowResize, qreal w, qreal h);

Q_SIGNALS:
    void statusChanged();
    void allowResizeChanged();
    void sizeChanged();
    void transparentChanged();
    void requestResize(qreal w, qreal h);
    void applicationWindowChanged();

private Q_SLOTS:
    void setStatus(int status);

private:
    Status m_status = Inactive;
    Size m_size = Large;
    bool m_allowResize = false;
    bool m_transparent = false;
    DeclarativeCoverActionArea *m_actionArea;
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVECOVER_H
