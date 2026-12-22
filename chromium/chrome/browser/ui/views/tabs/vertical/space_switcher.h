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
#include "third_party/skia/include/core/SkColor.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/base/mojom/menu_source_type.mojom-forward.h"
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

  // The height of the bar as the column of the narrow rail. It is never less
  // than the height of the row.
  int GetRailHeight() const;

  // Fits the column of the rail to `free_height`, the height that the tabs
  // leave. The tab strip calls it before each layout: the number of marks sets
  // the height of the bar, so a change after the layout would come too late.
  void SetFreeHeight(int free_height);

  explicit SpaceSwitcher(BrowserWindowInterface* browser);
  SpaceSwitcher(const SpaceSwitcher&) = delete;
  SpaceSwitcher& operator=(const SpaceSwitcher&) = delete;
  ~SpaceSwitcher() override;

  // A dot being dragged takes the place of the dots the pointer passed, at
  // `point` in the coordinates of the switcher. The space moves when the dot
  // is dropped.
  void OnSpaceDragged(views::View* button, const gfx::Point& point);
  void OnSpaceDropped(views::View* button);

  // Makes the buttons again when the spaces of the window differ from the
  // ones the bar shows. A closing space leaves the window after it tells
  // observers, so this waits for a task. An open menu, picker or drag keeps
  // the buttons as they are, and calls this when it ends.
  void ScheduleUpdateButtons();

  // The color of the frame behind the bar, with the wash of the shown space.
  SkColor GetFrameColor() const;

  // Opens the menu to make a new space or a new tab at `button`.
  void ShowNewItemMenu(views::View* button,
                       ui::mojom::MenuSourceType source_type);

  // Shows the current names of the spaces in the marks and tooltips.
  void UpdateNames();

  // Opens the menu of the spaces that do not fit in the bar, at `button`.
  void ShowHiddenSpaces(views::View* button,
                        ui::mojom::MenuSourceType source_type);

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
  // Same, only when the spaces changed and nothing uses the buttons.
  void UpdateButtonsIfNeeded();
  // Whether a menu or picker of the bar is open, or a mark is being dragged.
  bool IsInteracting() const;
  // Replaces the menu of the bar.
  void SetMenu(std::unique_ptr<SpaceMenu> menu);
  // Shows the space buttons that fit in the row or the column, and the
  // overflow button when some do not.
  void UpdateOverflow();
  // How many spaces the column of the rail shows. The overflow button takes
  // one more place when some do not fit.
  int GetRailSpaceCount() const;

  const raw_ptr<BrowserWindowInterface> browser_;

  // The space of each dot, in the order of the dots.
  std::vector<base::WeakPtr<BrowserWindowInterface>> spaces_;

  // The buttons after the space buttons.
  raw_ptr<views::View> overflow_button_ = nullptr;
  raw_ptr<views::View> new_space_button_ = nullptr;
  // Takes the free width of the row, so "+" sits at the far end.
  raw_ptr<views::View> new_space_spacer_ = nullptr;
  bool narrow_ = false;
  int free_height_ = 0;
  // The indexes of the spaces that do not fit in the bar.
  std::vector<size_t> hidden_spaces_;

  // The open menu, of a space or of the new item button.
  std::unique_ptr<SpaceMenu> menu_;

  base::ScopedObservation<GlobalBrowserCollection, BrowserCollectionObserver>
      browser_collection_observation_{this};
  base::WeakPtrFactory<SpaceSwitcher> weak_ptr_factory_{this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_
