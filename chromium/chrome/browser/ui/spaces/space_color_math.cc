// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_color_math.h"

#include <algorithm>
#include <cmath>

namespace {

// How far each level is from the default, down to -1 and up to 1.
constexpr std::array<double, SpaceColor::kMaximumLevel + 1> kLevelCurve = {
    -1, -0.8, -0.6, -0.4, -0.2, 0, 0.18, 0.36, 0.54, 0.72, 0.9, 1};

// A value that runs from `lowest` at level 0 over `middle` at the default level
// towards `highest`, and jumps to `at_maximum` at the last level.
struct LevelRamp {
  double lowest;
  double middle;
  double highest;
  double at_maximum;

  double At(int level) const {
    if (level == SpaceColor::kMaximumLevel) {
      return at_maximum;
    }
    const double position = kLevelCurve[level];
    const double end = position < 0 ? lowest : highest;
    return middle + (end - middle) * std::abs(position);
  }
};

constexpr LevelRamp kOverlayRamp = {0.5, 0.7, 1, 1};
constexpr LevelRamp kOpacityRamp = {0.45, 0.75, 1, 1};
constexpr LevelRamp kStrengthRamp = {1, 1, 1.6, 2.2};

constexpr double kBaseStrength = 0.36;
constexpr double kNeutralStrength = 0.03;
constexpr double kTopLightnessDelta = 0.25;
constexpr double kLowLevelLightnessDelta = 0.12;
// How much of the color goes into the secondary color at the last level.
constexpr double kMaximumTopMix = 0.35;

struct ThemeTuning {
  double saturation_gain = 0.75;
  double lightness_delta = -0.16;
  double hue_shift = 0;
  // The last level, which goes to eleven.
  double eleven_saturation_scale = 1.45;
  double eleven_lightness_delta = -0.06;
  double eleven_hue_shift = 0;
  double eleven_top_saturation_delta = 0;
};

ThemeTuning GetThemeTuning(SpaceColorTheme theme) {
  switch (theme) {
    case SpaceColorTheme::kNeutral:
      return {};
    case SpaceColorTheme::kGreen:
      return {.saturation_gain = 1,
              .lightness_delta = -0.1,
              .hue_shift = -12,
              .eleven_saturation_scale = 1.35,
              .eleven_lightness_delta = -0.01,
              .eleven_top_saturation_delta = 0.05};
    case SpaceColorTheme::kBlue:
      return {.saturation_gain = 0.9, .lightness_delta = -0.08};
    case SpaceColorTheme::kPurple:
      return {.saturation_gain = 0.95,
              .eleven_saturation_scale = 2,
              .eleven_lightness_delta = 0.08};
    case SpaceColorTheme::kYellow:
      return {
          .saturation_gain = 1.15, .lightness_delta = -0.06, .hue_shift = 6};
    case SpaceColorTheme::kPink:
      return {.eleven_saturation_scale = 1.3,
              .eleven_lightness_delta = 0.02,
              .eleven_hue_shift = -6,
              .eleven_top_saturation_delta = 0.05};
    case SpaceColorTheme::kRed:
    case SpaceColorTheme::kOrange:
      return {.lightness_delta = -0.1, .eleven_lightness_delta = 0.02};
  }
}

// Each from 0 to 1.
struct HslColor {
  double hue = 0;
  double saturation = 0;
  double lightness = 0;
};

HslColor ToHsl(const ColorChannels& color) {
  const double red = color[0] / 255;
  const double green = color[1] / 255;
  const double blue = color[2] / 255;
  const double highest = std::max({red, green, blue});
  const double lowest = std::min({red, green, blue});
  const double lightness = (highest + lowest) / 2;
  const double range = highest - lowest;
  if (range == 0) {
    return {0, 0, lightness};
  }
  double sixth = 0;
  if (highest == red) {
    sixth = std::fmod((green - blue) / range + 6, 6);
  } else if (highest == green) {
    sixth = (blue - red) / range + 2;
  } else {
    sixth = (red - green) / range + 4;
  }
  return {sixth / 6, range / (1 - std::abs(2 * lightness - 1)), lightness};
}

ColorChannels FromHsl(const HslColor& color) {
  const double range =
      (1 - std::abs(2 * color.lightness - 1)) * color.saturation;
  const auto channel = [&color, range](double offset) {
    const double twelfth = std::fmod(offset + 12 * color.hue, 12);
    const double slope =
        std::max(-1.0, std::min({twelfth - 3, 9 - twelfth, 1.0}));
    return 255 * (color.lightness - (range / 2) * slope);
  };
  return {channel(0), channel(8), channel(4)};
}

SpaceColorLayers GetNeutralLayers() {
  const ColorChannels black = {0, 0, 0};
  return {
      .top = AdjustColor(black, {.lightness_delta = kTopLightnessDelta}),
      .color = black,
      .strength =
          kNeutralStrength * kOpacityRamp.At(SpaceColor::kDefaultLevel),
      .overlay = kOverlayRamp.At(SpaceColor::kDefaultLevel)};
}

// How `theme` changes its primary color at `level`.
ColorAdjustment GetLevelAdjustment(const ThemeTuning& tuning, int level) {
  if (level == SpaceColor::kMaximumLevel) {
    return {.hue_shift = tuning.eleven_hue_shift,
            .saturation_scale = tuning.eleven_saturation_scale,
            .lightness_delta = tuning.eleven_lightness_delta};
  }
  const double above = std::max(kLevelCurve[level], 0.0);
  const double below = std::max(-kLevelCurve[level], 0.0);
  return {.hue_shift = tuning.hue_shift * above,
          .saturation_scale = 1 + tuning.saturation_gain * above,
          .lightness_delta = tuning.lightness_delta * above +
                             kLowLevelLightnessDelta * below};
}

}  // namespace

