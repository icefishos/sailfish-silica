// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_LINKPARSER_H
#define SAILFISH_SILICA_LINKPARSER_H

#include "silicaglobal.h"

#include <QObject>

namespace Silica {

// Escapes text for HTML and turns web addresses, email addresses and phone numbers into links.
QString encodeTextLinks(const QString &text, bool shortenUrl);

class SAILFISH_SILICA_EXPORT LinkParser : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString text READ text WRITE setText NOTIFY textChanged)
    Q_PROPERTY(bool shortenUrl READ shortenUrl WRITE setShortenUrl NOTIFY shortenUrlChanged)
    Q_PROPERTY(QString linkedText READ linkedText NOTIFY linkedTextChanged)
    Q_PROPERTY(bool parsing READ isParsing NOTIFY parsingChanged)
public:
    explicit LinkParser(QObject *parent = nullptr);

    QString text() const { return m_text; }
    void setText(const QString &text);
    bool shortenUrl() const { return m_shortenUrl; }
    void setShortenUrl(bool shorten);
    QString linkedText() const { return m_linkedText; }
    // Jolla's parses in a thread; this one is done when the setter returns.
    bool isParsing() const { return false; }

Q_SIGNALS:
    void textChanged();
    void shortenUrlChanged();
    void linkedTextChanged();
    void parsingChanged();

private:
    void parse();

    QString m_text;
    QString m_linkedText;
    bool m_shortenUrl = false;
};

}

#endif
