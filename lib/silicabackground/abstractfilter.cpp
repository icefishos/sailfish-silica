// SPDX-License-Identifier: LGPL-2.1-only

#include "abstractfilter.h"
#include "abstractfilter_p.h"

#include <QImage>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QQuickWindow>

namespace Sailfish { namespace Silica { namespace Background {

Task::~Task() = default;

namespace {

// Makes sure that there is a context, on an offscreen surface if need be.
class ContextGuard
{
public:
    ContextGuard()
    {
        if (!QOpenGLContext::currentContext()) {
            m_surface.reset(new QOffscreenSurface);
            m_surface->create();
            m_context.reset(new QOpenGLContext);
            if (m_context->create()) {
                m_context->makeCurrent(m_surface.data());
            }
        }
    }

    bool isValid() const { return QOpenGLContext::currentContext(); }

private:
    QScopedPointer<QOffscreenSurface> m_surface;
    QScopedPointer<QOpenGLContext> m_context;
};

QImage applyTask(Task *task, const QImage &source)
{
    QScopedPointer<Task> owner(task);
    if (!task || source.isNull()) {
        return source;
    }

    ContextGuard context;
    if (!context.isValid()) {
        return QImage();
    }

    const bool alpha = source.hasAlphaChannel();
    QImage input = source.convertToFormat(alpha ? QImage::Format_RGBA8888_Premultiplied : QImage::Format_RGBX8888);
    QImage output(task->targetSize(input.size()), input.format());
    TextureInfo sourceInfo(0, GL_RGBA, input.size());
    sourceInfo.pixelData = input.bits();
    TextureInfo targetInfo(0, GL_RGBA, output.size());
    targetInfo.pixelData = output.bits();
    task->execute(sourceInfo, targetInfo);
    return output.convertToFormat(alpha ? QImage::Format_ARGB32_Premultiplied : QImage::Format_RGB32);
}

bool applyTask(Task *task, const TextureInfo &source, const TextureInfo &target)
{
    QScopedPointer<Task> owner(task);
    if (task) {
        task->execute(source, target);
    }
    return task;
}

}

void AbstractFilterPrivate::compileEnabled(const AbstractFilter *filter, FilterProgram *program)
{
    if (filter && filter->isEnabled()) {
        filter->d_func()->compile(program);
    }
}

FilterProgramPointer AbstractFilterPrivate::currentProgram()
{
    if (!program) {
        program = new FilterProgram;
        compile(program.data());
    }
    return program;
}

// Returns the given task if it is up to date with the filter, or else a new one in its place.
FilterTask *AbstractFilterPrivate::prepare(Task *task)
{
    FilterTask * const current = static_cast<FilterTask *>(task);
    if (current && enabled && current->program() == currentProgram()) {
        return current;
    }
    delete current;
    return enabled ? new FilterTask(currentProgram()) : nullptr;
}

AbstractFilter::AbstractFilter(AbstractFilterPrivate &dd, QObject *parent)
    : QObject(parent)
    , d_ptr(&dd)
{
    d_ptr->q_ptr = this;
    connect(this, &AbstractFilter::filterChanged, this, [this] { d_ptr->program.reset(); });
}

AbstractFilter::~AbstractFilter() = default;

bool AbstractFilter::isEnabled() const
{
    Q_D(const AbstractFilter);
    return d->enabled;
}

void AbstractFilter::setEnabled(bool enabled)
{
    Q_D(AbstractFilter);
    if (d->enabled == enabled)
        return;
    d->enabled = enabled;
    emit enabledChanged();
    emit filterChanged();
}

QSize AbstractFilter::targetSize(const QSize &sourceSize) const
{
    // Of the filter itself, whether or not it is enabled.
    FilterProgram program;
    d_ptr->compile(&program);
    return program.targetSize(sourceSize);
}

bool AbstractFilter::isValid() const
{
    return isEnabled();
}

bool AbstractFilter::apply(const TextureInfo &source, const TextureInfo &target, QObject *properties, int propertyOffset, QQuickWindow *window)
{
    return applyTask(createTask(properties, propertyOffset, window), source, target);
}

bool AbstractFilter::apply(const TextureInfo &source, const TextureInfo &target, const QVariantMap &properties)
{
    return applyTask(updateTask(nullptr, properties), source, target);
}

QImage AbstractFilter::apply(const QImage &source, QObject *properties, int propertyOffset, QQuickWindow *window)
{
    return applyTask(createTask(properties, propertyOffset, window), source);
}

QImage AbstractFilter::apply(const QImage &source, const QVariantMap &properties)
{
    return applyTask(updateTask(nullptr, properties), source);
}

Task *AbstractFilter::updateTask(Task *task, QObject *properties, int propertyOffset, QQuickWindow *window, const QMetaMethod &update)
{
    FilterTask * const filterTask = d_ptr->prepare(task);
    if (filterTask) {
        filterTask->readProperties(properties, propertyOffset, window, update);
    }
    return filterTask;
}

Task *AbstractFilter::updateTask(Task *task, const QVariantMap &properties)
{
    FilterTask * const filterTask = d_ptr->prepare(task);
    if (filterTask) {
        filterTask->readProperties(properties);
    }
    return filterTask;
}

}}}