ColorChannels ToColorChannels(SkColor color) {
  return {static_cast<double>(SkColorGetR(color)),
          static_cast<double>(SkColorGetG(color)),
          static_cast<double>(SkColorGetB(color))};
}

SkColor ToSkColor(const ColorChannels& channels) {
  const auto round = [](double channel) {
    return static_cast<U8CPU>(std::clamp(std::lround(channel), 0L, 255L));
  };
  return SkColorSetRGB(round(channels[0]), round(channels[1]),
                       round(channels[2]));
}

ColorChannels MixColors(const ColorChannels& from,
                        const ColorChannels& to,
                        double amount) {
  return {from[0] + (to[0] - from[0]) * amount,
          from[1] + (to[1] - from[1]) * amount,
          from[2] + (to[2] - from[2]) * amount};
}

ColorChannels AdjustColor(const ColorChannels& color,
                          const ColorAdjustment& adjustment) {
  const HslColor source = ToHsl(color);
  return FromHsl(
      {.hue = std::fmod(source.hue + adjustment.hue_shift / 360 + 1, 1),
       .saturation = std::clamp(source.saturation * adjustment.saturation_scale +
                                    adjustment.saturation_delta,
                                0.0, 1.0),
       .lightness =
           std::clamp(source.lightness + adjustment.lightness_delta, 0.0, 1.0)});
}

SpaceColorLayers GetSpaceColorLayers(const SpaceColor& color) {
  if (color.theme == SpaceColorTheme::kNeutral) {
    return GetNeutralLayers();
  }
  const SpaceColorThemeInfo& info = GetSpaceColorThemeInfo(color.theme);
  const ThemeTuning tuning = GetThemeTuning(color.theme);
  const ColorAdjustment adjustment = GetLevelAdjustment(tuning, color.level);
  const ColorChannels shown =
      AdjustColor(ToColorChannels(info.primary), adjustment);
  ColorChannels top;
  if (color.level == SpaceColor::kMaximumLevel) {
    const ColorChannels secondary =
        AdjustColor(ToColorChannels(info.secondary), adjustment);
    top = AdjustColor(
        MixColors(secondary, shown, kMaximumTopMix),
        {.saturation_delta = tuning.eleven_top_saturation_delta});
  } else {
    top = AdjustColor(shown, {.lightness_delta = kTopLightnessDelta});
  }
  return {.top = top,
          .color = shown,
          .strength =
              std::min(kBaseStrength * kStrengthRamp.At(color.level), 1.0) *
              kOpacityRamp.At(color.level),
          .overlay = kOverlayRamp.At(color.level)};
}

SpacePanelGlow GetSpacePanelGlow(const SpaceColor& color) {
  const double amount = color.theme == SpaceColorTheme::kNeutral
                            ? 0
                            : (kLevelCurve[color.level] + 1) / 2;
  const ColorChannels primary =
      ToColorChannels(GetSpaceColorThemeInfo(color.theme).primary);
  const SkColor glow = ToSkColor(MixColors({0, 0, 0}, primary, 0.8 * amount));
  const double opacity = 0.28 + 0.32 * amount;
  return {.vertical_offset = 6 - 6 * amount,
          .blur = 2 * (18 + 4 * amount),
          .color = SkColorSetA(
              glow, static_cast<U8CPU>(std::lround(opacity * 255)))};
}
