// SPDX-License-Identifier: LGPL-2.1-only

#include "kernel.h"

#include <algorithm>
#include <cmath>

namespace Sailfish { namespace Silica { namespace Background {

// Only one half is stored: the weight of the centre and those of one side.
class KernelPrivate : public QSharedData
{
public:
    Kernel::SampleSize size = Kernel::SampleSize5;
    int count = 0;
    float weights[17] = {};
};

Kernel::Kernel()
    : d(new KernelPrivate)
{
}

Kernel::Kernel(KernelPrivate *d)
    : d(d)
{
}

Kernel::Kernel(const Kernel &kernel) = default;
Kernel::Kernel(Kernel &&kernel) = default;
Kernel::~Kernel() = default;
Kernel &Kernel::operator=(const Kernel &kernel) = default;
Kernel &Kernel::operator=(Kernel &&kernel) = default;

bool Kernel::operator==(const Kernel &kernel) const
{
    return d == kernel.d || (d->size == kernel.d->size && d->count == kernel.d->count
            && std::equal(std::begin(d->weights), std::end(d->weights), kernel.d->weights));
}

bool Kernel::operator!=(const Kernel &kernel) const
{
    return !(*this == kernel);
}

bool Kernel::isNull() const
{
    return d->count == 0;
}

Kernel::SampleSize Kernel::sampleSize() const
{
    return d->size;
}

float *Kernel::weights() const
{
    return d->weights;
}

int Kernel::weightCount() const
{
    return d->count;
}

int Kernel::weightCountForSampleSize(SampleSize size)
{
    return 2 * size + 3;
}

Kernel Kernel::gaussian(SampleSize sampleSize, qreal deviation)
{
    sampleSize = SampleSize(qBound<int>(SampleSize5, sampleSize, SampleSize33));
    const float sigma = deviation != 0 ? float(deviation) : 1.2f * (sampleSize + 2);

    KernelPrivate * const d = new KernelPrivate;
    d->size = sampleSize;
    d->count = weightCountForSampleSize(sampleSize);
    float sum = 0;
    for (int i = 0; i < d->count; ++i) {
        d->weights[i] = std::exp(-(i * i) / (2 * sigma * sigma));
        sum += i == 0 ? d->weights[i] : 2 * d->weights[i];
    }
    for (int i = 0; i < d->count; ++i) {
        d->weights[i] /= sum;
    }
    return Kernel(d);
}

Kernel Kernel::fromWeights(const float *weights, int count)
{
    KernelPrivate * const d = new KernelPrivate;
    d->size = SampleSize33;
    d->count = weightCountForSampleSize(d->size);
    std::copy_n(weights, qBound(0, count, d->count), d->weights);
    return Kernel(d);
}

Kernel Kernel::fromWeights(const QVector<float> &weights)
{
    return fromWeights(weights.constData(), weights.size());
}

}}}
