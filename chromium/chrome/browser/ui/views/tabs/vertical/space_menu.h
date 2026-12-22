// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_MENU_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_MENU_H_

#include <memory>
#include <utility>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/callback.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "ui/base/mojom/menu_source_type.mojom-forward.h"
#include "ui/menus/simple_menu_model.h"
#include "ui/views/controls/menu/menu_types.h"
#include "ui/views/view.h"
#include "ui/views/view_observer.h"

class BrowserWindowInterface;

namespace gfx {
class Rect;
}  // namespace gfx

namespace views {
class BubbleDialogDelegate;
class MenuRunner;
class View;
class Widget;
}  // namespace views

// The menu of a space: rename it, pick its color, give it another profile or
// delete it. The menu of the sidebar has these options in a submenu, and adds
// a new space and a new tab. The theme bubble opens at `anchor`.
class SpaceMenu : public ui::SimpleMenuModel::Delegate,
                  public views::ViewObserver {
 public:
  enum class Kind {
    // The options of the space.
    kSpace,
    // A submenu with the options of the space, then a new space and a new
    // tab, for a right click on the sidebar.
    kSidebar,
    // A new space and a new tab, for the new item button.
    kNewItem,
    // The spaces given to `set_hidden_spaces`, which do not fit in the bar.
    kHiddenSpaces,
  };

  SpaceMenu(BrowserWindowInterface* space, views::View* anchor, Kind kind);
  SpaceMenu(const SpaceMenu&) = delete;
  SpaceMenu& operator=(const SpaceMenu&) = delete;
  ~SpaceMenu() override;

  void Run(const gfx::Rect& bounds,
           views::MenuAnchorPosition anchor_position,
           ui::mojom::MenuSourceType source_type);

  // True while the menu runs or a picker it opened is open.
  bool IsShowing() const;

  // Runs after the menu closes, with or without a pick, and after a picker
  // closes. A pick may have opened a picker, so read `IsShowing()` in it. Set
  // it before `Run()`. It must not destroy this menu.
  void set_closed_callback(base::RepeatingClosure callback) {
    closed_callback_ = std::move(callback);
  }

  // The indexes of the spaces, in the window's order, that the bar hides.
  void set_hidden_spaces(std::vector<size_t> indexes) {
    hidden_spaces_ = std::move(indexes);
  }

  // Opens the color picker or the icon picker of the space at the anchor.
  void ShowThemeBubble();
  void ShowIconBubble();
  void OnBubbleClosed();

 private:
  // views::ViewObserver:
  // The bubble closes while its anchor is still in the widget: closed later,
  // it hands the anchor back its highlight with no colors to draw it.
  void OnViewRemovedFromWidget(views::View* view) override;
  void OnViewIsDeleting(views::View* view) override;

  // ui::SimpleMenuModel::Delegate:
  void ExecuteCommand(int command_id, int event_flags) override;
  bool IsCommandIdEnabled(int command_id) const override;
  bool IsCommandIdChecked(int command_id) const override;

  // Fills the menus, which list the profiles there are now.
  void Build();
  void AddSpaceOptions(ui::SimpleMenuModel& model);
  // Adds a check item for every profile to `model`. Returns false if there is
  // one profile only, which leaves nothing to pick.
  bool AddProfiles(ui::SimpleMenuModel& model);

  const base::WeakPtr<BrowserWindowInterface> space_;
  const raw_ptr<views::View> anchor_;
  const Kind kind_;

  ui::SimpleMenuModel menu_model_{this};
  ui::SimpleMenuModel options_menu_model_{this};
  ui::SimpleMenuModel profile_menu_model_{this};
  ui::SimpleMenuModel archive_menu_model_{this};
  // The profiles the space can take, in the order of the profile menu.
  std::vector<base::FilePath> profile_paths_;
  std::vector<size_t> hidden_spaces_;
  // The spaces the hidden spaces menu lists, in its order. Spaces may open or
  // close while the menu is open.
  std::vector<base::WeakPtr<BrowserWindowInterface>> listed_spaces_;
  base::RepeatingClosure closed_callback_;
  std::unique_ptr<views::MenuRunner> menu_runner_;

  // The widget goes before the bubble, which is its delegate.
  std::unique_ptr<views::BubbleDialogDelegate> bubble_;
  std::unique_ptr<views::Widget> bubble_widget_;
  base::ScopedObservation<views::View, views::ViewObserver> anchor_observation_{
      this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_MENU_H_
