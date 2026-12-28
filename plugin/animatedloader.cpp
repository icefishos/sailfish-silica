// SPDX-License-Identifier: LGPL-2.1-only

#include "animatedloader.h"

#include <QQmlEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQmlInfo>
#include <QTimer>
#include <QQuickWindow>
#include <private/qquickitem_p.h>

namespace {
// Sets the properties through QML, so that values are converted as in an assignment there.
class PropertyAssigner : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QObject *object READ object CONSTANT)
    Q_PROPERTY(QJSValue properties READ properties CONSTANT)
public:
    static void assignProperties(QQmlEngine *engine, QObject *object, const QJSValue &properties)
    {
        static QHash<QQmlEngine *, PropertyAssigner *> instances;
        PropertyAssigner *&assigner = instances[engine];
        if (!assigner) {
            assigner = new PropertyAssigner(engine);
            QObject::connect(engine, &QObject::destroyed, assigner, [engine, assigner]() {
                instances.remove(engine);
                delete assigner;
            });
        }
        assigner->assignProperties(object, properties);
    }

private:
    explicit PropertyAssigner(QQmlEngine *engine, QObject *parent = nullptr)
        : QObject(parent)
        , m_expression(engine->rootContext(), this, QLatin1String(
              "var target = object\n"
              "var source = properties\n"
              "var errors = []\n"
              "for (var property in source) {\n"
              "    try {\n"
              "        target[property] = source[property]\n"
              "    } catch (error) {\n"
              "        errors.push(error.message)\n"
              "    }\n"
              "}\n"
              "if (errors.length > 0) {"
              "    throw errors.join('\\n')\n"
              "}\n"))
    {
    }

    QObject *object() const { return m_object; }
    QJSValue properties() const { return m_properties; }

    void assignProperties(QObject *object, const QJSValue &properties)
    {
        m_object = object;
        m_properties = properties;
        m_expression.evaluate();
        if (m_expression.hasError()) {
            qmlInfo(object) << m_expression.error();
            m_expression.clearError();
        }
        m_object = nullptr;
        m_properties = QJSValue();
    }

    QQmlExpression m_expression;
    QObject *m_object = nullptr;
    QJSValue m_properties;
};
}

AnimatedLoader::AnimatedLoader(QQuickItem *parent)
    : QQuickItem(parent)
    , m_asynchronousIncubator(this, QQmlIncubator::Asynchronous)
    , m_synchronousIncubator(this, QQmlIncubator::AsynchronousIfNested)
    , m_properties(QJSValue::UndefinedValue)
{
}

AnimatedLoader::~AnimatedLoader()
{
    m_asynchronousIncubator.clear();
    m_synchronousIncubator.clear();
}

void AnimatedLoader::setSource(const QJSValue &source)
{
    if (m_source.strictlyEquals(source))
        return;
    const bool wasTransitioning = m_transitioning;
    m_transitioning = isComponentComplete();
    m_transition.clear();
    m_properties = QJSValue(QJSValue::UndefinedValue);
    m_source = source;
    queueLoad();
    emit sourceChanged();
    if (!wasTransitioning && m_transitioning)
        emit transitioningChanged();
}

// Also loads again when the source is the same.
void AnimatedLoader::load(const QJSValue &source, const QString &transition, const QJSValue &properties)
{
    const bool wasTransitioning = m_transitioning;
    m_transition = transition;
    m_properties = properties;
    queueLoad();
    if (!m_source.strictlyEquals(source)) {
        m_transitioning = m_active;
        m_source = source;
        emit sourceChanged();
    } else if (!m_source.isUndefined()) {
        m_transitioning = m_active;
    }
    if (!wasTransitioning && m_transitioning)
        emit transitioningChanged();
}

void AnimatedLoader::setActive(bool active)
{
    if (m_active != active) {
        m_active = active;
        queueLoad();
        emit activeChanged();
    }
}

void AnimatedLoader::setAsynchronous(bool asynchronous)
{
    m_asynchronousExplicit = true;
    updateAsynchronous(asynchronous);
}

void AnimatedLoader::resetAsynchronous()
{
    m_asynchronousExplicit = false;
    updateAsynchronous(isComponentComplete());
}

void AnimatedLoader::updateAsynchronous(bool asynchronous)
{
    if (m_asynchronous != asynchronous) {
        // What is waiting still loads the old way.
        if (asynchronous && isComponentComplete())
            updatePolish();
        m_asynchronous = asynchronous;
        emit asynchronousChanged();
    }
}

void AnimatedLoader::setTransitionEnabled(bool enabled)
{
    m_transitionEnabledExplicit = true;
    updateTransitionEnabled(enabled);
}

void AnimatedLoader::resetTransitionEnabled()
{
    m_transitionEnabledExplicit = false;
    updateTransitionEnabled(isVisible());
}

void AnimatedLoader::updateTransitionEnabled(bool enabled)
{
    if (m_transitionEnabled != enabled) {
        m_transitionEnabled = enabled;
        emit transitionEnabledChanged();
        if (m_animating && !m_transitionEnabled)
            emit completeAnimation();
    }
}

