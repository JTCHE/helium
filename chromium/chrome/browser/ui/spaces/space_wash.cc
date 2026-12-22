// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_wash.h"

#include "chrome/browser/ui/spaces/space_color_math.h"
#include "ui/gfx/color_utils.h"

namespace {

// The strength of the gradient on a dark background: at the last level, white
// text still reads on a row that is lighter than the wash.
constexpr double kDarkStrengthScale = 0.5;

// The last level jumps past the steps of the others, as in Dia, as far as white
// text still reads on it.
constexpr double kDarkLastStrengthScale = 0.8;
constexpr double kDarkStrengthStep = 0.02;
constexpr float kDarkLastContrast = 6.0f;

// Dia's color for the top is pale, and pale over black is gray, so on dark the
// top takes this much of the color of the bottom.
constexpr double kDarkTopColorShare = 0.5;

struct GradientEnds {
  ColorChannels top;
  ColorChannels bottom;
};

GradientEnds LayGradient(const SpaceColorLayers& layers,
                         SkColor background,
                         SkColor overlay,
                         double strength_scale) {
  const ColorChannels under =
      MixColors(ToColorChannels(background), ToColorChannels(overlay),
                layers.overlay);
  const double strength = layers.strength * strength_scale;
  return {.top = MixColors(under, layers.top, strength),
          .bottom = MixColors(under, layers.color, strength)};
}

SpaceWash ToWash(const GradientEnds& ends) {
  return {.top = ToSkColor(ends.top), .bottom = ToSkColor(ends.bottom)};
}

}  // namespace

SpaceWash GetSpaceWash(const SpaceColor& color, SkColor background) {
  if (!color_utils::IsDark(background)) {
    return ToWash(
        LayGradient(GetSpaceColorLayers(color), background, SK_ColorWHITE, 1));
  }
  // On dark, the overlay of each level takes away what its gradient adds, so
  // the levels go in equal steps from the first to the last.
  const auto get_ends = [&color, background](int level,
                                             double strength_scale) {
    SpaceColorLayers layers = GetSpaceColorLayers({color.theme, level});
    layers.top = MixColors(layers.top, layers.color, kDarkTopColorShare);
    return LayGradient(layers, background, SK_ColorBLACK, strength_scale);
  };
  if (color.level == SpaceColor::kMaximumLevel) {
    double strength_scale = kDarkLastStrengthScale;
    SpaceWash wash = ToWash(get_ends(color.level, strength_scale));
    while (strength_scale > kDarkStrengthScale &&
           color_utils::GetContrastRatio(SK_ColorWHITE, wash.top) <
               kDarkLastContrast) {
      strength_scale -= kDarkStrengthStep;
      wash = ToWash(get_ends(color.level, strength_scale));
    }
    return wash;
  }
  const GradientEnds lowest = get_ends(0, kDarkStrengthScale);
  const GradientEnds highest =
      get_ends(SpaceColor::kMaximumLevel, kDarkStrengthScale);
  const double amount =
      static_cast<double>(color.level) / SpaceColor::kMaximumLevel;
  return ToWash({.top = MixColors(lowest.top, highest.top, amount),
                 .bottom = MixColors(lowest.bottom, highest.bottom, amount)});
}
