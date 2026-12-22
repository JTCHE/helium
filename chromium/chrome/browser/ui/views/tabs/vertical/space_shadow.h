// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SHADOW_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SHADOW_H_

#include "cc/paint/paint_flags.h"
#include "third_party/skia/include/core/SkColor.h"

class SkRRect;

namespace gfx {
class Canvas;
}  // namespace gfx

struct SpaceShadow {
  float vertical_offset = 0;
  // As in CSS: twice the standard deviation.
  float blur = 0;
  float spread = 0;
  SkColor color = SK_ColorTRANSPARENT;
};

// Paints `shadow` around `shape`, and nothing inside it, as a CSS box shadow.
void PaintSpaceShadow(gfx::Canvas* canvas,
                      const SkRRect& shape,
                      const SpaceShadow& shadow);

// Makes what is drawn with `flags` glow in `color`, as a CSS drop shadow
// without an offset does.
void AddSpaceGlow(cc::PaintFlags& flags,
                  float standard_deviation,
                  SkColor color);

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SHADOW_H_
