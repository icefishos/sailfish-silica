// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_DECLARATIVEBUSYINDICATORSIZE_H
#define SAILFISH_SILICA_PLUGIN_DECLARATIVEBUSYINDICATORSIZE_H

#include <QObject>

class DeclarativeBusyIndicatorSize : public QObject
{
    Q_OBJECT

public:
    enum Size {
        ExtraSmall = 0,
        Small = 1,
        Medium = 2,
        Large = 3
    };
    Q_ENUM(Size)

    explicit DeclarativeBusyIndicatorSize(QObject *parent = nullptr);
};

#endif // SAILFISH_SILICA_PLUGIN_DECLARATIVEBUSYINDICATORSIZE_H
