// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_icons.h"

#include <algorithm>
#include <array>

#include "chrome/app/vector_icons/vector_icons.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/gfx/vector_icon_types.h"

namespace {

// Places and kinds of work first, then pastimes, then the rest.
const auto kSpaceIcons = std::to_array<SpaceIcon>({
    {"home", vector_icons::kHomeIcon},
    {"work", vector_icons::kWorkIcon},
    {"book", kMenuBookIcon},
    {"code", vector_icons::kCodeIcon},
    {"science", vector_icons::kScienceIcon},
    {"idea", vector_icons::kLightbulbIcon},
    {"photo", vector_icons::kPhotoIcon},
    {"music", kQueueMusicIcon},
    {"game", vector_icons::kVideogameAssetIcon},
    {"travel", vector_icons::kFlightIcon},
    {"shopping", vector_icons::kShoppingBagIcon},
    {"pets", vector_icons::kPetsIcon},
    {"chat", vector_icons::kChatIcon},
    {"mail", vector_icons::kMailIcon},
    {"calendar", vector_icons::kCalendarTodayIcon},
    {"globe", vector_icons::kGlobeIcon},
    {"star", kStarIcon},
    {"bolt", kBoltIcon},
    {"rocket", kRocketLaunchIcon},
});

}  // namespace

std::span<const SpaceIcon> GetSpaceIcons() {
  return kSpaceIcons;
}

const gfx::VectorIcon* FindSpaceIcon(std::string_view name) {
  const auto found = std::ranges::find(kSpaceIcons, name, &SpaceIcon::name);
  return found == kSpaceIcons.end() ? nullptr : &found->icon;
}
