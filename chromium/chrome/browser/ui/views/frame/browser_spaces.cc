// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/browser_spaces.h"

#include <algorithm>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/create_browser_window.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"

namespace spaces {

namespace {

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
  space_views[target_index]->Activate();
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

void SelectNextSpace(BrowserWindowInterface* browser) {
  SelectSpace(browser, 1);
}

void SelectPreviousSpace(BrowserWindowInterface* browser) {
  SelectSpace(browser, -1);
}

}  // namespace spaces
