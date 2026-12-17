#pragma once

#include <widgets/overlay.h>

namespace tab5 {

// The device can bake these placeholders before a panel instance exists.
inline constexpr PopupStyle rtcStyle{
    .source        = centered(436, -219, 75, 75),
    .target        = centered(214, 85, 800, 480),
    .skeleton      = Skeleton::Calendar,
    .retainPreview = true,
};

inline constexpr PopupStyle sdCardStyle{centered(-46, 300, 75, 75), centered(-40, 43, 566, 411), Skeleton::List};

}  // namespace tab5
