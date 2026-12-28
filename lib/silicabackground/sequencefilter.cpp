// SPDX-License-Identifier: LGPL-2.1-only

#include "sequencefilter.h"
#include "sequencefilter_p.h"


namespace Sailfish { namespace Silica { namespace Background {

void SequenceFilterPrivate::compile(FilterProgram *program) const
{
    for (const AbstractFilter *filter : filters) {
        compileEnabled(filter, program);
    }
}

void SequenceFilterPrivate::setFilters(const QVector<AbstractFilter *> &newFilters)
{
    Q_Q(SequenceFilter);
    if (filters == newFilters) {
        return;
    }

    for (AbstractFilter *filter : qAsConst(filters)) {
        if (filter) {
            QObject::disconnect(filter, nullptr, q, nullptr);
        }
    }
    filters = newFilters;
    for (AbstractFilter *filter : qAsConst(filters)) {
        if (filter) {
            QObject::connect(filter, &AbstractFilter::filterChanged, q, &AbstractFilter::filterChanged, Qt::UniqueConnection);
            QObject::connect(filter, &QObject::destroyed, q, [this, filter] {
                QVector<AbstractFilter *> remaining = filters;
                remaining.removeAll(filter);
                if (remaining != filters) {
                    filters = remaining;
                    emit q_func()->filtersChanged();
                    emit q_func()->filterChanged();
                }
            });
        }
    }
    emit q->filtersChanged();
    emit q->filterChanged();
}

void SequenceFilterPrivate::append(QQmlListProperty<AbstractFilter> *property, AbstractFilter *filter)
{
    SequenceFilterPrivate * const d = static_cast<SequenceFilterPrivate *>(property->data);
    d->setFilters(QVector<AbstractFilter *>(d->filters) << filter);
}

int SequenceFilterPrivate::count(QQmlListProperty<AbstractFilter> *property)
{
    return static_cast<SequenceFilterPrivate *>(property->data)->filters.count();
}

AbstractFilter *SequenceFilterPrivate::at(QQmlListProperty<AbstractFilter> *property, int index)
{
    return static_cast<SequenceFilterPrivate *>(property->data)->filters.value(index);
}

void SequenceFilterPrivate::clear(QQmlListProperty<AbstractFilter> *property)
{
    static_cast<SequenceFilterPrivate *>(property->data)->setFilters(QVector<AbstractFilter *>());
}

SequenceFilter::SequenceFilter(QObject *parent)
    : AbstractFilter(*new SequenceFilterPrivate, parent)
{
}

SequenceFilter::SequenceFilter(SequenceFilterPrivate &dd, QObject *parent)
    : AbstractFilter(dd, parent)
{
}

SequenceFilter::~SequenceFilter()
{
    // The children may outlive this, or be destroyed as its QObject children after d is gone.
    Q_D(SequenceFilter);
    for (AbstractFilter *filter : qAsConst(d->filters)) {
        if (filter) {
            disconnect(filter, nullptr, this, nullptr);
        }
    }
}

QVector<AbstractFilter *> SequenceFilter::filters() const
{
    Q_D(const SequenceFilter);
    return d->filters;
}

void SequenceFilter::setFilters(const QVector<AbstractFilter *> &filters)
{
    Q_D(SequenceFilter);
    d->setFilters(filters);
}

QQmlListProperty<AbstractFilter> SequenceFilter::filterList()
{
    Q_D(SequenceFilter);
    return QQmlListProperty<AbstractFilter>(this, d, &SequenceFilterPrivate::append, &SequenceFilterPrivate::count,
                                            &SequenceFilterPrivate::at, &SequenceFilterPrivate::clear);
}

}}}
