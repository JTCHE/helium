// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICON_BUBBLE_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICON_BUBBLE_H_

#include <memory>
#include <string>

#include "base/functional/callback.h"
#include "base/memory/weak_ptr.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/widget/widget.h"

class BrowserWindowInterface;

// Picks the icon of a space from a grid, or none, so that the space shows its
// color as a dot. A pick applies and closes the bubble. The caller owns both
// the bubble and its widget, which it gets from Show(), and destroys the
// widget first.
class SpaceIconBubble : public views::BubbleDialogDelegate {
 public:
  SpaceIconBubble(views::View* anchor_view, BrowserWindowInterface* space);
  SpaceIconBubble(const SpaceIconBubble&) = delete;
  SpaceIconBubble& operator=(const SpaceIconBubble&) = delete;
  ~SpaceIconBubble() override;

  // Shows the bubble. Its widget asks `close_callback` to destroy it.
  std::unique_ptr<views::Widget> Show(base::OnceClosure close_callback);

 private:
  // views::WidgetDelegate:
  void OnWidgetInitialized() override;

  void OnBubbleCloseRequested(views::Widget::ClosedReason reason);
  void OnIconPicked(std::string icon);

  const base::WeakPtr<BrowserWindowInterface> space_;
  base::OnceClosure close_callback_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICON_BUBBLE_H_
