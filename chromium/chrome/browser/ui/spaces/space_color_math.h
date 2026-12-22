// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_SPACES_SPACE_COLOR_MATH_H_
#define CHROME_BROWSER_UI_SPACES_SPACE_COLOR_MATH_H_

#include <array>

#include "chrome/browser/ui/spaces/space_color.h"
#include "third_party/skia/include/core/SkColor.h"

// The color maths of the theme picker of the Dia browser, ported one to one.

// Red, green and blue, from 0 to 255, not rounded.
using ColorChannels = std::array<double, 3>;

ColorChannels ToColorChannels(SkColor color);
// Rounds `channels` to an opaque color.
SkColor ToSkColor(const ColorChannels& channels);

// The color `amount` of the way from `from` to `to`.
ColorChannels MixColors(const ColorChannels& from,
                        const ColorChannels& to,
                        double amount);

struct ColorAdjustment {
  // In degrees.
  double hue_shift = 0;
  double saturation_scale = 1;
  double saturation_delta = 0;
  double lightness_delta = 0;
};

// Moves `color` in HSL.
ColorChannels AdjustColor(const ColorChannels& color,
                          const ColorAdjustment& adjustment);

// The layers a color lays over a background: a white overlay, and over it a
// vertical gradient from `top` to `color`.
struct SpaceColorLayers {
  ColorChannels top;
  // The color itself: the bottom of the gradient, and the accent of the window.
  ColorChannels color;
  // The opacity of the gradient.
  double strength = 0;
  // The opacity of the overlay.
  double overlay = 0;
};

SpaceColorLayers GetSpaceColorLayers(const SpaceColor& color);

// The shadow under the panel of the knob, which glows in the theme.
struct SpacePanelGlow {
  double vertical_offset = 0;
  // As in CSS: twice the standard deviation.
  double blur = 0;
  SkColor color = SK_ColorTRANSPARENT;
};

SpacePanelGlow GetSpacePanelGlow(const SpaceColor& color);

#endif  // CHROME_BROWSER_UI_SPACES_SPACE_COLOR_MATH_H_
