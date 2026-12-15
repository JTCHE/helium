// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/browser_spaces.h"

#include <algorithm>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_avatar_icon_util.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/create_browser_window.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"
#include "chrome/browser/ui/window_metadata/window_metadata_controller.h"
#include "ui/base/models/image_model.h"

namespace spaces {

namespace {

constexpr int kSpaceIconSize = 16;

// The profile entry of `space`, or null for a profile that has none, such as
// an off-the-record profile.
ProfileAttributesEntry* GetProfileEntry(BrowserWindowInterface* space) {
  return g_browser_process->profile_manager()
      ->GetProfileAttributesStorage()
      .GetProfileAttributesWithPath(space->GetProfile()->GetPath());
}

// Shows the space `offset` places away from the space of `browser`.
void SelectSpace(BrowserWindowInterface* browser, int offset) {
  BrowserView* const browser_view =
      BrowserView::GetBrowserViewForBrowser(browser);
  if (!browser_view) {
    return;
  }

  const std::vector<BrowserView*> space_views =
      browser_view->browser_widget()->GetBrowserViews();
  const int space_count = static_cast<int>(space_views.size());
  const int index = std::ranges::find(space_views, browser_view) -
                    space_views.begin();
  const int target_index =
      ((index + offset) % space_count + space_count) % space_count;
  ShowSpace(space_views[target_index]->browser());
}

void OpenSpace(base::WeakPtr<BrowserWindowInterface> browser,
               Profile* profile) {
  // The window may have closed while the profile loaded.
  if (!browser || !profile) {
    return;
  }

  BrowserWindowCreateParams params(*profile, /*from_user_gesture=*/true);
  params.space_window_browser = browser.get();
  BrowserWindowInterface* const space = CreateBrowserWindow(std::move(params));
  chrome::NewTab(space, NewTabTypes::kNewTabCommand);
  space->GetWindow()->Show();
}

}  // namespace

void NewSpace(BrowserWindowInterface* browser) {
  OpenSpace(browser->GetWeakPtr(), browser->GetProfile());
}

void NewSpaceWithProfile(BrowserWindowInterface* browser,
                         const base::FilePath& profile_path) {
  g_browser_process->profile_manager()->LoadProfileByPath(
      profile_path, /*incognito=*/false,
      base::BindOnce(&OpenSpace, browser->GetWeakPtr()));
}

void ShowSpaceWithProfile(BrowserWindowInterface* browser,
                          const base::FilePath& profile_path) {
  for (BrowserWindowInterface* space : GetSpaces(browser)) {
    if (space->GetProfile()->GetPath() == profile_path) {
      ShowSpace(space);
      return;
    }
  }
  NewSpaceWithProfile(browser, profile_path);
}

void SelectNextSpace(BrowserWindowInterface* browser) {
  SelectSpace(browser, 1);
}

void SelectPreviousSpace(BrowserWindowInterface* browser) {
  SelectSpace(browser, -1);
}

std::vector<BrowserWindowInterface*> GetSpaces(
    BrowserWindowInterface* browser) {
  std::vector<BrowserWindowInterface*> spaces;
  BrowserView* const browser_view =
      BrowserView::GetBrowserViewForBrowser(browser);
  if (!browser_view) {
    return spaces;
  }

  for (BrowserView* space_view :
       browser_view->browser_widget()->GetBrowserViews()) {
    spaces.push_back(space_view->browser());
  }
  return spaces;
}

void ShowSpace(BrowserWindowInterface* space) {
  BrowserView::GetBrowserViewForBrowser(space)->Activate();
}

std::u16string GetSpaceName(BrowserWindowInterface* space) {
  const std::string& user_title =
      WindowMetadataController::From(space)->user_title();
  if (!user_title.empty()) {
    return base::UTF8ToUTF16(user_title);
  }

  ProfileAttributesEntry* const entry = GetProfileEntry(space);
  return entry ? entry->GetName() : std::u16string();
}

ui::ImageModel GetSpaceIcon(BrowserWindowInterface* space) {
  ProfileAttributesEntry* const entry = GetProfileEntry(space);
  if (!entry) {
    return ui::ImageModel();
  }
  return ui::ImageModel::FromImage(profiles::GetSizedAvatarIcon(
      entry->GetAvatarIcon(kSpaceIconSize), kSpaceIconSize, kSpaceIconSize,
      profiles::SHAPE_CIRCLE));
}

}  // namespace spaces
