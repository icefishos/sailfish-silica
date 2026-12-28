// SPDX-License-Identifier: LGPL-2.1-only

#include "proxyvalidator.h"

ProxyValidator::ProxyValidator(QObject *parent)
    : QValidator(parent)
{
}

void ProxyValidator::setStrictValidation(bool strict)
{
    if (m_strictValidation != strict) {
        m_strictValidation = strict;
        emit strictValidationChanged();
    }
}

void ProxyValidator::setValidator(QValidator *validator)
{
    if (m_validator != validator) {
        m_validator = validator;
        emit validatorChanged();
    }
}

// Without strict validation wrong text can be entered, but isn't acceptable.
QValidator::State ProxyValidator::validate(QString &input, int &pos) const
{
    if (!m_validator)
        return Acceptable;

    // Keyboards add a space after a number.
    const bool number = qobject_cast<QIntValidator *>(m_validator) || qobject_cast<QDoubleValidator *>(m_validator);
    if (m_strictValidation && number && pos == input.size()) {
        input.remove(QLatin1Char(' '));
        pos = input.size();
    }

    QString text = input;
    int position = pos;
    const State state = m_validator->validate(text, position);
    if (state == Invalid && !m_strictValidation)
        return Intermediate;

    input = text;
    pos = position;
    return state;
}
