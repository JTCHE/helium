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
#include "chrome/browser/ui/spaces/space_color.h"
#include "chrome/browser/ui/spaces/space_wash.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/base/unowned_user_data/scoped_unowned_user_data.h"

class BrowserWindowInterface;

namespace ui {
struct ColorProviderKey;
}  // namespace ui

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
  // always shows. `is_shown` is the space of the window, whose mark stands out.
  static SkColor GetMarkColor(const SpaceColor& color,
                              SkColor background,
                              bool is_shown);

  // Never neutral, which is no color.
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

  // The wash of the color over `frame_color`, which must be opaque, or nullopt
  // for a space without a color.
  std::optional<SpaceWash> GetWash(SkColor frame_color) const;

  // Themes the window from the color, if the space has one.
  void ApplyTo(ui::ColorProviderKey& key) const;

 private:
  std::optional<SpaceColor> color_;
  std::string icon_;

  base::RepeatingClosureList changed_callbacks_;
  ui::ScopedUnownedUserData<SpaceTheme> scoped_unowned_user_data_;
};

#endif  // CHROME_BROWSER_UI_SPACES_SPACE_THEME_H_
