// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_NOTICES_H
#define SAILFISH_SILICA_PLUGIN_NOTICES_H

#include <QObject>
#include <QBasicTimer>

#include "notice.h"

class NoticeData
{
    Q_GADGET
    Q_PROPERTY(QString text MEMBER text)
    Q_PROPERTY(int duration MEMBER duration)
    Q_PROPERTY(int anchor MEMBER anchor)
    Q_PROPERTY(qreal horizontalOffset MEMBER horizontalOffset)
    Q_PROPERTY(qreal verticalOffset MEMBER verticalOffset)
    Q_PROPERTY(bool empty READ empty)

public:
    bool empty() const { return text.isEmpty(); }

    QString text;
    int duration = Notice::Long;
    int anchor = Notice::Bottom;
    qreal horizontalOffset = 0;
    qreal verticalOffset = 0;
};

Q_DECLARE_METATYPE(NoticeData)

// The short message ApplicationWindow is showing.
class Notices : public QObject
{
    Q_OBJECT
    Q_PROPERTY(NoticeData _currentNotice READ currentNotice NOTIFY currentNoticeChanged)

public:
    explicit Notices(QObject *parent = nullptr);
    static Notices *instance();

    NoticeData currentNotice() const { return m_currentNotice; }

    Q_INVOKABLE void show(const QString &text, int duration = Notice::Long, int anchor = Notice::Bottom,
                          qreal horizontalOffset = 0, qreal verticalOffset = 0);
    Q_INVOKABLE void _dismissCurrent();

Q_SIGNALS:
    void currentNoticeChanged();

protected:
    void timerEvent(QTimerEvent *event) override;

private:
    NoticeData m_currentNotice;
    QBasicTimer m_timer;
};

#endif // SAILFISH_SILICA_PLUGIN_NOTICES_H
