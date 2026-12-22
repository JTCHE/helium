// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_color_math.h"

#include <algorithm>

#include "chrome/browser/ui/spaces/space_wash.h"
#include "testing/gtest/include/gtest/gtest.h"
#include "ui/gfx/color_utils.h"

// The expected values come from the script of the Dia page, run with node.

namespace {

constexpr double kTolerance = 1e-6;

void ExpectChannels(const ColorChannels& channels,
                    const ColorChannels& expected) {
  EXPECT_NEAR(channels[0], expected[0], kTolerance);
  EXPECT_NEAR(channels[1], expected[1], kTolerance);
  EXPECT_NEAR(channels[2], expected[2], kTolerance);
}

void ExpectLayers(const SpaceColor& color,
                  SkColor top,
                  const ColorChannels& shown,
                  double strength,
                  double overlay) {
  const SpaceColorLayers layers = GetSpaceColorLayers(color);
  EXPECT_EQ(ToSkColor(layers.top), top);
  ExpectChannels(layers.color, shown);
  EXPECT_NEAR(layers.strength, strength, kTolerance);
  EXPECT_NEAR(layers.overlay, overlay, kTolerance);
}

TEST(SpaceColorMathTest, AdjustsInHsl) {
  ExpectChannels(AdjustColor({95, 91, 158}, {.hue_shift = -40,
                                             .saturation_scale = 1.5,
                                             .saturation_delta = 0.1,
                                             .lightness_delta = -0.2}),
                 {36.48433734939759, 81.41877360187019, 110.51566265060242});
  // The hue wraps around.
  ExpectChannels(AdjustColor({193, 87, 92},
                             {.hue_shift = -12, .lightness_delta = 0.1}),
                 {206.7478260869565, 124.25217391304349, 144.6426086956522});
}

TEST(SpaceColorMathTest, Mixes) {
  ExpectChannels(MixColors({10, 20, 30}, {110, 0, 255}, 0.35),
                 {45, 13, 108.75});
}

TEST(SpaceColorMathTest, LayersMatchDia) {
  ExpectLayers({SpaceColorTheme::kPurple, 0}, SkColorSetRGB(210, 209, 229),
               {131.4289156626506, 128.21927710843374, 181.98072289156627},
               0.162, 0.5);
  ExpectLayers({SpaceColorTheme::kPurple, 6}, SkColorSetRGB(160, 158, 204),
               {84.64920930120482, 80.24150886746989, 154.07049113253015},
               0.3171096, 0.754);
  ExpectLayers({SpaceColorTheme::kGreen, 8}, SkColorSetRGB(108, 234, 174),
               {26.71001818181818, 187.74998181818182, 111.67361119999987},
               0.4218264, 0.862);
}

TEST(SpaceColorMathTest, ElevenMixesInTheSecondaryColor) {
  ExpectLayers({SpaceColorTheme::kPink, 11}, SkColorSetRGB(222, 182, 213),
               {225.985, 118.215, 148.58654545454542}, 0.792, 1);
}

TEST(SpaceColorMathTest, NeutralIgnoresTheLevel) {
  for (const int level : {0, 5, 11}) {
    ExpectLayers({SpaceColorTheme::kNeutral, level}, SkColorSetRGB(64, 64, 64),
                 {0, 0, 0}, 0.0225, 0.7);
  }
}

TEST(SpaceColorMathTest, PanelGlowMatchesDia) {
  const SpacePanelGlow glow = GetSpacePanelGlow({SpaceColorTheme::kGreen, 8});
  EXPECT_NEAR(glow.vertical_offset, 1.38, kTolerance);
  EXPECT_NEAR(glow.blur, 42.16, kTolerance);
  // Dia has an opacity of 0.526.
  EXPECT_EQ(glow.color, SkColorSetARGB(134, 38, 111, 84));

  const SpacePanelGlow neutral =
      GetSpacePanelGlow({SpaceColorTheme::kNeutral, 11});
  EXPECT_NEAR(neutral.vertical_offset, 6, kTolerance);
  EXPECT_NEAR(neutral.blur, 36, kTolerance);
  EXPECT_EQ(neutral.color, SkColorSetARGB(71, 0, 0, 0));
}

TEST(SpaceWashTest, LightAndDarkBackgrounds) {
  const SpaceColor color{SpaceColorTheme::kPurple, 11};
  // At the last level the overlay is opaque: white, or black on dark.
  const SpaceWash light = GetSpaceWash(color, SkColorSetRGB(240, 240, 240));
  EXPECT_EQ(light.bottom, SkColorSetRGB(126, 121, 215));
  const SpaceWash dark = GetSpaceWash(color, SkColorSetRGB(32, 32, 32));
  EXPECT_EQ(dark.bottom, SkColorSetRGB(59, 54, 129));
}

int GetStrongestChannel(SkColor color) {
  return static_cast<int>(
      std::max({SkColorGetR(color), SkColorGetG(color), SkColorGetB(color)}));
}

// How far a color is from gray.
int GetChannelSpread(SkColor color) {
  return GetStrongestChannel(color) -
         static_cast<int>(std::min(
             {SkColorGetR(color), SkColorGetG(color), SkColorGetB(color)}));
}

TEST(SpaceWashTest, EveryDarkLevelIsStronger) {
  for (const SpaceColorThemeInfo& info : kSpaceColorThemes) {
    if (info.theme == SpaceColorTheme::kNeutral) {
      continue;
    }
    int previous_strongest = 0;
    int previous_spread = 0;
    for (int level = 0; level <= SpaceColor::kMaximumLevel; ++level) {
      const SpaceWash wash =
          GetSpaceWash({info.theme, level}, SkColorSetRGB(32, 32, 32));
      const int strongest = GetStrongestChannel(wash.bottom);
      EXPECT_GT(strongest, previous_strongest) << info.name << " " << level;
      previous_strongest = strongest;
      const int spread = GetChannelSpread(wash.top);
      EXPECT_GE(spread, previous_spread) << info.name << " " << level;
      previous_spread = spread;
      EXPECT_GE(color_utils::GetContrastRatio(SK_ColorWHITE, wash.top), 6.0f)
          << info.name << " " << level;
    }
  }
}

}  // namespace