void AnimatedLoader::setAnimating(bool animating)
{
    if (m_animating != animating) {
        m_animating = animating;
        emit animatingChanged();
        if (!m_animating)
            finishTransition();
    }
}

void AnimatedLoader::finishTransition()
{
    const bool wasTransitioning = m_transitioning;
    m_transitioning = m_loadQueued;
    if (m_replacedItem) {
        discard(m_replacedItem);
        m_replacedItem.clear();
        emit replacedItemChanged();
    }
    if (wasTransitioning && !m_transitioning) {
        emit transitioningChanged();
        emit transitionComplete();
    }
}

void AnimatedLoader::discard(QQuickItem *item)
{
    QQuickItemPrivate::get(item)->setCulled(true);
    item->deleteLater();
}

void AnimatedLoader::componentComplete()
{
    emit aboutToComplete();
    updatePolish();
    QQuickItem::componentComplete();
}

void AnimatedLoader::itemChange(ItemChange change, const ItemChangeData &data)
{
    if (change == ItemVisibleHasChanged && data.boolValue)
        updatePolish();
    QQuickItem::itemChange(change, data);
    if (change == ItemVisibleHasChanged && !m_transitionEnabledExplicit)
        updateTransitionEnabled(data.boolValue);
}

void AnimatedLoader::queueLoad()
{
    if (!m_loadQueued && isComponentComplete()) {
        polish();
        // Nothing gets polished without a visible window
        if (!window() || !window()->isVisible())
            QTimer::singleShot(0, this, &AnimatedLoader::updatePolish);
    }
    m_loadQueued = true;
}

void AnimatedLoader::updatePolish()
{
    if (!m_loadQueued)
        return;

    m_asynchronousIncubator.clear();
    m_synchronousIncubator.clear();
    if (m_loadingItem) {
        m_loadingItem->setLoader(nullptr);
        m_loadingItem->item()->deleteLater();
        m_loadingItem.clear();
    }
    if (m_component)
        disconnect(m_component, &QQmlComponent::statusChanged, this, &AnimatedLoader::componentStatusChanged);
    if (m_ownedComponent)
        m_ownedComponent.take()->deleteLater();
    m_component.clear();
    m_loadQueued = false;

    if (m_active && !m_source.isUndefined()) {
        m_component = qobject_cast<QQmlComponent *>(m_source.toQObject());
        if (QQmlContext *context = m_component ? nullptr : qmlContext(this)) {
            const QString path = m_source.toString();
            const QUrl url = path.isEmpty() ? QUrl() : context->resolvedUrl(QUrl(path));
            if (!url.isEmpty()) {
                m_ownedComponent.reset(new QQmlComponent(context->engine(), url,
                        m_asynchronous ? QQmlComponent::Asynchronous : QQmlComponent::PreferSynchronous));
                m_component = m_ownedComponent.data();
            }
        }
    }

    const Status oldStatus = m_status;
    // The first item just appears.
    m_animateReplace = isComponentComplete();
    if (m_component) {
        loadComponent();
    } else {
        m_status = Null;
        unload();
    }
    if (m_asynchronous || m_status != Loading)
        m_animateReplace = true;
    if (m_status != Ready && m_status != oldStatus)
        emit statusChanged();
}

void AnimatedLoader::loadComponent()
{
    switch (m_component->status()) {
    case QQmlComponent::Null:
    case QQmlComponent::Error:
        qmlInfo(this) << m_component->errors();
        m_status = Error;
        emit error(m_component->errorString());
        // The error handler may have set another source.
        updatePolish();
        if (m_status == Error)
            unload();
        break;
    case QQmlComponent::Loading:
        m_status = Loading;
        connect(m_component, &QQmlComponent::statusChanged, this, &AnimatedLoader::componentStatusChanged);
        break;
    case QQmlComponent::Ready: {
        m_status = Loading;
        QQmlContext *context = qmlContext(this);
        QQmlContext *creationContext = m_component->creationContext();
        m_component->create(m_asynchronous ? m_asynchronousIncubator : m_synchronousIncubator,
                            creationContext ? creationContext : context, context);
        break;
    }
    }
}

void AnimatedLoader::unload()
{
    m_transition.clear();
    m_properties = QJSValue(QJSValue::UndefinedValue);
    if (m_item)
        replaceItem(nullptr);
}

void AnimatedLoader::componentStatusChanged(QQmlComponent::Status status)
{
    if (status == QQmlComponent::Ready || status == QQmlComponent::Error) {
        disconnect(m_component, &QQmlComponent::statusChanged, this, &AnimatedLoader::componentStatusChanged);
        loadComponent();
        if (m_status == Error)
            emit statusChanged();
    }
}

