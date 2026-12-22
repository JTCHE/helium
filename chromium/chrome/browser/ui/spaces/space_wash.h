// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_SPACES_SPACE_WASH_H_
#define CHROME_BROWSER_UI_SPACES_SPACE_WASH_H_

#include "chrome/browser/ui/spaces/space_color.h"
#include "third_party/skia/include/core/SkColor.h"

// What a color makes of an opaque background: a vertical gradient between two
// opaque colors.
struct SpaceWash {
  SkColor top = SK_ColorTRANSPARENT;
  SkColor bottom = SK_ColorTRANSPARENT;

  bool operator==(const SpaceWash&) const = default;
};

// Lays the layers of `color` over `background`, which must be opaque. On a dark
// background the overlay is black, and the gradient is weaker, so that light
// text stays readable on every theme at every level.
SpaceWash GetSpaceWash(const SpaceColor& color, SkColor background);

#endif  // CHROME_BROWSER_UI_SPACES_SPACE_WASH_H_
