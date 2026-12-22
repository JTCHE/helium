// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_SPACES_SPACE_COLOR_H_
#define CHROME_BROWSER_UI_SPACES_SPACE_COLOR_H_

#include <array>
#include <optional>
#include <string>
#include <string_view>

#include "third_party/skia/include/core/SkColor.h"

// The themes a space can take, in the order a picker shows them. Neutral gives
// the space no color.
enum class SpaceColorTheme {
  kNeutral,
  kGreen,
  kBlue,
  kPurple,
  kYellow,
  kPink,
  kRed,
  kOrange,
};

struct SpaceColorThemeInfo {
  SpaceColorTheme theme;
  // Names the theme in the saved values. Never shown.
  std::string_view name;
  SkColor primary;
  SkColor secondary;
};

inline constexpr std::array<SpaceColorThemeInfo, 8> kSpaceColorThemes = {{
    {SpaceColorTheme::kNeutral, "neutral", SkColorSetRGB(0xE3, 0xE6, 0xEC),
     SkColorSetRGB(0xD3, 0xCD, 0xD6)},
    {SpaceColorTheme::kGreen, "green", SkColorSetRGB(0x3E, 0xB4, 0x89),
     SkColorSetRGB(0xC8, 0xE8, 0xAD)},
    {SpaceColorTheme::kBlue, "blue", SkColorSetRGB(0x3A, 0x88, 0xC4),
     SkColorSetRGB(0xCF, 0xEF, 0xE9)},
    {SpaceColorTheme::kPurple, "purple", SkColorSetRGB(0x5F, 0x5B, 0x9E),
     SkColorSetRGB(0xE2, 0xBE, 0xBF)},
    {SpaceColorTheme::kYellow, "yellow", SkColorSetRGB(0xE3, 0xAC, 0x38),
     SkColorSetRGB(0xF9, 0xE6, 0xC0)},
    {SpaceColorTheme::kPink, "pink", SkColorSetRGB(0xD3, 0x7B, 0x8B),
     SkColorSetRGB(0xD4, 0xD5, 0xF0)},
    {SpaceColorTheme::kRed, "red", SkColorSetRGB(0xC1, 0x57, 0x5C),
     SkColorSetRGB(0xFC, 0xD0, 0x98)},
    {SpaceColorTheme::kOrange, "orange", SkColorSetRGB(0xD8, 0x72, 0x49),
     SkColorSetRGB(0xFF, 0xD1, 0xB1)},
}};

const SpaceColorThemeInfo& GetSpaceColorThemeInfo(SpaceColorTheme theme);

// The color of a space: a theme and how strong it shows.
struct SpaceColor {
  static constexpr int kMaximumLevel = 11;
  static constexpr int kDefaultLevel = 5;

  SpaceColorTheme theme = SpaceColorTheme::kNeutral;
  int level = kDefaultLevel;

  bool operator==(const SpaceColor&) const = default;
};

// The value a color is saved as, for example "purple 6", or an empty value for
// no color.
std::string SpaceColorToSavedValue(const std::optional<SpaceColor>& color);

// The color saved as `value`, or no color for neutral and for a value that is
// not one. Also reads the values of older versions: a hue in degrees, and an
// intensity from 0 to 1 that the oldest ones lack. They become the theme with
// the nearest hue.
std::optional<SpaceColor> SpaceColorFromSavedValue(std::string_view value);

#endif  // CHROME_BROWSER_UI_SPACES_SPACE_COLOR_H_
