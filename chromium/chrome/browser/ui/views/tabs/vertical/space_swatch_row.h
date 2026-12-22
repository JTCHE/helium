// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWATCH_ROW_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWATCH_ROW_H_

#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "chrome/browser/ui/spaces/space_color.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/layout/box_layout_view.h"

class SpaceSwatch;

// The themes of a space, as a group of radio buttons: one stop for Tab, and the
// arrow keys move the selection. The card behind it belongs to the parent.
class SpaceSwatchRow : public views::BoxLayoutView {
  METADATA_HEADER(SpaceSwatchRow, views::BoxLayoutView)

 public:
  // Runs with the theme the user picks.
  using ThemeCallback = base::RepeatingCallback<void(SpaceColorTheme)>;

  explicit SpaceSwatchRow(ThemeCallback theme_callback);
  SpaceSwatchRow(const SpaceSwatchRow&) = delete;
  SpaceSwatchRow& operator=(const SpaceSwatchRow&) = delete;
  ~SpaceSwatchRow() override;

  // Selects `theme`, without telling the callback.
  void SetTheme(SpaceColorTheme theme, bool animate);

 private:
  // Picks the swatch `step` places after the selected one, around the ends.
  void Step(int step);

  const ThemeCallback theme_callback_;
  std::vector<raw_ptr<SpaceSwatch>> swatches_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWATCH_ROW_H_
