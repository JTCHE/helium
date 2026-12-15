// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_theme.h"

#include <cmath>
#include <utility>

#include "base/strings/string_number_conversions.h"
#include "base/strings/stringprintf.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "ui/color/color_provider_key.h"

DEFINE_USER_DATA(SpaceTheme);

namespace {

// Every hue is themed at the same saturation and value, so that all of them
// look as bright as each other.
constexpr float kSaturation = 0.6f;
constexpr float kValue = 0.9f;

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
SkColor SpaceTheme::GetColor(float hue) {
  const SkScalar hue_saturation_value[] = {hue, kSaturation, kValue};
  return SkHSVToColor(hue_saturation_value);
}

void SpaceTheme::SetHue(std::optional<float> hue) {
  if (hue) {
    hue = std::fmod(std::fmod(*hue, 360.0f) + 360.0f, 360.0f);
  }
  if (hue == hue_) {
    return;
  }
  hue_ = hue;
  changed_callbacks_.Notify();
}

base::CallbackListSubscription SpaceTheme::RegisterChangedCallback(
    base::RepeatingClosure callback) {
  return changed_callbacks_.Add(std::move(callback));
}

std::string SpaceTheme::ToSessionValue() const {
  return hue_ ? base::StringPrintf("%.1f", *hue_) : std::string();
}

void SpaceTheme::RestoreFromSessionValue(std::string_view value) {
  double hue = 0;
  if (base::StringToDouble(value, &hue)) {
    SetHue(static_cast<float>(hue));
  }
}

void SpaceTheme::ApplyTo(ui::ColorProviderKey& key) const {
  if (!hue_) {
    return;
  }
  key.user_color = GetColor(*hue_);
  key.user_color_source = ui::ColorProviderKey::UserColorSource::kAccent;
  key.scheme_variant = ui::ColorProviderKey::SchemeVariant::kTonalSpot;
  // A custom theme would paint over the color of the space.
  key.custom_theme = nullptr;
}