void AnimatedLoader::setInitialState(QObject *object)
{
    QQmlEngine::setObjectOwnership(object, QQmlEngine::CppOwnership);
    if (auto *item = qobject_cast<QQuickItem *>(object)) {
        // Not drawn until it is ready
        QQuickItemPrivate::get(item)->setCulled(true);
        item->setParent(this);
        item->setParentItem(this);
        if (auto *attached = qobject_cast<AnimatedLoaderAttached *>(
                    qmlAttachedPropertiesObject<AnimatedLoader>(item, true))) {
            attached->setAsynchronous(m_asynchronous);
        }
        if (m_properties.isObject())
            PropertyAssigner::assignProperties(qmlEngine(object), object, m_properties);
        emit initializeItem(item);
    } else {
        qmlInfo(this) << "Object is not an Item";
    }
    // Only the first one holds everything up
    if (!m_asynchronousExplicit && !m_asynchronous) {
        m_asynchronous = true;
        emit asynchronousChanged();
    }
}

void AnimatedLoader::incubatorStatusChanged(QQmlIncubator *incubator, QQmlIncubator::Status status)
{
    if (status == QQmlIncubator::Error) {
        const QList<QQmlError> errors = incubator->errors();
        qmlInfo(this) << errors;
        QStringList messages;
        for (const QQmlError &error : errors)
            messages.append(error.toString());
        fail(messages.join(QLatin1Char('\n')));
    } else if (status == QQmlIncubator::Ready) {
        QObject *object = incubator->object();
        incubator->clear();
        auto *item = qobject_cast<QQuickItem *>(object);
        if (!item) {
            delete object;
            fail(QStringLiteral("The source object is not an Item"));
            return;
        }
        // An item can tell that it isn't ready itself yet.
        auto *attached = qobject_cast<AnimatedLoaderAttached *>(
                    qmlAttachedPropertiesObject<AnimatedLoader>(item, false));
        if (attached && attached->status() == Loading) {
            attached->setLoader(this);
            m_loadingItem = attached;
        } else if (attached && attached->status() != Ready) {
            const QString errorString = attached->errorString();
            item->deleteLater();
            fail(errorString);
        } else {
            showItem(item);
        }
    }
}

void AnimatedLoader::attachedStatusChanged(AnimatedLoaderAttached *attached)
{
    if (attached != m_loadingItem) {
        attached->setLoader(nullptr);
        attached->item()->deleteLater();
    } else if (attached->status() == Ready) {
        m_loadingItem.clear();
        attached->setLoader(nullptr);
        showItem(attached->item());
    } else if (attached->status() == Error) {
        m_loadingItem.clear();
        attached->setLoader(nullptr);
        attached->item()->deleteLater();
        fail(attached->errorString());
    }
}

void AnimatedLoader::showItem(QQuickItem *item)
{
    m_status = Ready;
    QQuickItemPrivate::get(item)->setCulled(false);
    replaceItem(item);
    m_animateReplace = true;
    emit statusChanged();
    emit loaded();
}

void AnimatedLoader::fail(const QString &errorString)
{
    m_status = Error;
    emit error(errorString);
    updatePolish();
    if (m_status == Error) {
        if (m_item)
            replaceItem(nullptr);
        m_animateReplace = true;
        emit statusChanged();
    }
}

void AnimatedLoader::replaceItem(QQuickItem *item)
{
    if (m_animateReplace && m_transitionEnabled) {
        // One that is still fading out goes at once.
        if (m_replacedItem)
            discard(m_replacedItem);
        m_replacedItem = m_item;
        m_item = item;
        emit itemChanged();
        emit replacedItemChanged();
        emit animate(std::exchange(m_transition, QString()));
        if (!m_animating)
            finishTransition();
    } else {
        const bool wasTransitioning = m_transitioning;
        m_transitioning = m_loadQueued;
        if (m_item)
            discard(m_item);
        m_item = item;
        emit itemChanged();
        if (wasTransitioning && !m_transitioning) {
            emit transitioningChanged();
            emit transitionComplete();
        }
    }
}

AnimatedLoaderAttached *AnimatedLoader::qmlAttachedProperties(QObject *object)
{
    return new AnimatedLoaderAttached(object);
}

void AnimatedLoader::Incubator::setInitialState(QObject *object)
{
    m_loader->setInitialState(object);
}

void AnimatedLoader::Incubator::statusChanged(Status status)
{
    m_loader->incubatorStatusChanged(this, status);
}

void AnimatedLoaderAttached::setStatus(AnimatedLoader::Status status)
{
    if (m_status != status) {
        m_status = status;
        if (m_loader)
            m_loader->attachedStatusChanged(this);
        emit statusChanged();
    }
}

void AnimatedLoaderAttached::setErrorString(const QString &error)
{
    if (m_errorString != error) {
        m_errorString = error;
        emit errorStringChanged();
    }
}

void AnimatedLoaderAttached::setAsynchronous(bool asynchronous)
{
    if (m_asynchronous != asynchronous) {
        m_asynchronous = asynchronous;
        emit asynchronousChanged();
    }
}

#include "animatedloader.moc"
