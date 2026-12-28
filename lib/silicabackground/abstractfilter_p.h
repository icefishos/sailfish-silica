// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_BACKGROUND_ABSTRACTFILTER_P_H
#define SAILFISH_SILICA_BACKGROUND_ABSTRACTFILTER_P_H

#include "abstractfilter.h"
#include "filterprogram_p.h"

namespace Sailfish { namespace Silica { namespace Background {

class AbstractFilterPrivate
{
public:
    Q_DECLARE_PUBLIC(AbstractFilter)

    virtual ~AbstractFilterPrivate() = default;

    // Adds the steps of an enabled filter.
    virtual void compile(FilterProgram *program) const = 0;

    static void compileEnabled(const AbstractFilter *filter, FilterProgram *program);
    FilterProgramPointer currentProgram();
    FilterTask *prepare(Task *task);

    AbstractFilter *q_ptr = nullptr;
    FilterProgramPointer program;   // null after a change
    bool enabled = true;
};

}}}

#endif // SAILFISH_SILICA_BACKGROUND_ABSTRACTFILTER_P_H
