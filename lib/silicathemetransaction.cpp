// SPDX-License-Identifier: LGPL-2.1-only

#include "silicathemetransaction.h"
#include "silicatheme_p.h"

namespace Silica
{

ThemeTransaction::ThemeTransaction(QObject *parent)
    : QObject(parent)
{
    connect(ThemePrivate::instance(), &ThemePrivate::ambienceAboutToChange,
            this, &ThemeTransaction::ambienceAboutToChange);
}

ThemeTransaction::~ThemeTransaction()
{
    if (m_deferAmbience)
        ThemePrivate::instance()->releaseUpdates();
}

bool ThemeTransaction::deferAmbience() const
{
    return m_deferAmbience;
}

void ThemeTransaction::setDeferAmbience(bool defer)
{
    if (m_deferAmbience != defer) {
        m_deferAmbience = defer;
        emit deferAmbienceChanged();
        if (defer)
            ThemePrivate::instance()->deferUpdates();
        else
            ThemePrivate::instance()->releaseUpdates();
    }
}

} // namespace Silica
