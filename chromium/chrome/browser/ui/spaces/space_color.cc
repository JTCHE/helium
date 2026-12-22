// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_color.h"

#include <algorithm>
#include <cmath>
#include <limits>
#include <vector>

#include "base/strings/strcat.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/string_split.h"
#include "third_party/material_color_utilities/src/cpp/cam/hct.h"

namespace {

// The intensity of a color saved before colors had one.
constexpr double kOldestIntensity = 0.4;
// The levels that the ends of the old intensity become.
constexpr double kLevelOfLowestIntensity = 2.0;
constexpr double kLevelOfHighestIntensity = 9.0;

// The old values hold a hue of the HCT color space, so the hues of the themes
// are taken there too.
SpaceColorTheme GetThemeNearestHue(double hue) {
  SpaceColorTheme nearest = SpaceColorTheme::kNeutral;
  double nearest_distance = std::numeric_limits<double>::infinity();
  for (const SpaceColorThemeInfo& info : kSpaceColorThemes) {
    if (info.theme == SpaceColorTheme::kNeutral) {
      continue;
    }
    const double theme_hue =
        material_color_utilities::Hct(info.primary).get_hue();
    const double distance = std::abs(std::remainder(theme_hue - hue, 360.0));
    if (distance < nearest_distance) {
      nearest = info.theme;
      nearest_distance = distance;
    }
  }
  return nearest;
}

std::optional<SpaceColor> FromHueAndIntensity(
    const std::vector<std::string_view>& parts) {
  double hue = 0;
  double intensity = kOldestIntensity;
  if (!base::StringToDouble(parts[0], &hue) || !std::isfinite(hue)) {
    return std::nullopt;
  }
  if (parts.size() == 2 && (!base::StringToDouble(parts[1], &intensity) ||
                            !std::isfinite(intensity))) {
    return std::nullopt;
  }
  const double level =
      std::lerp(kLevelOfLowestIntensity, kLevelOfHighestIntensity,
                std::clamp(intensity, 0.0, 1.0));
  return SpaceColor{GetThemeNearestHue(hue),
                    static_cast<int>(std::lround(level))};
}

}  // namespace

const SpaceColorThemeInfo& GetSpaceColorThemeInfo(SpaceColorTheme theme) {
  return *std::ranges::find(kSpaceColorThemes, theme,
                            &SpaceColorThemeInfo::theme);
}

std::string SpaceColorToSavedValue(const std::optional<SpaceColor>& color) {
  if (!color || color->theme == SpaceColorTheme::kNeutral) {
    return std::string();
  }
  return base::StrCat({GetSpaceColorThemeInfo(color->theme).name, " ",
                       base::NumberToString(color->level)});
}

std::optional<SpaceColor> SpaceColorFromSavedValue(std::string_view value) {
  const std::vector<std::string_view> parts = base::SplitStringPiece(
      value, " ", base::TRIM_WHITESPACE, base::SPLIT_WANT_NONEMPTY);
  if (parts.empty() || parts.size() > 2) {
    return std::nullopt;
  }
  const auto info = std::ranges::find(kSpaceColorThemes, parts[0],
                                      &SpaceColorThemeInfo::name);
  if (info == kSpaceColorThemes.end()) {
    return FromHueAndIntensity(parts);
  }
  int level = 0;
  if (info->theme == SpaceColorTheme::kNeutral || parts.size() != 2 ||
      !base::StringToInt(parts[1], &level)) {
    return std::nullopt;
  }
  return SpaceColor{info->theme,
                    std::clamp(level, 0, SpaceColor::kMaximumLevel)};
}
