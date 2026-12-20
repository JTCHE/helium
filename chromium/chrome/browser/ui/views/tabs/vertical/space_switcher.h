// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_

#include <memory>
#include <vector>

#include "base/memory/raw_ptr.h"
#include "build/build_config.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "chrome/browser/ui/browser_window/public/browser_collection_observer.h"
#include "chrome/browser/ui/browser_window/public/global_browser_collection.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/context_menu_controller.h"
#include "ui/views/layout/box_layout_view.h"

class BrowserWindowInterface;
class SpaceMenu;

// A dot in its color for every space in the window of `browser`, which shows
// the space when pressed, moves it when dragged along the others, and names
// it, colors it, gives it another profile or deletes it from its context menu.
// The dot of the space of `browser` is highlighted. A last button opens the
// menu to make a new space or a new tab.
class SpaceSwitcher : public views::BoxLayoutView,
                      public views::ContextMenuController,
                      public BrowserCollectionObserver {
  METADATA_HEADER(SpaceSwitcher, views::BoxLayoutView)

 public:
  // The corner radius of a window: 8 on Windows 11.
  // ponytail: one value per platform; read it from the system if it varies.
  static constexpr int kWindowCornerRadius = BUILDFLAG(IS_MAC) ? 10 : 8;
  // The gap from the bar to the bottom of the window.
  static constexpr int kBarInset = 4;
  // The size of a button of the bar, at full width.
  static int GetButtonSize();

  // In the narrow rail the bar has no "+": the peek that opens under the
  // pointer shows it at the far end of the row, and a "+" in the rail would
  // jump away from the pointer. New spaces come from the peek.
  void SetNarrow(bool narrow);

  explicit SpaceSwitcher(BrowserWindowInterface* browser);
  SpaceSwitcher(const SpaceSwitcher&) = delete;
  SpaceSwitcher& operator=(const SpaceSwitcher&) = delete;
  ~SpaceSwitcher() override;

  // A dot being dragged takes the place of the dots the pointer passed, at
  // `point` in the coordinates of the switcher. The space moves when the dot
  // is dropped.
  void OnSpaceDragged(views::View* button, const gfx::Point& point);
  void OnSpaceDropped(views::View* button);

  // Opens the menu to make a new space or a new tab at `button`.
  void ShowNewItemMenu(views::View* button);

  // Shows the current names of the spaces in the marks and tooltips.
  void UpdateNames();

  // Opens the menu of the spaces that do not fit in the row, at `button`.
  void ShowHiddenSpaces(views::View* button);

 private:
  // views::View:
  void VisibilityChanged(views::View* starting_from, bool is_visible) override;
  void OnBoundsChanged(const gfx::Rect& previous_bounds) override;

  // views::ContextMenuController:
  void ShowContextMenuForViewImpl(
      views::View* source,
      const gfx::Point& point,
      ui::mojom::MenuSourceType source_type) override;

  // BrowserCollectionObserver:
  void OnBrowserCreated(BrowserWindowInterface* browser) override;
  void OnBrowserClosed(BrowserWindowInterface* browser) override;

  // Makes the buttons again, for the spaces the window has now.
  void UpdateButtons();
  // A closing space leaves the window after it tells observers, so the
  // buttons are made again once it has left.
  void ScheduleUpdateButtons();
  // Shows the space buttons that fit in the row, and the overflow button
  // when some do not.
  void UpdateOverflow();

  const raw_ptr<BrowserWindowInterface> browser_;

  // The space of each dot, in the order of the dots.
  std::vector<base::WeakPtr<BrowserWindowInterface>> spaces_;

  // The buttons after the space buttons.
  raw_ptr<views::View> overflow_button_ = nullptr;
  raw_ptr<views::View> new_space_button_ = nullptr;
  bool narrow_ = false;
  // The indexes of the spaces that do not fit in the row.
  std::vector<size_t> hidden_spaces_;

  // The open menu, of a space or of the new item button.
  std::unique_ptr<SpaceMenu> menu_;

  base::ScopedObservation<GlobalBrowserCollection, BrowserCollectionObserver>
      browser_collection_observation_{this};
  base::WeakPtrFactory<SpaceSwitcher> weak_ptr_factory_{this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_
