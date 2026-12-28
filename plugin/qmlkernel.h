// SPDX-License-Identifier: LGPL-2.1-only

#ifndef SAILFISH_SILICA_PLUGIN_QMLKERNEL_H
#define SAILFISH_SILICA_PLUGIN_QMLKERNEL_H

#include "silicabackground/kernel.h"

#include <QJSValue>
#include <QObject>

// Makes the static functions of Kernel usable from QML.
class QmlKernel : public QObject
{
    Q_OBJECT
public:
    enum SampleSize {
        SampleSize5,
        SampleSize9,
        SampleSize13,
        SampleSize17,
        SampleSize21,
        SampleSize25,
        SampleSize29,
        SampleSize33
    };
    Q_ENUM(SampleSize)

    using Kernel = Sailfish::Silica::Background::Kernel;

    Q_INVOKABLE int weightCountForSampleSize(SampleSize size) const
    {
        return Kernel::weightCountForSampleSize(Kernel::SampleSize(size));
    }

    Q_INVOKABLE Sailfish::Silica::Background::Kernel gaussian(SampleSize sampleSize, qreal deviation = 0) const
    {
        return Kernel::gaussian(Kernel::SampleSize(sampleSize), deviation);
    }

    Q_INVOKABLE Sailfish::Silica::Background::Kernel fromWeights(const QJSValue &weights) const
    {
        QVector<float> values;
        const int length = weights.property(QStringLiteral("length")).toInt();
        for (int i = 0; i < length; ++i) {
            values.append(weights.property(i).toNumber());
        }
        return Kernel::fromWeights(values);
    }
};

#endif
