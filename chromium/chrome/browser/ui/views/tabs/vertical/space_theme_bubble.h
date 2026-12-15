// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_THEME_BUBBLE_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_THEME_BUBBLE_H_

#include <memory>
#include <optional>
#include <vector>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/timer/timer.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/slider.h"
#include "ui/views/widget/widget.h"

class BrowserWindowInterface;
class HueSlider;
class SpaceColorSwatch;

// Picks the color of a space: none, so that it keeps the theme of its
// profile, one of a few swatches, or any hue on a slider. The window takes
// each change while the bubble is open. The caller owns both the bubble and
// its widget, which it gets from Show(), and destroys the widget first.
class SpaceThemeBubble : public views::BubbleDialogDelegate,
                         public views::SliderListener {
 public:
  SpaceThemeBubble(views::View* anchor_view, BrowserWindowInterface* space);
  SpaceThemeBubble(const SpaceThemeBubble&) = delete;
  SpaceThemeBubble& operator=(const SpaceThemeBubble&) = delete;
  ~SpaceThemeBubble() override;

  // Shows the bubble. Its widget asks `close_callback` to destroy it.
  std::unique_ptr<views::Widget> Show(base::OnceClosure close_callback);

 private:
  // views::WidgetDelegate:
  void WindowClosing() override;

  // views::SliderListener:
  void SliderValueChanged(views::Slider* sender,
                          float value,
                          float old_value,
                          views::SliderChangeReason reason) override;

  // Escape puts back the color the space had when the bubble opened; any
  // other way of closing keeps the new color.
  void OnBubbleCloseRequested(views::Widget::ClosedReason reason);

  void OnSwatchPressed(std::optional<float> hue);
  // Rings the swatch of the hue, if any.
  void UpdateSwatches();

  // Every change re-themes the whole window, so changes made while dragging
  // reach the window at most once a frame or so.
  void ScheduleApply();
  void Apply();

  // Saves the color with the window, so that it is restored with the session.
  void SaveToSession();

  const base::WeakPtr<BrowserWindowInterface> space_;

  std::optional<float> hue_;
  // The hue when the bubble opened.
  const std::optional<float> original_hue_;

  base::OnceClosure close_callback_;
  base::OneShotTimer apply_timer_;

  // Null once the widget closes.
  raw_ptr<HueSlider> hue_slider_ = nullptr;
  std::vector<raw_ptr<SpaceColorSwatch>> swatches_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_THEME_BUBBLE_H_
