// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_

#include <memory>
#include <vector>

#include "base/files/file_path.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/ui/browser_window/public/browser_collection_observer.h"
#include "chrome/browser/ui/browser_window/public/global_browser_collection.h"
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

// A dot in its color for every space in the window of `browser`, which shows
// the space when pressed, moves it when dragged along the others, and names
// it, colors it, gives it another profile or closes it from its context menu.
// The dot of the space of `browser` is highlighted. A last button opens a new
// space with the profile of `browser`.
class SpaceSwitcher : public views::BoxLayoutView,
                      public views::ContextMenuController,
                      public ui::SimpleMenuModel::Delegate,
                      public BrowserCollectionObserver {
  METADATA_HEADER(SpaceSwitcher, views::BoxLayoutView)

 public:
  explicit SpaceSwitcher(BrowserWindowInterface* browser);
  SpaceSwitcher(const SpaceSwitcher&) = delete;
  SpaceSwitcher& operator=(const SpaceSwitcher&) = delete;
  ~SpaceSwitcher() override;

  // A dot being dragged takes the place of the dots the pointer passed, at
  // `point` in the coordinates of the switcher. The space moves when the dot
  // is dropped.
  void OnSpaceDragged(views::View* button, const gfx::Point& point);
  void OnSpaceDropped(views::View* button);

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
  bool IsCommandIdEnabled(int command_id) const override;
  bool IsCommandIdChecked(int command_id) const override;

  // BrowserCollectionObserver:
  void OnBrowserCreated(BrowserWindowInterface* browser) override;
  void OnBrowserClosed(BrowserWindowInterface* browser) override;

  // Makes the buttons again, for the spaces the window has now.
  void UpdateButtons();
  // A closing space leaves the window after it tells observers, so the
  // buttons are made again once it has left.
  void ScheduleUpdateButtons();

  const raw_ptr<BrowserWindowInterface> browser_;

  // The space of each dot, in the order of the dots.
  std::vector<base::WeakPtr<BrowserWindowInterface>> spaces_;

  // The button and the space the context menu is open for.
  raw_ptr<views::View> menu_button_ = nullptr;
  base::WeakPtr<BrowserWindowInterface> menu_space_;
  ui::SimpleMenuModel menu_model_{this};
  // The profiles the space can take, in the order of the profile menu.
  ui::SimpleMenuModel profile_menu_model_{this};
  std::vector<base::FilePath> profile_paths_;
  std::unique_ptr<views::MenuRunner> menu_runner_;

  // The widget goes before the bubble, which is its delegate.
  std::unique_ptr<SpaceThemeBubble> theme_bubble_;
  std::unique_ptr<views::Widget> theme_bubble_widget_;

  base::ScopedObservation<GlobalBrowserCollection, BrowserCollectionObserver>
      browser_collection_observation_{this};
  base::WeakPtrFactory<SpaceSwitcher> weak_ptr_factory_{this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_
