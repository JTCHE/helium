// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_TABS_MOVE_TO_SPACE_SUB_MENU_MODEL_H_
#define CHROME_BROWSER_UI_TABS_MOVE_TO_SPACE_SUB_MENU_MODEL_H_

#include <vector>

#include "base/memory/weak_ptr.h"
#include "components/tabs/public/tab_interface.h"
#include "ui/menus/simple_menu_model.h"

class BrowserWindowInterface;

// Lists the other spaces of the window of a browser, to move tabs to.
class MoveToSpaceSubMenuModel : public ui::SimpleMenuModel,
                                public ui::SimpleMenuModel::Delegate {
 public:
  // No other submenu of the tab context menu uses the ids from here on, see
  // TabMenuModel.
  static constexpr int kMinMoveToSpaceCommandId = 2301;

  MoveToSpaceSubMenuModel(BrowserWindowInterface* browser,
                          std::vector<tabs::TabHandle> tabs);
  MoveToSpaceSubMenuModel(const MoveToSpaceSubMenuModel&) = delete;
  MoveToSpaceSubMenuModel& operator=(const MoveToSpaceSubMenuModel&) = delete;
  ~MoveToSpaceSubMenuModel() override;

  // Whether `tabs` of `browser` can move to another space of its window. Pinned
  // tabs cannot: the spaces of a profile share them.
  static bool ShouldShowSubmenu(BrowserWindowInterface* browser,
                                const std::vector<tabs::TabHandle>& tabs);

  // ui::SimpleMenuModel::Delegate:
  void ExecuteCommand(int command_id, int event_flags) override;

 private:
  const std::vector<tabs::TabHandle> tabs_;

  // The space of each item, in the order of the items. A space may close while
  // the menu is open.
  std::vector<base::WeakPtr<BrowserWindowInterface>> spaces_;
};

#endif  // CHROME_BROWSER_UI_TABS_MOVE_TO_SPACE_SUB_MENU_MODEL_H_
