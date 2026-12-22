// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_KNOB_PAINTER_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_KNOB_PAINTER_H_

#include <array>

#include "chrome/browser/ui/spaces/space_color.h"
#include "third_party/skia/include/core/SkColor.h"

namespace gfx {
class Canvas;
class PointF;
}  // namespace gfx

// One tick for each level.
inline constexpr int kSpaceKnobTickCount = SpaceColor::kMaximumLevel + 1;
inline constexpr float kSpaceKnobBodyRadius = 42.0f;

// The turn between two levels.
inline constexpr double kSpaceKnobDegreesPerLevel = 22.5;

// How the knob looks at one moment.
struct SpaceKnobLook {
  struct Tick {
    // From 0, off, to 1, in the color of the theme.
    double lit = 0;
    double opacity = 1;
  };

  SkColor theme_color = SK_ColorTRANSPARENT;
  SkColor indicator_color = SK_ColorTRANSPARENT;
  std::array<Tick, kSpaceKnobTickCount> ticks;
  // In degrees from the top.
  double turn = 0;
  double body_scale = 1;
  // From 0 to 1, the glow of the last level.
  double glow = 0;
};

// Paints the ticks and the body of the knob around `center`.
void PaintSpaceKnob(gfx::Canvas* canvas,
                    const gfx::PointF& center,
                    const SpaceKnobLook& look);

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_KNOB_PAINTER_H_
