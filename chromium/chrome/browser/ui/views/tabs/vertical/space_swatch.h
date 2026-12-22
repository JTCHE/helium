// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWATCH_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWATCH_H_

#include "base/functional/callback.h"
#include "chrome/browser/ui/spaces/space_color.h"
#include "chrome/browser/ui/views/tabs/vertical/space_transition.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/controls/button/button.h"

// A dot in the color of a theme, with a ring around it while it is selected.
// One radio button of a SpaceSwatchRow.
class SpaceSwatch : public views::Button {
  METADATA_HEADER(SpaceSwatch, views::Button)

 public:
  static constexpr int kDotSize = 20;
  // The view leaves room for the ring, so views next to each other put this
  // much between their dots.
  static constexpr int kDotSpacing = 10;
  static constexpr int kSize = kDotSize + kDotSpacing;

  // Runs with -1 or 1 when an arrow key asks for another swatch.
  using StepCallback = base::RepeatingCallback<void(int)>;

  SpaceSwatch(const SpaceColorThemeInfo& info,
              PressedCallback pressed_callback,
              StepCallback step_callback);
  SpaceSwatch(const SpaceSwatch&) = delete;
  SpaceSwatch& operator=(const SpaceSwatch&) = delete;
  ~SpaceSwatch() override;

  SpaceColorTheme theme() const { return info_.theme; }

  bool GetSelected() const;
  // The ring springs up if `animate` is set.
  void SetSelected(bool selected, bool animate);

  // views::Button:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;
  bool OnKeyPressed(const ui::KeyEvent& event) override;
  void StateChanged(ButtonState old_state) override;
  void PaintButtonContents(gfx::Canvas* canvas) override;

 protected:
  // views::Button:
  void UpdateAccessibleCheckedState() override;

 private:
  void PaintDot(gfx::Canvas* canvas);
  void PaintRing(gfx::Canvas* canvas);

  const SpaceColorThemeInfo info_;
  const StepCallback step_callback_;
  bool selected_ = false;

  SpaceTransition press_scale_;
  SpaceTransition ring_opacity_;
  SpaceTransition ring_scale_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWATCH_H_
