// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_BACKGROUND_SEQUENCEFILTER_P_H
#define SAILFISH_SILICA_BACKGROUND_SEQUENCEFILTER_P_H

#include "abstractfilter_p.h"
#include "sequencefilter.h"

#include <QQmlListProperty>

namespace Sailfish { namespace Silica { namespace Background {

class SequenceFilterPrivate : public AbstractFilterPrivate
{
public:
    Q_DECLARE_PUBLIC(SequenceFilter)

    void compile(FilterProgram *program) const override;
    void setFilters(const QVector<AbstractFilter *> &newFilters);

    static void append(QQmlListProperty<AbstractFilter> *property, AbstractFilter *filter);
    static int count(QQmlListProperty<AbstractFilter> *property);
    static AbstractFilter *at(QQmlListProperty<AbstractFilter> *property, int index);
    static void clear(QQmlListProperty<AbstractFilter> *property);

    QVector<AbstractFilter *> filters;
};

}}}

#endif // SAILFISH_SILICA_BACKGROUND_SEQUENCEFILTER_P_H
