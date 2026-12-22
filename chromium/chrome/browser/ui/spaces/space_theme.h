// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_SPACES_SPACE_THEME_H_
#define CHROME_BROWSER_UI_SPACES_SPACE_THEME_H_

#include <optional>
#include <string>
#include <string_view>

#include "base/callback_list.h"
#include "base/functional/callback_forward.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;

namespace ui {
struct ColorProviderKey;
}  // namespace ui

// The color of a space: a hue, in degrees, and an intensity, from 0, nearly
// gray, to 1, as vivid as the hue gets.
struct SpaceColor {
  float hue = 0;
  float intensity = 0;

  bool operator==(const SpaceColor&) const = default;
};

// The color of a space, which themes the window while it shows the space. A
// space without one keeps the theme of its profile.
class SpaceTheme {
 public:
  DECLARE_USER_DATA(SpaceTheme);

  // The key of the theme in the extra data of a saved window.
  static constexpr char kSessionKey[] = "space_theme";

  explicit SpaceTheme(BrowserWindowInterface& browser);
  SpaceTheme(const SpaceTheme&) = delete;
  SpaceTheme& operator=(const SpaceTheme&) = delete;
  ~SpaceTheme();

  static SpaceTheme* From(BrowserWindowInterface* browser);
  static const SpaceTheme* From(const BrowserWindowInterface* browser);

  // The color that the window is themed from for `color`, which also stands
  // for it in a picker.
  static SkColor GetSeedColor(const SpaceColor& color);

  // `color` for a mark painted on `background`, which must be opaque: darker
  // than a light background and lighter than a dark one, so that the mark
  // always shows.
  static SkColor GetMarkColor(const SpaceColor& color, SkColor background);

  std::optional<SpaceColor> color() const { return color_; }
  void SetColor(std::optional<SpaceColor> color);

  // The name of the icon of the space, which is empty for a space that shows
  // its color as a dot.
  const std::string& icon() const { return icon_; }
  void SetIcon(std::string icon);

  // Runs `callback` after every change of the color or the icon.
  base::CallbackListSubscription RegisterChangedCallback(
      base::RepeatingClosure callback);

  // The color as it is saved in a session, and back. A space without a color
  // saves an empty value.
  std::string ToSessionValue() const;
  void RestoreFromSessionValue(std::string_view value);

  // Themes the window from the color, if the space has one.
  void ApplyTo(ui::ColorProviderKey& key) const;

 private:
  std::optional<SpaceColor> color_;
  std::string icon_;

  base::RepeatingClosureList changed_callbacks_;
  ui::ScopedUnownedUserData<SpaceTheme> scoped_unowned_user_data_;
};

#endif  // CHROME_BROWSER_UI_SPACES_SPACE_THEME_H_
