// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_ANIMATEDLOADER_H
#define SAILFISH_SILICA_PLUGIN_ANIMATEDLOADER_H

#include <QQuickItem>
#include <QJSValue>
#include <QPointer>
#include <qqml.h>
#include <QQmlIncubator>
#include <QQmlComponent>

class AnimatedLoaderAttached;

// Loads an item, and lets QML animate the change from the one before.
class AnimatedLoader : public QQuickItem
{
    Q_OBJECT
    Q_PROPERTY(QJSValue source READ source WRITE setSource NOTIFY sourceChanged)
    Q_PROPERTY(bool active READ isActive WRITE setActive NOTIFY activeChanged)
    Q_PROPERTY(bool asynchronous READ asynchronous WRITE setAsynchronous RESET resetAsynchronous NOTIFY asynchronousChanged)
    Q_PROPERTY(Status status READ status NOTIFY statusChanged)
    Q_PROPERTY(bool animating READ isAnimating WRITE setAnimating NOTIFY animatingChanged)
    Q_PROPERTY(bool transitioning READ isTransitioning NOTIFY transitioningChanged)
    Q_PROPERTY(bool transitionEnabled READ transitionEnabled WRITE setTransitionEnabled RESET resetTransitionEnabled NOTIFY transitionEnabledChanged)
    Q_PROPERTY(QQuickItem* item READ item NOTIFY itemChanged)
    Q_PROPERTY(QQuickItem* replacedItem READ replacedItem NOTIFY replacedItemChanged)
    Q_CLASSINFO("DefaultProperty", "data")
public:
    enum Status { Null, Ready, Loading, Error };
    Q_ENUM(Status)

    explicit AnimatedLoader(QQuickItem *parent = nullptr);
    ~AnimatedLoader() override;

    QJSValue source() const { return m_source; }
    void setSource(const QJSValue &source);
    bool isActive() const { return m_active; }
    void setActive(bool active);
    bool asynchronous() const { return m_asynchronous; }
    void setAsynchronous(bool asynchronous);
    void resetAsynchronous();
    Status status() const { return m_status; }
    bool isAnimating() const { return m_animating; }
    void setAnimating(bool animating);
    bool isTransitioning() const { return m_transitioning; }
    bool transitionEnabled() const { return m_transitionEnabled; }
    void setTransitionEnabled(bool enabled);
    void resetTransitionEnabled();
    QQuickItem *item() const { return m_item; }
    QQuickItem *replacedItem() const { return m_replacedItem; }

    Q_INVOKABLE void load(const QJSValue &source, const QString &transition = QString(),
                          const QJSValue &properties = QJSValue(QJSValue::UndefinedValue));

    static AnimatedLoaderAttached *qmlAttachedProperties(QObject *object);

Q_SIGNALS:
    void sourceChanged();
    void activeChanged();
    void asynchronousChanged();
    void statusChanged();
    void animatingChanged();
    void transitioningChanged();
    void transitionEnabledChanged();
    void itemChanged();
    void replacedItemChanged();
    void transitionComplete();
    void aboutToComplete();
    void loaded();
    void error(const QString &errorString);
    void initializeItem(QQuickItem *item);
    void animate(const QString &transition);
    void completeAnimation();

protected:
    void componentComplete() override;
    void itemChange(ItemChange change, const ItemChangeData &data) override;
    void updatePolish() override;

private:
    friend class AnimatedLoaderAttached;

    class Incubator : public QQmlIncubator
    {
    public:
        Incubator(AnimatedLoader *loader, IncubationMode mode) : QQmlIncubator(mode), m_loader(loader) {}

    protected:
        void setInitialState(QObject *object) override;
        void statusChanged(Status status) override;

    private:
        AnimatedLoader * const m_loader;
    };

    void updateAsynchronous(bool asynchronous);
    void updateTransitionEnabled(bool enabled);
    void queueLoad();
    void loadComponent();
    void unload();
    void componentStatusChanged(QQmlComponent::Status status);
    void setInitialState(QObject *object);
    void incubatorStatusChanged(QQmlIncubator *incubator, QQmlIncubator::Status status);
    void attachedStatusChanged(AnimatedLoaderAttached *attached);
    void showItem(QQuickItem *item);
    void fail(const QString &errorString);
    void replaceItem(QQuickItem *item);
    void finishTransition();
    void discard(QQuickItem *item);

    Incubator m_asynchronousIncubator;
    Incubator m_synchronousIncubator;
    QJSValue m_source;
    QJSValue m_properties;
    QString m_transition;
    QPointer<QQmlComponent> m_component;
    QScopedPointer<QQmlComponent> m_ownedComponent;
    QPointer<AnimatedLoaderAttached> m_loadingItem;
    QPointer<QQuickItem> m_item;
    QPointer<QQuickItem> m_replacedItem;
    Status m_status = Null;
    bool m_active = true;
    bool m_animating = false;
    bool m_loadQueued = false;
    bool m_animateReplace = true;
    bool m_asynchronous = false;
    bool m_asynchronousExplicit = false;
    bool m_transitioning = false;
    bool m_transitionEnabled = true;
    bool m_transitionEnabledExplicit = false;
};

class AnimatedLoaderAttached : public QObject
{
    Q_OBJECT
    Q_PROPERTY(AnimatedLoader::Status status READ status WRITE setStatus NOTIFY statusChanged)
    Q_PROPERTY(QString errorString READ errorString WRITE setErrorString NOTIFY errorStringChanged)
    Q_PROPERTY(bool asynchronous READ asynchronous NOTIFY asynchronousChanged)
public:
    explicit AnimatedLoaderAttached(QObject *parent = nullptr) : QObject(parent), m_item(qobject_cast<QQuickItem*>(parent)) {}
    AnimatedLoader::Status status() const { return m_status; }
    void setStatus(AnimatedLoader::Status status);
    QString errorString() const { return m_errorString; }
    void setErrorString(const QString &error);
    bool asynchronous() const { return m_asynchronous; }
    void setAsynchronous(bool asynchronous);
    void setLoader(AnimatedLoader *loader) { m_loader = loader; }
    QQuickItem *item() const { return m_item; }
Q_SIGNALS:
    void statusChanged();
    void errorStringChanged();
    void asynchronousChanged();

private:
    QPointer<AnimatedLoader> m_loader;
    QQuickItem * const m_item;
    QString m_errorString;
    AnimatedLoader::Status m_status = AnimatedLoader::Ready;
    bool m_asynchronous = false;
};

QML_DECLARE_TYPEINFO(AnimatedLoader, QML_HAS_ATTACHED_PROPERTIES)

#endif // SAILFISH_SILICA_PLUGIN_ANIMATEDLOADER_H
