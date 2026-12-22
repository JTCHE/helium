// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_color_mixer.h"

#include <map>
#include <optional>
#include <string>

#include "base/functional/bind.h"
#include "base/no_destructor.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/spaces/space_wash.h"
#include "ui/color/color_id.h"
#include "ui/color/color_mixer.h"
#include "ui/color/color_provider.h"
#include "ui/color/color_recipe.h"
#include "ui/color/color_transform.h"

namespace {

// A row is white on a light wash, as in Dia, and a little lighter than a dark
// one. It lets some of the wash through, as rows without a wash do.
constexpr SkAlpha kRowAlpha = 0xCC;
constexpr SkAlpha kDarkRowWhiteAlpha = 0x29;

// What the disabled color has in a window without a wash.
constexpr float kDisabledContrast = 2.5f;

// The line around the page on a dark wash.
constexpr SkAlpha kDarkSeparatorWhiteAlpha = 0x1F;

ui::ColorTransform GetWashEnd(const SpaceColor& color, SkColor SpaceWash::*end) {
  return base::BindRepeating(
      [](const SpaceColor& color, SkColor SpaceWash::*end, SkColor input_color,
         const ui::ColorMixer& mixer) {
        return GetSpaceWash(color, mixer.GetInputColor(ui::kColorFrameActive)).*
               end;
      },
      color, end);
}

ui::ColorTransform GetDisabledColor(const ui::ColorTransform& background) {
  return ui::BlendForMinContrast(
      ui::GetResultingPaintColor({ui::kColorSysStateDisabled}, background),
      background, std::nullopt, kDisabledContrast);
}

}  // namespace

SpaceColorMixer::SpaceColorMixer(const SpaceColor& color) : color_(color) {}

SpaceColorMixer::~SpaceColorMixer() = default;

// static
SpaceColorMixer* SpaceColorMixer::GetFor(const SpaceColor& color) {
  static base::NoDestructor<std::map<std::string, SpaceColorMixer>> mixers;
  return &mixers->try_emplace(SpaceColorToSavedValue(color), color)
              .first->second;
}

void SpaceColorMixer::AddColorMixers(ui::ColorProvider* provider,
                                     const ui::ColorProviderKey& key) const {
  if (key.contrast_mode == ui::ColorProviderKey::ContrastMode::kHigh ||
      key.forced_colors != ui::ColorProviderKey::ForcedColors::kNone) {
    return;
  }
  const bool is_dark = key.color_mode == ui::ColorProviderKey::ColorMode::kDark;
  const ui::ColorTransform top = GetWashEnd(color_, &SpaceWash::top);
  // The end that is nearest to the color of the text.
  const ui::ColorTransform nearest =
      is_dark ? top : GetWashEnd(color_, &SpaceWash::bottom);
  const ui::ColorTransform row =
      is_dark ? ui::AlphaBlend({SK_ColorWHITE}, top, kDarkRowWhiteAlpha)
              : ui::ColorTransform(SK_ColorWHITE);

  ui::ColorMixer& mixer = provider->AddMixer();
  // The selected tab, the name of the space and hovered rows follow this one.
  mixer[kColorLocationBarBackground] = ui::SetAlpha(row, kRowAlpha);
  mixer[kColorTabForegroundActiveFrameActive] =
      ui::BlendForMinContrast({ui::kColorSysOnSurface}, row);
  // The address field is a row too.
  mixer[kColorOmniboxText] =
      ui::BlendForMinContrast({ui::kColorSysOnSurface}, row);
  mixer[kColorOmniboxTextDimmed] =
      ui::BlendForMinContrast({ui::kColorSysOnSurfaceSubtle}, row);
  mixer[kColorTabForegroundInactiveFrameActive] =
      ui::BlendForMinContrast({ui::kColorSysOnSurfaceSecondary}, nearest);
  // "New Tab" is in the sidebar, and the toolbar, which paints its disabled
  // buttons with the inactive color, is at the top.
  mixer[kColorToolbarButtonIconDisabled] = GetDisabledColor(nearest);
  mixer[kColorToolbarButtonIconInactive] = GetDisabledColor(top);
  if (is_dark) {
    // The line of the theme has a hue of its own, which shows on a wash.
    mixer[kColorToolbarContentAreaSeparator] =
        ui::AlphaBlend({SK_ColorWHITE}, top, kDarkSeparatorWhiteAlpha);
  }
}
