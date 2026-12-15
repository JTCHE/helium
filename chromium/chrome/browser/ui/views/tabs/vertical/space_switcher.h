// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_

#include <memory>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/menus/simple_menu_model.h"
#include "ui/views/context_menu_controller.h"
#include "ui/views/layout/box_layout_view.h"

class BrowserWindowInterface;
class SpaceThemeBubble;

namespace views {
class MenuRunner;
class Widget;
}  // namespace views

// A button for every space in the window of `browser`, which shows the space
// when pressed, and names it or edits its theme from its context menu. The
// button of the space of `browser` is highlighted. Empty while the window has a
// single space.
class SpaceSwitcher : public views::BoxLayoutView,
                      public views::ContextMenuController,
                      public ui::SimpleMenuModel::Delegate {
  METADATA_HEADER(SpaceSwitcher, views::BoxLayoutView)

 public:
  explicit SpaceSwitcher(BrowserWindowInterface* browser);
  SpaceSwitcher(const SpaceSwitcher&) = delete;
  SpaceSwitcher& operator=(const SpaceSwitcher&) = delete;
  ~SpaceSwitcher() override;

 private:
  // views::View:
  void VisibilityChanged(views::View* starting_from, bool is_visible) override;

  // views::ContextMenuController:
  void ShowContextMenuForViewImpl(
      views::View* source,
      const gfx::Point& point,
      ui::mojom::MenuSourceType source_type) override;

  // ui::SimpleMenuModel::Delegate:
  void ExecuteCommand(int command_id, int event_flags) override;

  // The spaces of the window change only while another space is shown, so
  // the buttons are made again each time this space is shown.
  void UpdateButtons();

  const raw_ptr<BrowserWindowInterface> browser_;

  // The space of each button, in the order of the buttons.
  std::vector<base::WeakPtr<BrowserWindowInterface>> spaces_;

  // The button and the space the context menu is open for.
  raw_ptr<views::View> menu_button_ = nullptr;
  base::WeakPtr<BrowserWindowInterface> menu_space_;
  ui::SimpleMenuModel menu_model_{this};
  std::unique_ptr<views::MenuRunner> menu_runner_;

  // The widget goes before the bubble, which is its delegate.
  std::unique_ptr<SpaceThemeBubble> theme_bubble_;
  std::unique_ptr<views::Widget> theme_bubble_widget_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_
