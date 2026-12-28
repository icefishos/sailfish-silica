// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativevariantinterpolator.h"

#include <private/qvariantanimation_p.h>

DeclarativeVariantInterpolator::DeclarativeVariantInterpolator(QObject *parent)
    : QObject(parent)
{
}

void DeclarativeVariantInterpolator::setFrom(const QVariant &from)
{
    if (m_from != from) {
        m_from = from;
        emit fromChanged();
        updateValue();
    }
}

void DeclarativeVariantInterpolator::setTo(const QVariant &to)
{
    if (m_to != to) {
        m_to = to;
        emit toChanged();
        updateValue();
    }
}

void DeclarativeVariantInterpolator::setProgress(qreal progress)
{
    if (m_progress != progress) {
        m_progress = progress;
        emit progressChanged();
        updateValue();
    }
}

// Both ends need the same type, and one that animations can handle.
void DeclarativeVariantInterpolator::updateValue()
{
    QVariant value;
    if (m_from.isValid() && m_from.userType() == m_to.userType()) {
        if (auto interpolate = QVariantAnimationPrivate::getInterpolator(m_from.userType()))
            value = interpolate(m_from.constData(), m_to.constData(), m_progress);
    }
    if (m_value != value) {
        m_value = value;
        emit valueChanged();
    }
}
