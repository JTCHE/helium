// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_LEVEL_DISPLAY_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_LEVEL_DISPLAY_H_

#include "ui/gfx/geometry/size.h"

namespace gfx {
class Canvas;
}  // namespace gfx

inline constexpr gfx::Size kSpaceLevelDisplaySize(35, 20);

// Paints the small screen that shows `level` in two seven-segment digits, at
// the origin of `canvas`. `lit`, from 0 to 1, turns on its blue light.
void PaintSpaceLevelDisplay(gfx::Canvas* canvas, int level, double lit);

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_LEVEL_DISPLAY_H_
