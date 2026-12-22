// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_theme.h"

#include <algorithm>
#include <utility>

#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/spaces/space_color_math.h"
#include "chrome/browser/ui/spaces/space_color_mixer.h"
#include "third_party/material_color_utilities/src/cpp/cam/hct.h"
#include "ui/color/color_provider_key.h"
#include "ui/gfx/color_utils.h"

DEFINE_USER_DATA(SpaceTheme);

namespace {

// The tones of a mark on a light and on a dark background. A background nearer
// to the middle moves the tone further away from it, in steps.
constexpr double kMarkToneOnLight = 40.0;
constexpr double kMarkToneOnDark = 80.0;
constexpr double kMarkToneStep = 5.0;

}  // namespace

SpaceTheme::SpaceTheme(BrowserWindowInterface& browser)
    : scoped_unowned_user_data_(browser.GetUnownedUserDataHost(), *this) {}

SpaceTheme::~SpaceTheme() = default;

// static
SpaceTheme* SpaceTheme::From(BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

// static
const SpaceTheme* SpaceTheme::From(const BrowserWindowInterface* browser) {
  return browser ? Get(browser->GetUnownedUserDataHost()) : nullptr;
}

// static
SkColor SpaceTheme::GetSeedColor(const SpaceColor& color) {
  return ToSkColor(GetSpaceColorLayers(color).color);
}

// static
SkColor SpaceTheme::GetMarkColor(const SpaceColor& color,
                                 SkColor background,
                                 bool is_shown) {
  const bool on_dark = color_utils::IsDark(background);
  // More contrast costs hue, which tells the other spaces apart.
  const float contrast = is_shown ? color_utils::kMinimumReadableContrastRatio
                                  : color_utils::kMinimumVisibleContrastRatio;
  const double tone_step = on_dark ? kMarkToneStep : -kMarkToneStep;
  double tone = on_dark ? kMarkToneOnDark : kMarkToneOnLight;
  const material_color_utilities::Hct seed(GetSeedColor(color));
  // Each tone starts from the seed, as a tone may lower the chroma.
  const auto color_with_tone = [&seed](double new_tone) {
    return material_color_utilities::Hct(seed.get_hue(), seed.get_chroma(),
                                         new_tone)
        .ToInt();
  };
  SkColor mark_color = color_with_tone(tone);
  while (tone > 0.0 && tone < 100.0 &&
         color_utils::GetContrastRatio(mark_color, background) < contrast) {
    tone += tone_step;
    mark_color = color_with_tone(tone);
  }
  return mark_color;
}

void SpaceTheme::SetColor(std::optional<SpaceColor> color) {
  if (color && color->theme == SpaceColorTheme::kNeutral) {
    color = std::nullopt;
  }
  if (color) {
    color->level = std::clamp(color->level, 0, SpaceColor::kMaximumLevel);
  }
  if (color == color_) {
    return;
  }
  color_ = color;
  changed_callbacks_.Notify();
}

void SpaceTheme::SetIcon(std::string icon) {
  if (icon == icon_) {
    return;
  }
  icon_ = std::move(icon);
  changed_callbacks_.Notify();
}

base::CallbackListSubscription SpaceTheme::RegisterChangedCallback(
    base::RepeatingClosure callback) {
  return changed_callbacks_.Add(std::move(callback));
}

std::string SpaceTheme::ToSessionValue() const {
  return SpaceColorToSavedValue(color_);
}

void SpaceTheme::RestoreFromSessionValue(std::string_view value) {
  if (const std::optional<SpaceColor> color = SpaceColorFromSavedValue(value)) {
    SetColor(color);
  }
}

std::optional<SpaceWash> SpaceTheme::GetWash(SkColor frame_color) const {
  if (!color_) {
    return std::nullopt;
  }
  return GetSpaceWash(*color_, frame_color);
}

void SpaceTheme::ApplyTo(ui::ColorProviderKey& key) const {
  // A custom theme would paint over the color of the space.
  key.custom_theme = nullptr;
  // A space without a color is neutral, whatever the theme of its profile.
  if (!color_) {
    key.user_color_source = ui::ColorProviderKey::UserColorSource::kGrayscale;
    return;
  }
  // Free here: only a web app has one, and its window sets it after this.
  key.app_controller = SpaceColorMixer::GetFor(*color_);
  key.user_color = GetSeedColor(*color_);
  key.user_color_source = ui::ColorProviderKey::UserColorSource::kAccent;
  key.scheme_variant = ui::ColorProviderKey::SchemeVariant::kFidelity;
}
