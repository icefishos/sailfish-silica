// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativeformatter.h"
#include "logging.h"

#include <MDConfItem>

#include <QChar>
#include <QLocale>
#include <QTranslator>

namespace {

const char *const weekdays[] = {
    "monday", "tuesday", "wednesday", "thursday", "friday", "saturday", "sunday"
};

const char *const months[] = {
    "january", "february", "march", "april", "may", "june",
    "july", "august", "september", "october", "november", "december"
};

// Null when the catalogue has no such text.
QString translated(const QByteArray &id)
{
    const QString text = qtTrId(id);
    return text == QLatin1String(id) ? QString() : text;
}

QString capitalized(QString text)
{
    if (!text.isEmpty())
        text[0] = text.at(0).toUpper();
    return text;
}

QString weekdayName(const QDate &date)
{
    const int day = date.dayOfWeek();
    const QString name = translated(QByteArray("sailfishsilica-weekday_") + weekdays[day - 1] + "_standalone");
    return name.isNull() ? QLocale().dayName(day) : name;
}

QString capitalizedWeekdayName(const QDate &date)
{
    const int day = date.dayOfWeek();
    const QString name = translated(QByteArray("sailfishsilica-weekday_") + weekdays[day - 1]
                                    + "_standalone_capitalized");
    return name.isNull() ? capitalized(QLocale().dayName(day)) : name;
}

QString monthName(const QDate &date, const char *variant, QLocale::FormatType format)
{
    const QString name = translated(QByteArray("sailfishsilica-monthname_") + months[date.month() - 1]
                                    + "_standalone" + variant);
    return name.isNull() ? QLocale().monthName(date.month(), format) : name;
}

// "cccc" stands for the name of the weekday on its own, which Qt's patterns lack.
QString formatPattern(const QDate &date, const QString &pattern)
{
    return QLocale().toString(date, pattern).replace(QLatin1String("cccc"), weekdayName(date));
}

QString dateFull(const QDate &date)
{
    const QString pattern = translated("sailfishsilica-date_format_full");
    return pattern.isNull() ? QLocale().toString(date, QLocale::LongFormat) : formatPattern(date, pattern);
}

QString dateFullWithoutYear(const QDate &date)
{
    //: Date pattern with the weekday, day and month. "cccc" is the standalone name of the weekday.
    //% "cccc, d MMMM"
    return formatPattern(date, qtTrId("sailfishsilica-date_format_full_without_year"));
}

QString dateMedium(const QDate &date)
{
    //: Date pattern with a short month name
    //% "d MMM yyyy"
    return QLocale().toString(date, qtTrId("sailfishsilica-date_format_medium"));
}

QString dateMediumWithoutYear(const QDate &date)
{
    const QLocale locale;
    //: Day and month. %1 is the day, %2 the number of the month and %3 its short name: use one of the two.
    //% "%1 %3"
    const QString format = qtTrId("sailfishsilica-formatShortDate");
    const QString day = locale.toString(date, QStringLiteral("d"));
    return format.contains(QLatin1String("%2"))
            ? format.arg(day, locale.toString(date, QStringLiteral("M")))
            : format.arg(day).arg(locale.toString(date, QStringLiteral("MMM")));
}

QString timeShort(const QTime &time, bool twentyFourHours)
{
    const QString pattern = translated(twentyFourHours ? "sailfishsilica-time_format_short_24h"
                                                       : "sailfishsilica-time_format_short_12h");
    return pattern.isNull() ? QLocale().toString(time, QLocale::ShortFormat)
                            : QLocale().toString(time, pattern);
}

QString timeValue(const QTime &time, bool twentyFourHours)
{
    QString pattern = translated(twentyFourHours ? "sailfishsilica-time_value_twentyfour_hours"
                                                 : "sailfishsilica-time_value_twelve_hours");
    if (pattern.isNull())
        pattern = twentyFourHours ? QStringLiteral("HH:mm") : QStringLiteral("h:mm AP");
    return QLocale().toString(time, pattern);
}

QString timepoint(const QString &time, const QString &day)
{
    //: A point in time: %1 is the time, %2 the date or the day
    //% "%1, %2"
    return qtTrId("sailfishsilica-formatTimepoint").arg(time, day);
}

QString yesterday()
{
    //% "Yesterday"
    return qtTrId("sailfishsilica-yesterday");
}

// Started months count as full ones.
int monthsBetween(QDate from, const QDate &to)
{
    int count = 0;
    const int years = to.year() - from.year();
    if (years > 1) {
        from = from.addYears(years - 1);
        count = 12 * (years - 1);
    }
    while (from < to) {
        from = from.addMonths(1);
        ++count;
    }
    return count;
}

QString timeElapsed(const QDateTime &dateTime, bool brief)
{
    const QDateTime now = QDateTime::currentDateTime();
    const qint64 minutes = dateTime.secsTo(now) / 60;
    const bool future = minutes < 0;
    const int distance = int(qMin<qint64>(qAbs(minutes), 1440));

    if (distance == 0) {
        //% "Just now"
        return qtTrId("sailfishsilica-now");
    }

    QByteArray id;
    int count;
    if (distance < 60) {
        id = "minutes";
        count = distance;
    } else if (distance < 1440) {
        id = "hours";
        count = distance / 60;
    } else {
        id = "days";
        count = int(qAbs(dateTime.date().daysTo(now.date())));
        if (count > 27) {
            id = "months";
            count = future ? monthsBetween(now.date(), dateTime.date())
                           : monthsBetween(dateTime.date(), now.date());
        }
    }

    id.prepend("sailfishsilica-");
    if (future)
        id.append("-future");
    if (brief)
        id.append("-short");
    return qtTrId(id, count);
}

}

