// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_SLIDEABLE_H
#define SAILFISH_SILICA_PLUGIN_SLIDEABLE_H

#include "silicacontrol.h"

#include <QBasicTimer>
#include <QList>
#include <QPointer>
#include <QQuickItem>
#include <qqml.h>

class Slideable;

class Slide : public QObject
{
    Q_OBJECT
    Q_PROPERTY(Slideable *view READ view NOTIFY viewChanged)
    Q_PROPERTY(Slideable *_view READ view WRITE setView NOTIFY viewChanged)
    Q_PROPERTY(QQuickItem *backward READ backward WRITE setBackward NOTIFY backwardItemChanged)
    Q_PROPERTY(QQuickItem *forward READ forward WRITE setForward NOTIFY forwardItemChanged)
    Q_PROPERTY(qreal offset READ offset NOTIFY offsetChanged)
    Q_PROPERTY(qreal _offset READ offset WRITE setOffset NOTIFY offsetChanged)
    Q_PROPERTY(bool isCurrent READ isCurrent NOTIFY currentItemChanged)
    Q_PROPERTY(bool isExposed READ isExposed NOTIFY exposedChanged)
    Q_PROPERTY(bool isFirst READ isFirst WRITE setIsFirst RESET resetIsFirst NOTIFY firstItemChanged)
    Q_PROPERTY(bool isLast READ isLast WRITE setIsLast RESET resetIsLast NOTIFY lastItemChanged)
    Q_PROPERTY(bool inCache READ inCache NOTIFY inCacheChanged)
    Q_PROPERTY(bool keepAlive READ keepAlive WRITE setKeepAlive NOTIFY keepAliveChanged)
    Q_PROPERTY(QObject *_object READ object CONSTANT)

public:
    enum Flow {
        LeftToRight = 0,
        RightToLeft = 180,
        TopToBottom = 90,
        BottomToTop = 270
    };
    Q_ENUM(Flow)

    enum Direction {
        NoDirection,
        Forward,
        Backward = -1
    };
    Q_ENUM(Direction)

    explicit Slide(QObject *parent = nullptr);
    ~Slide() override;

    QQuickItem *item() const { return m_item; }
    QObject *object() { return this; }

    Slideable *view() const;
    void setView(Slideable *view);

    QQuickItem *backward() const { return m_backward; }
    void setBackward(QQuickItem *backward);
    QQuickItem *forward() const { return m_forward; }
    void setForward(QQuickItem *forward);

    qreal offset() const { return m_offset; }
    void setOffset(qreal offset);
    void updateOffset();

    bool isCurrent() const { return m_isCurrent; }
    bool isExposed() const { return m_isCurrent || m_isAlternate; }
    void setRoles(bool current, bool alternate);

    bool isFirst() const { return m_isFirst; }
    void setIsFirst(bool first);
    void resetIsFirst();
    bool isLast() const { return m_isLast; }
    void setIsLast(bool last);
    void resetIsLast();

    bool isAlternate() const { return m_isAlternate; }
    bool inCache() const { return m_inCache; }
    void setInCache(bool inCache);
    bool keepAlive() const { return m_keepAlive; }
    void setKeepAlive(bool keepAlive);

    static Slide *qmlAttachedProperties(QObject *object);

signals:
    void viewChanged();
    void backwardItemChanged();
    void forwardItemChanged();
    void offsetChanged();
    void currentItemChanged();
    void exposedChanged();
    void firstItemChanged();
    void lastItemChanged();
    void transitionItemChanged();
    void inCacheChanged();
    void keepAliveChanged();
    void remove();
    void cleanup();

private:
    void updateFirst(bool first);
    void updateLast(bool last);

    QQuickItem *m_item;
    QPointer<QObject> m_view;
    QPointer<QQuickItem> m_backward;
    QPointer<QQuickItem> m_forward;
    qreal m_offset = 0.0;
    bool m_isCurrent = false;
    bool m_isAlternate = false;
    bool m_isFirst = true;
    bool m_isLast = true;
    bool m_explicitFirst = false;
    bool m_explicitLast = false;
    bool m_inCache = true;
    bool m_keepAlive = false;
};

class Slideable : public Silica::Control
{
    Q_OBJECT
    Q_PROPERTY(QQuickItem *currentItem READ currentItem WRITE setCurrentItem NOTIFY currentItemChanged)
    Q_PROPERTY(QQuickItem *alternateItem READ alternateItem NOTIFY alternateItemChanged)
    Q_PROPERTY(QQuickItem *_alternateItem READ alternateItem WRITE setAlternateItem NOTIFY alternateItemChanged)
    Q_PROPERTY(Slide::Flow flow READ flow WRITE setFlow NOTIFY flowChanged)
    Q_PROPERTY(int cacheSize READ cacheSize WRITE setCacheSize NOTIFY cacheSizeChanged)
    Q_PROPERTY(int cacheExpiry READ cacheExpiry WRITE setCacheExpiry NOTIFY cacheExpiryChanged)

public:
    explicit Slideable(QQuickItem *parent = nullptr);
    ~Slideable() override;

    QQuickItem *currentItem() const;
    void setCurrentItem(QQuickItem *item);
    QQuickItem *alternateItem() const;
    void setAlternateItem(QQuickItem *item);
    Slide::Flow flow() const { return m_flow; }
    void setFlow(Slide::Flow flow);
    int cacheSize() const { return m_cacheSize; }
    void setCacheSize(int size);
    int cacheExpiry() const { return m_cacheExpiry; }
    void setCacheExpiry(int expiry);

    Q_INVOKABLE void cache(QQuickItem *item);

signals:
    void currentItemChanged();
    void alternateItemChanged();
    void exposedChanged();
    void flowChanged();
    void cacheSizeChanged();
    void cacheExpiryChanged();
    void createAdjacentItem(QQuickItem *item, int direction);

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    void enter(Slide *slide);
    void trimCache();

    QPointer<Slide> m_current;
    QPointer<Slide> m_alternate;
    QList<QPointer<Slide>> m_cache;     // Most recently used first
    QBasicTimer m_cacheTimer;
    Slide::Flow m_flow = Slide::LeftToRight;
    int m_cacheSize = 3;
    int m_cacheExpiry = 0;
};

QML_DECLARE_TYPEINFO(Slide, QML_HAS_ATTACHED_PROPERTIES)

#endif // SAILFISH_SILICA_PLUGIN_SLIDEABLE_H
