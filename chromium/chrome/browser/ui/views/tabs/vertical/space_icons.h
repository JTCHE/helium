// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICONS_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICONS_H_

#include <span>
#include <string_view>

#include "base/memory/raw_ptr_exclusion.h"

namespace gfx {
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

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICONS_H_