DeclarativeFormatter::DeclarativeFormatter(QObject *parent)
    : QObject(parent)
    , m_timeFormat(new MDConfItem(QStringLiteral("/sailfish/i18n/lc_timeformat24h"), this))
{
}

QString DeclarativeFormatter::listSeparator() const
{
    switch (QLocale().script()) {
    case QLocale::SimplifiedHanScript:
    case QLocale::TraditionalHanScript:
        return QString(QChar(0x3001));
    case QLocale::ArabicScript:
        return QString(QChar(0x060c)) + QLatin1Char(' ');
    default:
        return QStringLiteral(", ");
    }
}

bool DeclarativeFormatter::isTwentyFourHours() const
{
    return m_timeFormat->value(QStringLiteral("24")).toString() == QLatin1String("24");
}

QString DeclarativeFormatter::formatDate(const QDateTime &dateTime, FormatType formatType)
{
    if (!dateTime.isValid())
        return QString();

    const QDate date = dateTime.date();
    const QTime time = dateTime.time();

    switch (formatType) {
    case Timepoint:
        return timepoint(timeShort(time, isTwentyFourHours()), QLocale().toString(date, QLocale::ShortFormat));
    case TimepointRelativeCurrentDay:
        qWarning("Formatter.TimepointRelativeCurrentDay is deprecated (27.1.2022), use TimepointRelative instead.");
        Q_FALLTHROUGH();
    case TimepointRelative:
    case TimepointSectionRelative:
    case TimepointSectionHistorical:
        return formatRelativeDate(dateTime, formatType);
    case TimepointRelativeCurrentDayDetailed:
        qWarning("Formatter.TimepointRelativeCurrentDayDetailed is deprecated (27.1.2022)");
        return formatRelativeDate(dateTime, formatType);
    case WeekdayNameStandalone:
        return weekdayName(date);
    case DurationElapsed:
    case TimeElapsed:
        return timeElapsed(dateTime, false);
    case DurationElapsedShort:
    case TimeElapsedShort:
        return timeElapsed(dateTime, true);
    case TimeValueTwelveHours:
        return timeValue(time, false);
    case TimeValueTwentyFourHours:
        return timeValue(time, true);
    case TimeValue:
        return timeValue(time, isTwentyFourHours());
    case DateFull:
        return dateFull(date);
    case DateLong:
        //: Date pattern with the full month name
        //% "d MMMM yyyy"
        return formatPattern(date, qtTrId("sailfishsilica-date_format_long"));
    case MonthNameStandalone:
        return monthName(date, "", QLocale::LongFormat);
    case MonthNameStandaloneShort:
        return monthName(date, "_short", QLocale::ShortFormat);
    case DateMedium:
        return dateMedium(date);
    case DateMediumWithoutYear:
        return dateMediumWithoutYear(date);
    case DateFullWithoutYear:
        return dateFullWithoutYear(date);
    }
    return QString();
}

QString DeclarativeFormatter::formatRelativeDate(const QDateTime &dateTime, FormatType formatType)
{
    const QDate date = dateTime.date();
    const qint64 age = date.daysTo(QDate::currentDate());
    const bool section = formatType == TimepointSectionRelative || formatType == TimepointSectionHistorical;

    if (age == 0)
        return section ? QString() : timeShort(dateTime.time(), isTwentyFourHours());

    // Every day to come goes by its weekday, however far it is.
    if (age < 7) {
        const QString day = age == 1 ? yesterday() : capitalizedWeekdayName(date);
        return formatType == TimepointRelativeCurrentDayDetailed
                ? timepoint(timeShort(dateTime.time(), isTwentyFourHours()), day) : day;
    }

    const bool lastYear = age >= 365;
    switch (formatType) {
    case TimepointSectionRelative:
        return capitalized(lastYear ? dateFull(date) : dateFullWithoutYear(date));
    case TimepointSectionHistorical:
        return lastYear ? QLocale().toString(date, QStringLiteral("yyyy"))
                        : capitalized(monthName(date, "_capitalized", QLocale::LongFormat));
    case TimepointRelativeCurrentDayDetailed:
        return lastYear ? QLocale().toString(date, QStringLiteral("yyyy")) : dateMediumWithoutYear(date);
    default:
        return lastYear ? dateMedium(date) : dateMediumWithoutYear(date);
    }
}

