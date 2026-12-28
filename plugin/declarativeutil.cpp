// SPDX-License-Identifier: LGPL-2.1-only

#include "declarativeutil.h"
#include <QDate>
#include <QMetaObject>

#include "logging.h"

DeclarativeUtil *DeclarativeUtil::g_instance = nullptr;

DeclarativeUtil::DeclarativeUtil(QObject *parent)
    : QObject(parent)
{
}

// The numbers of the week with this date and of those after it
QVariantList DeclarativeUtil::weekNumberList(int year, int month, int day, int amount)
{
    QVariantList result;
    const QDate date(year, month, day);
    for (int i = 0; i < amount; ++i)
        result.append(date.addDays(i * 7).weekNumber());
    return result;
}

void DeclarativeUtil::asyncInvoke(const QJSValue &callable)
{
    if (!callable.isCallable()) {
        qCWarning(lcSilicaCoreLog) << Q_FUNC_INFO << "Invalid argument - must be callable";
        return;
    }
    QMetaObject::invokeMethod(this, [callable]() {
        QJSValue(callable).call();
    }, Qt::QueuedConnection);
}

bool DeclarativeUtil::instanceOf(QObject *object, const QString &className)
{
    return object && object->inherits(className.toUtf8().constData());
}

DeclarativeUtil *DeclarativeUtil::instance()
{
    if (!g_instance) {
        g_instance = new DeclarativeUtil();
    }
    return g_instance;
}
