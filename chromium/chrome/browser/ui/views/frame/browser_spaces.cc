// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/browser_spaces.h"

#include <algorithm>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_avatar_icon_util.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/spaces/space_store.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"
#include "chrome/browser/ui/views/frame/space_config.h"
#include "chrome/browser/ui/window_metadata/window_metadata_controller.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/l10n/l10n_util.h"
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
  if (!browser || !profile || profile->IsOffTheRecord()) {
    return;
  }
  SpaceStore& store = GetSpaceStore();
  SpaceStore::Space space;
  space.profile = profile->GetBaseName().AsUTF8Unsafe();
  // A new space is named by its number, which stays when other spaces move.
  space.name = l10n_util::GetStringFUTF8(
      IDS_DEFAULT_SPACE_NAME, base::NumberToString16(store.spaces().size() + 1));
  const std::string id = store.Add(std::move(space), store.spaces().size());
  // Every window gets the space; the window of `browser` shows it.
  ShowNewSpace(browser.get(), id);
}

}  // namespace

void SetSpaceProfile(BrowserWindowInterface* space,
                     const base::FilePath& profile_path) {
  // Every window replaces the browser of the space once the profile loads.
  GetSpaceStore().SetProfile(GetSpaceId(space),
                             profile_path.BaseName().AsUTF8Unsafe());
}

void MoveSpace(BrowserWindowInterface* space, size_t index) {
  GetSpaceStore().Move(GetSpaceId(space), index);
}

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
  if (!browser_view || !browser_view->browser_widget()) {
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

  // An unnamed space is named by its place in the window.
  const std::vector<BrowserWindowInterface*> spaces = GetSpaces(space);
  const size_t index = std::ranges::find(spaces, space) - spaces.begin();
  return l10n_util::GetStringFUTF16(IDS_DEFAULT_SPACE_NAME,
                                    base::NumberToString16(index + 1));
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
