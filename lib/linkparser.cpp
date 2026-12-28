// SPDX-License-Identifier: LGPL-2.1-only

#include "linkparser.h"

#include <QRegularExpression>
#include <QSet>
#include <QUrl>

namespace Silica {

namespace {

#define DOMAIN_LABEL "[A-Za-z\\d](?:[A-Za-z\\d-]*[A-Za-z\\d])?"
#define HOST "(?:" DOMAIN_LABEL "\\.)+" DOMAIN_LABEL
#define MAILBOX "[A-Za-z\\d!#$%&'*+/=?^_`{|}~-]+"

const QSet<QString> &topLevelDomains()
{
    static const QSet<QString> domains = [] {
        QSet<QString> set;
        for (const QString &name : QString::fromLatin1(
#include "topleveldomains.inc"
                 ).split(QLatin1Char(' ')))
            set.insert(name);
        return set;
    }();
    return domains;
}

QString link(const QString &href, const QString &label)
{
    return QLatin1String("<a href=\"") + href + QLatin1String("\">") + label.toHtmlEscaped() + QLatin1String("</a>");
}

QString webLink(const QString &text, const QString &scheme, bool shorten)
{
    const QUrl url(scheme.isEmpty() ? QLatin1String("http://") + text : text);
    QString label = text;
    if (shorten) {
        label = url.authority();
        if (label.startsWith(QLatin1String("www.")))
            label = label.mid(4);
        QString rest;
        if (url.path(QUrl::FullyDecoded).length() > 1)
            rest += url.path(QUrl::FullyDecoded);
        if (!url.query().isEmpty())
            rest += QLatin1Char('?') + url.query();
        if (!url.fragment().isEmpty())
            rest += QLatin1Char('#') + url.fragment();
        if (rest.length() > 20)
            rest = rest.left(19) + QChar(0x2026);
        label += rest;
        if (scheme.toLower() != QLatin1String("http://"))
            label.prepend(scheme);
    }
    return link(QString::fromLatin1(url.toEncoded()), label);
}

bool isAddress(const QRegularExpressionMatch &match)
{
    static const QRegularExpression notNumeric(QStringLiteral("[^\\d\\.]"));
    const QString host = match.captured(5);
    const bool bare = match.captured(3).isEmpty();
    if (bare && (!host.contains(notNumeric) || !match.captured(4).isEmpty()))
        return false;
    const int dot = host.lastIndexOf(QLatin1Char('.'));
    if (dot >= 0 && topLevelDomains().contains(host.mid(dot + 1).toLower()))
        return true;
    return !bare && !host.contains(notNumeric);
}

// Moves brackets without a partner and one punctuation mark from the ends of text to before and after.
void trim(QString &text, QString &before, QString &after)
{
    for (const char *pair = "()[]{}<>"; *pair && !text.isEmpty(); pair += 2) {
        const QLatin1Char open(pair[0]), close(pair[1]);
        const int balance = text.count(open) - text.count(close);
        if (balance < 0 && text.endsWith(close)) {
            text.chop(1);
            after.prepend(close);
        } else if (balance > 0 && text.startsWith(open)) {
            text.remove(0, 1);
            before.append(open);
        }
    }
    if (!text.isEmpty() && QLatin1String(".,;'").contains(text.at(text.length() - 1))) {
        after.prepend(text.at(text.length() - 1));
        text.chop(1);
    }
}

}

QString encodeTextLinks(const QString &text, bool shortenUrl)
{
    static const QRegularExpression web(QString::fromUtf8(
            "((?:^|[\\s]+)[\"']?)(((?:http|https)://|mailto:)?((?:[^: \\t]+:)?[^ \\t@]+@)?(localhost|" HOST ")"
            "(?::\\d+)?(?:[/?#][a-zA-Z0-9\\x{a1}-\\x{1fff}\\x{200c}-\\x{d7ff}\\x{f900}-\\x{fdcf}\\x{fdf0}-\\x{fff8}"
            "\\.\\!\\#\\$\\%\\'\\*\\+\\-\\/\\=\\?\\^\\_\\`\\{\\|\\}\\~\\&\\(\\)\\,\\;\\:\\@]*)?)"));
    static const QRegularExpression email(QStringLiteral(
            "((?:^|[\\s]+)[\"'<]?)(" MAILBOX "(?:\\." MAILBOX ")*@(?:localhost|" HOST "))\\b"));
    static const QRegularExpression phone(QStringLiteral(
            "((?:^|[\\s]+)[\"']?)((?:\\+ ?)?(?:\\d ?)?(?:\\( ?\\d+ ?\\)[ -]?)?(?:\\d{1,14})"
            "(?:[ -]?[\\d#\\*]{1,10}){0,4}(?:[ -]?\\(?[,xpwXPW]\\d{1,4}\\)?)?)\\b"));
    static const QRegularExpression notDigit(QStringLiteral("[^0-9]"));

    enum { Email, Web, Phone, Count };  // of matches at the same place, the first type wins
    QRegularExpressionMatchIterator matches[Count] = {
        email.globalMatch(text), web.globalMatch(text), phone.globalMatch(text)
    };

    QString result;
    int position = 0;
    for (;;) {
        int type = -1;
        for (int i = 0; i < Count; ++i) {
            while (matches[i].hasNext() && matches[i].peekNext().capturedStart() < position)
                matches[i].next();
            if (matches[i].hasNext() && (type < 0
                    || matches[i].peekNext().capturedStart(2) < matches[type].peekNext().capturedStart(2)))
                type = i;
        }
        if (type < 0)
            break;

        const QRegularExpressionMatch match = matches[type].next();
        QString before = match.captured(1);
        QString address = match.captured(2);
        QString after;
        QString encoded;
        if (type == Email) {
            encoded = link(QLatin1String("mailto:") + address, address);
        } else if (type == Phone) {
            if (QString(address).remove(notDigit).length() <= 3)
                continue;
            encoded = link(QLatin1String("tel:") + address, address);
        } else {
            if (!isAddress(match))
                continue;
            trim(address, before, after);
            encoded = webLink(address, match.captured(3), shortenUrl);
        }
        result += text.mid(position, match.capturedStart() - position).toHtmlEscaped()
                + before.toHtmlEscaped() + encoded + after.toHtmlEscaped();
        position = match.capturedEnd();
    }
    return result + text.mid(position).toHtmlEscaped();
}

LinkParser::LinkParser(QObject *parent)
    : QObject(parent)
{
}

void LinkParser::setText(const QString &text)
{
    if (m_text == text)
        return;
    m_text = text;
    emit textChanged();
    parse();
}

void LinkParser::setShortenUrl(bool shorten)
{
    if (m_shortenUrl == shorten)
        return;
    m_shortenUrl = shorten;
    emit shortenUrlChanged();
    parse();
}

void LinkParser::parse()
{
    const QString linked = encodeTextLinks(m_text, m_shortenUrl);
    if (m_linkedText == linked)
        return;
    m_linkedText = linked;
    emit linkedTextChanged();
}

}
