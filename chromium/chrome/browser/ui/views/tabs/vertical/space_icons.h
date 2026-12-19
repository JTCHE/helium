// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICONS_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICONS_H_

#include <span>
#include <string_view>

#include "base/memory/raw_ptr_exclusion.h"
#include "third_party/skia/include/core/SkColor.h"

namespace gfx {
class Canvas;
class Rect;
struct VectorIcon;
}  // namespace gfx

// An icon a space can show in place of its dot. The name is what the space
// saves, so it never changes.
struct SpaceIcon {
  std::string_view name;
  // A static table of static icons, which never dangle.
  RAW_PTR_EXCLUSION const gfx::VectorIcon& icon;
};

// The icons a space can pick from, in the order of the picker.
std::span<const SpaceIcon> GetSpaceIcons();

// The icon saved as `name`, or null for no icon or a name that is not known.
const gfx::VectorIcon* FindSpaceIcon(std::string_view name);

// Whether `name` is an emoji: a space saves an emoji as its own text.
bool IsSpaceEmoji(std::string_view name);

// Whether a space saved as `name` shows an icon or an emoji, not its dot.
bool HasSpaceIcon(std::string_view name);

// Draws the icon or the emoji saved as `name` centered in `bounds`, `size`
// dips tall. An icon takes `color`; an emoji keeps its own colors and takes
// only the alpha of `color`, so a faded space fades its emoji too.
void PaintSpaceIcon(gfx::Canvas* canvas,
                    const gfx::Rect& bounds,
                    std::string_view name,
                    int size,
                    SkColor color);

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICONS_H_
