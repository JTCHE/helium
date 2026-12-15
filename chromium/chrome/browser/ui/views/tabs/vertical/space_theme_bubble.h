// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_THEME_BUBBLE_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_THEME_BUBBLE_H_

#include <memory>
#include <optional>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/timer/timer.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/widget/widget.h"

class BrowserWindowInterface;
class DefaultSpaceColorButton;
class SpaceColorGrid;

namespace ui {
class Event;
}  // namespace ui

// Picks the color of a space from a grid of hues and intensities, or none, so
// that the space keeps the theme of its profile. The window takes each change
// while the bubble is open. The caller owns both the bubble and its widget,
// which it gets from Show(), and destroys the widget first.
class SpaceThemeBubble : public views::BubbleDialogDelegate {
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

  // Escape puts back the color the space had when the bubble opened; any
  // other way of closing keeps the new color.
  void OnBubbleCloseRequested(views::Widget::ClosedReason reason);

  void OnColorPicked(const SpaceColor& color);
  void OnDefaultPressed(const ui::Event& event);

  // Every change re-themes the whole window, so changes made while dragging
  // reach the window at most once a frame or so.
  void ScheduleApply();
  void Apply();

  // Saves the color with the window, so that it is restored with the session.
  void SaveToSession();

  const base::WeakPtr<BrowserWindowInterface> space_;

  std::optional<SpaceColor> color_;
  // The color when the bubble opened.
  const std::optional<SpaceColor> original_color_;

  base::OnceClosure close_callback_;
  base::OneShotTimer apply_timer_;

  // Null once the widget closes.
  raw_ptr<SpaceColorGrid> grid_ = nullptr;
  raw_ptr<DefaultSpaceColorButton> default_button_ = nullptr;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_THEME_BUBBLE_H_
