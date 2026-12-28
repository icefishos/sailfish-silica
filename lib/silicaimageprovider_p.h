#ifndef SILICA_IMAGEPROVIDER_P_H
#define SILICA_IMAGEPROVIDER_P_H

#include "silicaimageprovider.h"

namespace Silica {

class ImageProviderPrivate {
public:
    explicit ImageProviderPrivate(ThemeIconResolver::InitFlags flags) : iconResolver(flags) {}

    ThemeIconResolver iconResolver;
};

} // namespace Silica

#endif