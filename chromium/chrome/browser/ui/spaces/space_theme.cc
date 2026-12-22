// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_theme.h"

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

#include "base/strings/string_number_conversions.h"
#include "base/strings/string_split.h"
#include "base/strings/stringprintf.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "third_party/material_color_utilities/src/cpp/cam/hct.h"
#include "ui/color/color_provider_key.h"
#include "ui/gfx/color_utils.h"

DEFINE_USER_DATA(SpaceTheme);

namespace {

// The chroma of the seed color at the low end of the intensity. At the high
// end, it is the most the screen shows for the hue, which differs from hue to
// hue. The palette keeps the chroma, see
// ui::ColorProviderKey::SchemeVariant::kFidelity.
constexpr double kMinimumChroma = 16.0;
// More than any hue reaches, so that a color made with it is as vivid as its
// hue gets.
constexpr double kUnreachableChroma = 200.0;
// The tone of the seed color, which the palette does not keep. It only shows
// the color in a picker, so it is the same for every hue, and the colors of the
// picker differ only in hue and chroma.
constexpr double kSeedTone = 65.0;
// The tones of a mark on a light and on a dark background. A background nearer
// to the middle moves the tone further away from it, in steps.
constexpr double kMarkToneOnLight = 40.0;
constexpr double kMarkToneOnDark = 80.0;
constexpr double kMarkToneStep = 5.0;
// The intensity of a color saved before colors had one, which matches how
// those colors looked.
constexpr float kSavedHueIntensity = 0.4f;

SkColor GetColorWithTone(const SpaceColor& color, double tone) {
  const double maximum_chroma =
      material_color_utilities::Hct(color.hue, kUnreachableChroma, tone)
          .get_chroma();
  const double chroma =
      kMinimumChroma + (maximum_chroma - kMinimumChroma) * color.intensity;
  return material_color_utilities::Hct(color.hue, chroma, tone).ToInt();
}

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
  return GetColorWithTone(color, kSeedTone);
}

// static
SkColor SpaceTheme::GetMarkColor(const SpaceColor& color, SkColor background) {
  const bool on_dark = color_utils::IsDark(background);
  const double tone_step = on_dark ? kMarkToneStep : -kMarkToneStep;
  double tone = on_dark ? kMarkToneOnDark : kMarkToneOnLight;
  SkColor mark_color = GetColorWithTone(color, tone);
  while (tone > 0.0 && tone < 100.0 &&
         color_utils::GetContrastRatio(mark_color, background) <
             color_utils::kMinimumVisibleContrastRatio) {
    tone += tone_step;
    mark_color = GetColorWithTone(color, tone);
  }
  return mark_color;
}

void SpaceTheme::SetColor(std::optional<SpaceColor> color) {
  if (color) {
    color->hue = std::fmod(std::fmod(color->hue, 360.0f) + 360.0f, 360.0f);
    color->intensity = std::clamp(color->intensity, 0.0f, 1.0f);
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
  return color_ ? base::StringPrintf("%.1f %.3f", color_->hue,
                                     color_->intensity)
                : std::string();
}

void SpaceTheme::RestoreFromSessionValue(std::string_view value) {
  const std::vector<std::string_view> parts = base::SplitStringPiece(
      value, " ", base::TRIM_WHITESPACE, base::SPLIT_WANT_NONEMPTY);
  double hue = 0;
  double intensity = kSavedHueIntensity;
  if (parts.empty() || parts.size() > 2 ||
      !base::StringToDouble(parts[0], &hue) ||
      (parts.size() == 2 && !base::StringToDouble(parts[1], &intensity))) {
    return;
  }
  SetColor(SpaceColor{static_cast<float>(hue), static_cast<float>(intensity)});
}

void SpaceTheme::ApplyTo(ui::ColorProviderKey& key) const {
  // A custom theme would paint over the color of the space.
  key.custom_theme = nullptr;
  // A space without a color is neutral, whatever the theme of its profile.
  if (!color_) {
    key.user_color_source = ui::ColorProviderKey::UserColorSource::kGrayscale;
    return;
  }
  key.user_color = GetSeedColor(*color_);
  key.user_color_source = ui::ColorProviderKey::UserColorSource::kAccent;
  key.scheme_variant = ui::ColorProviderKey::SchemeVariant::kFidelity;
}
