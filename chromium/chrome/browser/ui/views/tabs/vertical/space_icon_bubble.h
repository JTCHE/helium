// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICON_BUBBLE_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICON_BUBBLE_H_

#include <array>
#include <memory>
#include <string>

#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/ui/views/tabs/vertical/space_emoji.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/textfield/textfield_controller.h"
#include "ui/views/widget/widget.h"

class BrowserWindowInterface;

namespace views {
class BoxLayoutView;
class Button;
class ScrollView;
class Textfield;
class View;
}  // namespace views

// Picks the icon of a space: an emoji, searched by name or browsed by
// category, or a monochrome icon. A segmented control switches between the
// two; a trash button removes the icon, so that the space shows its color as a
// dot. A pick applies and closes the bubble. The caller owns both the bubble
// and its widget, which it gets from Show(), and destroys the widget first.
class SpaceIconBubble : public views::BubbleDialogDelegate,
                        public views::TextfieldController {
 public:
  SpaceIconBubble(views::View* anchor_view, BrowserWindowInterface* space);
  SpaceIconBubble(const SpaceIconBubble&) = delete;
  SpaceIconBubble& operator=(const SpaceIconBubble&) = delete;
  ~SpaceIconBubble() override;

  // Shows the bubble. Its widget asks `close_callback` to destroy it.
  std::unique_ptr<views::Widget> Show(base::OnceClosure close_callback);

 private:
  // views::TextfieldController:
  void ContentsChanged(views::Textfield* sender,
                       const std::u16string& new_contents) override;
  bool HandleKeyEvent(views::Textfield* sender,
                      const ui::KeyEvent& key_event) override;

  void OnBubbleCloseRequested(views::Widget::ClosedReason reason);
  void OnIconPicked(std::string icon);
  // Shows the emoji page, or the icon page.
  void ShowEmoji(bool emoji);
  // Fills the emoji grid with the emoji whose name holds `query`.
  void FillEmojiGrid(const std::u16string& query);
  // Scrolls the emoji grid to the first emoji of `group`.
  void ScrollToGroup(int group);

  const base::WeakPtr<BrowserWindowInterface> space_;
  base::OnceClosure close_callback_;
  raw_ptr<views::Button> emoji_segment_ = nullptr;
  raw_ptr<views::Button> icon_segment_ = nullptr;
  raw_ptr<views::View> emoji_page_ = nullptr;
  raw_ptr<views::View> icon_page_ = nullptr;
  raw_ptr<views::Textfield> search_ = nullptr;
  raw_ptr<views::ScrollView> emoji_scroll_ = nullptr;
  raw_ptr<views::BoxLayoutView> emoji_grid_ = nullptr;
  raw_ptr<views::View> category_bar_ = nullptr;
  // The row of the grid where each group starts, or -1 when the grid holds
  // none of it.
  std::array<int, kSpaceEmojiGroupCount> group_rows_;
  // The grid row of the space's current emoji, or -1.
  int current_row_ = -1;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_ICON_BUBBLE_H_
