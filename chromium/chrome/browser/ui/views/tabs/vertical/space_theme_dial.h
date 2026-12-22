// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_THEME_DIAL_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_THEME_DIAL_H_

#include <optional>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "chrome/browser/ui/spaces/space_color.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/views/view.h"

class SpaceKnob;
class SpaceSwatchRow;

// Picks the color of a space: a card with a swatch for each theme, and under it
// a panel with the knob of the level, which shows the wash of the color. Both
// float: the view paints their shadows, and a press between them closes. The
// look is that of the Dia browser.
class SpaceThemeDial : public views::View {
  METADATA_HEADER(SpaceThemeDial, views::View)

 public:
  // Runs with the picked color, or with no color for the neutral theme.
  using PickedCallback =
      base::RepeatingCallback<void(std::optional<SpaceColor>)>;

  // The dial starts at `color`.
  SpaceThemeDial(std::optional<SpaceColor> color,
                 PickedCallback picked_callback);
  SpaceThemeDial(const SpaceThemeDial&) = delete;
  SpaceThemeDial& operator=(const SpaceThemeDial&) = delete;
  ~SpaceThemeDial() override;

  // The room for the shadows around the card and the panel.
  static gfx::Insets GetShadowMargins();

  // views::View:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;
  void Layout(PassKey) override;
  void OnPaint(gfx::Canvas* canvas) override;
  bool OnMousePressed(const ui::MouseEvent& event) override;

 private:
  void OnThemePicked(SpaceColorTheme theme);
  void OnLevelPicked(int level);
  void Pick(const SpaceColor& color);

  const PickedCallback picked_callback_;
  // Neutral keeps the level, for the next theme.
  SpaceColor color_;

  raw_ptr<SpaceSwatchRow> swatches_ = nullptr;
  raw_ptr<SpaceKnob> knob_ = nullptr;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_THEME_DIAL_H_