QString DeclarativeFormatter::formatArticle(ArticleType articleType)
{
    switch (articleType) {
    case AnteMeridiemIndicator:
        return QLocale().amText();
    case PostMeridiemIndicator:
        return QLocale().pmText();
    }
    return QString();
}

QString DeclarativeFormatter::formatDuration(int seconds, DurationType formatType)
{
    const int hours = seconds / 3600;
    const bool brief = formatType == DurationShort || (formatType == DurationAuto && hours == 0);

    QString pattern = translated(brief ? "sailfishsilica-duration_short_format"
                                       : "sailfishsilica-duration_long_format");
    if (pattern.isNull())
        pattern = brief ? QStringLiteral("m:ss") : QStringLiteral("h:mm:ss");

    // QTime stops at 24 hours, so the hours are filled in separately.
    int width = 0;
    if (pattern.contains(QLatin1String("hh"), Qt::CaseInsensitive)) {
        pattern.replace(QLatin1String("hh"), QLatin1String("%1"), Qt::CaseInsensitive);
        width = 2;
    } else {
        pattern.replace(QLatin1String("h"), QLatin1String("%1"), Qt::CaseInsensitive);
    }

    const QLocale locale;
    QString text = locale.toString(QTime(0, 0).addSecs(seconds % 3600), pattern);
    if (text.contains(QLatin1String("%1"))) {
        QString count = locale.toString(hours);
        while (count.length() < width)
            count.prepend(locale.zeroDigit());
        text.replace(QLatin1String("%1"), count);
    }
    return text;
}

QString DeclarativeFormatter::formatFileSize(qint64 bytes, int precision)
{
    if (bytes < 0)
        return QString::number(bytes);
    if (precision < 0)
        precision = 1;

    if (bytes < 100) {
        //% "%n B"
        return qtTrId("sailfishsilica-bytes", int(bytes));
    }

    // A unit ends where one decimal would round up to 100 kB, 1000 MB or 1000 GB.
    const char *id;
    double unit;
    if (bytes <= Q_INT64_C(102347)) {
        //% "%1 kB"
        id = QT_TRID_NOOP("sailfishsilica-kilobytes");
        unit = 1024.;
    } else if (bytes <= Q_INT64_C(1048523570)) {
        //% "%1 MB"
        id = QT_TRID_NOOP("sailfishsilica-megabytes");
        unit = 1024. * 1024.;
    } else if (bytes < Q_INT64_C(1073688136908)) {
        //% "%1 GB"
        id = QT_TRID_NOOP("sailfishsilica-gigabytes");
        unit = 1024. * 1024. * 1024.;
    } else {
        //% "%1 TB"
        id = QT_TRID_NOOP("sailfishsilica-terabytes");
        unit = 1024. * 1024. * 1024. * 1024.;
    }
    return qtTrId(id).arg(QLocale().toString(bytes / unit, 'f', precision));
}

QString DeclarativeFormatter::formatText(const QString &input, TextFormatType formatType)
{
    QString output;
    for (const QChar c : input) {
        const ushort u = c.unicode();
        const bool keep = formatType == PortableFilename
                ? (u >= 'a' && u <= 'z') || (u >= 'A' && u <= 'Z') || (u >= '0' && u <= '9') || u == '_' || u == '.'
                : u < 128;
        if (keep)
            output.append(c);
    }
    return output;
}

bool DeclarativeFormatter::_needsSpaceBetweenNames(const QString &first, const QString &second)
{
    if (first.isEmpty() || second.isEmpty())
        return false;
    return first.at(first.length() - 1).script() != QChar::Script_Han
            || second.at(0).script() != QChar::Script_Han;
}

QString DeclarativeFormatter::_joinNames(const QString &first, const QString &second)
{
    return _needsSpaceBetweenNames(first, second) ? first + QLatin1Char(' ') + second : first + second;
}

// Looks the text up in a catalogue of its own, not in the ones the application has installed.
QString DeclarativeFormatter::trId(const QString &id, const QString &catalog, int n, const QString &localeName)
{
    const QString directory = QStringLiteral("/usr/share/translations/");
    QTranslator translator;
    if (!translator.load(localeName.isEmpty() ? QLocale() : QLocale(localeName), catalog,
                         QStringLiteral("-"), directory)
            && !translator.load(catalog + QLatin1String("_eng_en"), directory)) {
        qCDebug(lcSilicaCoreLog) << "No translations for" << catalog << "in" << directory;
        return id;
    }

    QString text = translator.translate(nullptr, id.toUtf8(), nullptr, n);
    if (text.isEmpty())
        return id;
    if (n != -1) {
        text.replace(QLatin1String("%n"), QString::number(n));
        text.replace(QLatin1String("%Ln"), QLocale().toString(n));
    }
    return text;
}

Qt::LayoutDirection DeclarativeFormatter::textDirection(const QString &text)
{
    for (const QChar c : text) {
        switch (c.direction()) {
        case QChar::DirL:
            return Qt::LeftToRight;
        case QChar::DirR:
        case QChar::DirAL:
            return Qt::RightToLeft;
        default:
            break;
        }
    }
    return QLocale().textDirection();
}
