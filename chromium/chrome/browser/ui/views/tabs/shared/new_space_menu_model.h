// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_SHARED_NEW_SPACE_MENU_MODEL_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_SHARED_NEW_SPACE_MENU_MODEL_H_

#include <vector>

#include "base/files/file_path.h"
#include "base/memory/raw_ptr.h"
#include "ui/menus/simple_menu_model.h"

class BrowserWindowInterface;

// Lists the profiles that a new space can open with, in the window of a
// browser.
class NewSpaceMenuModel : public ui::SimpleMenuModel,
                          public ui::SimpleMenuModel::Delegate {
 public:
  explicit NewSpaceMenuModel(BrowserWindowInterface* browser);
  NewSpaceMenuModel(const NewSpaceMenuModel&) = delete;
  NewSpaceMenuModel& operator=(const NewSpaceMenuModel&) = delete;
  ~NewSpaceMenuModel() override;

  // ui::SimpleMenuModel::Delegate:
  void ExecuteCommand(int command_id, int event_flags) override;

 private:
  raw_ptr<BrowserWindowInterface> browser_;

  // The profile of each item, in the order of the items.
  std::vector<base::FilePath> profile_paths_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_SHARED_NEW_SPACE_MENU_MODEL_H_
