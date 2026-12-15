// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/shared/new_space_menu_model.h"

#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_avatar_icon_util.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "ui/base/models/image_model.h"

namespace {

constexpr int kAvatarSize = 16;

// The root of a views menu has command id 0, so the items count from 1.
constexpr int kFirstCommandId = 1;

}  // namespace

NewSpaceMenuModel::NewSpaceMenuModel(BrowserWindowInterface* browser)
    : ui::SimpleMenuModel(this), browser_(browser) {
  ProfileAttributesStorage& storage =
      g_browser_process->profile_manager()->GetProfileAttributesStorage();
  for (ProfileAttributesEntry* entry :
       storage.GetAllProfilesAttributesSortedForDisplay()) {
    if (entry->IsOmitted()) {
      continue;
    }

    const int command_id =
        kFirstCommandId + static_cast<int>(profile_paths_.size());
    profile_paths_.push_back(entry->GetPath());
    AddItemWithIcon(command_id, entry->GetName(),
                    ui::ImageModel::FromImage(profiles::GetSizedAvatarIcon(
                        entry->GetAvatarIcon(kAvatarSize), kAvatarSize,
                        kAvatarSize, profiles::SHAPE_CIRCLE)));
  }
}

NewSpaceMenuModel::~NewSpaceMenuModel() = default;

void NewSpaceMenuModel::ExecuteCommand(int command_id, int event_flags) {
  spaces::NewSpaceWithProfile(browser_,
                              profile_paths_[command_id - kFirstCommandId]);
}
