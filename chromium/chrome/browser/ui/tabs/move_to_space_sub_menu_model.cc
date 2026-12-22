// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/tabs/move_to_space_sub_menu_model.h"

#include <algorithm>
#include <utility>

#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "ui/base/models/image_model.h"

MoveToSpaceSubMenuModel::MoveToSpaceSubMenuModel(
    BrowserWindowInterface* browser,
    std::vector<tabs::TabHandle> tabs)
    : ui::SimpleMenuModel(this), tabs_(std::move(tabs)) {
  for (BrowserWindowInterface* space : spaces::GetSpaces(browser)) {
    if (space == browser) {
      continue;
    }
    AddItemWithIcon(kMinMoveToSpaceCommandId + static_cast<int>(spaces_.size()),
                    spaces::GetSpaceName(space), spaces::GetSpaceIcon(space));
    // The user wrote the name: an "&" in it is no mnemonic.
    SetMayHaveMnemonicsAt(GetItemCount() - 1, false);
    spaces_.push_back(space->GetWeakPtr());
  }
}

MoveToSpaceSubMenuModel::~MoveToSpaceSubMenuModel() = default;

// static
bool MoveToSpaceSubMenuModel::ShouldShowSubmenu(
    BrowserWindowInterface* browser,
    const std::vector<tabs::TabHandle>& tabs) {
  const bool has_pinned_tab =
      std::ranges::any_of(tabs, [](tabs::TabHandle handle) {
        const tabs::TabInterface* const tab = handle.Get();
        return tab && tab->IsPinned();
      });
  return browser && !has_pinned_tab && spaces::GetSpaces(browser).size() > 1;
}

void MoveToSpaceSubMenuModel::ExecuteCommand(int command_id, int event_flags) {
  BrowserWindowInterface* const space =
      spaces_[command_id - kMinMoveToSpaceCommandId].get();
  if (space) {
    spaces::MoveTabsToSpace(tabs_, space);
  }
}
