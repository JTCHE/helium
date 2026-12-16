// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/browser_spaces.h"

#include <algorithm>
#include <limits>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_avatar_icon_util.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/create_browser_window.h"
#include "chrome/browser/ui/spaces/space_group.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"
#include "chrome/browser/ui/views/frame/space_config.h"
#include "chrome/browser/ui/views/tabs/vertical/space_header_view.h"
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
  if (!browser || !profile) {
    return;
  }

  BrowserWindowCreateParams params(*profile, /*from_user_gesture=*/true);
  params.space_window_browser = browser.get();
  BrowserWindowInterface* const space = CreateBrowserWindow(std::move(params));
  chrome::NewTab(space, NewTabTypes::kNewTabCommand);
  // A new space is named by its number, which stays when other spaces move.
  WindowMetadataController::From(space)->SetWindowUserTitle(
      base::UTF16ToUTF8(GetSpaceName(space)));
  space->GetWindow()->Show();
  // The name of a new space waits in edit mode, once the space is laid out.
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](base::WeakPtr<BrowserWindowInterface> space) {
                       if (space) {
                         SpaceHeaderView::StartNaming(space.get());
                       }
                     },
                     space->GetWeakPtr()));
}

void SaveSpaceOrder(BrowserWidget* browser_widget) {
  int order = 0;
  for (BrowserView* space_view : browser_widget->GetBrowserViews()) {
    BrowserWindowInterface* const space = space_view->browser();
    SpaceGroup::From(space)->set_order(order);
    if (SessionService* const session_service =
            SessionServiceFactory::GetForProfileIfExisting(
                space->GetProfile())) {
      session_service->AddWindowExtraData(space->GetSessionID(),
                                          SpaceGroup::kOrderSessionKey,
                                          base::NumberToString(order));
    }
    ++order;
  }
}

void ReplaceSpace(base::WeakPtr<BrowserWindowInterface> space,
                  Profile* profile) {
  // The space may have closed while the profile loaded.
  if (!space || !profile || profile == space->GetProfile()) {
    return;
  }

  BrowserWindowCreateParams params(*profile, /*from_user_gesture=*/true);
  params.space_window_browser = space.get();
  BrowserWindowInterface* const new_space =
      CreateBrowserWindow(std::move(params));

  // ponytail: tabs open again from their address, so their history and groups
  // stay behind; carry them over if that matters.
  TabStripModel* const tabs = space->GetTabStripModel();
  for (int index = 0; index < tabs->count(); ++index) {
    if (!tabs->IsTabPinned(index)) {
      chrome::AddTabAt(new_space, tabs->GetWebContentsAt(index)->GetVisibleURL(),
                       /*index=*/-1,
                       /*foreground=*/index == tabs->active_index());
    }
  }
  if (new_space->GetTabStripModel()->empty()) {
    chrome::NewTab(new_space, NewTabTypes::kNewTabCommand);
  }

  WindowMetadataController::From(new_space)->SetWindowUserTitle(
      WindowMetadataController::From(space.get())->user_title());
  SpaceTheme* const theme = SpaceTheme::From(new_space);
  theme->SetColor(SpaceTheme::From(space.get())->color());
  theme->SetIcon(SpaceTheme::From(space.get())->icon());
  if (SessionService* const session_service =
          SessionServiceFactory::GetForProfileIfExisting(profile)) {
    session_service->AddWindowExtraData(new_space->GetSessionID(),
                                        SpaceTheme::kSessionKey,
                                        theme->ToSessionValue());
  }

  const std::vector<BrowserWindowInterface*> spaces = GetSpaces(space.get());
  MoveSpace(new_space, std::ranges::find(spaces, space.get()) - spaces.begin());
  new_space->GetWindow()->Show();
  space->GetWindow()->Close();
}

}  // namespace

void SetSpaceProfile(BrowserWindowInterface* space,
                     const base::FilePath& profile_path) {
  g_browser_process->profile_manager()->LoadProfileByPath(
      profile_path, /*incognito=*/false,
      base::BindOnce(&ReplaceSpace, space->GetWeakPtr()));
}

void MoveSpace(BrowserWindowInterface* space, size_t index) {
  BrowserView* const space_view = BrowserView::GetBrowserViewForBrowser(space);
  if (!space_view) {
    return;
  }
  space_view->browser_widget()->MoveBrowserView(space_view, index);
  SaveSpaceOrder(space_view->browser_widget());
  SaveSpaces(space);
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

void PlaceSpaceByOrder(BrowserWindowInterface* space) {
  BrowserView* const space_view = BrowserView::GetBrowserViewForBrowser(space);
  if (!space_view) {
    return;
  }
  // A space without an order goes after the others.
  const auto place = [](BrowserView* view) {
    const int order = SpaceGroup::From(view->browser())->order();
    return order < 0 ? std::numeric_limits<int>::max() : order;
  };
  size_t index = 0;
  for (BrowserView* other : space_view->browser_widget()->GetBrowserViews()) {
    if (other != space_view && place(other) <= place(space_view)) {
      ++index;
    }
  }
  space_view->browser_widget()->MoveBrowserView(space_view, index);
}
