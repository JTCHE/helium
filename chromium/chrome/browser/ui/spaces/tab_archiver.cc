// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/tab_archiver.h"

#include <algorithm>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/location.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/spaces/space_group.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/tabs/dragging/tab_drag_controller.h"
#include "components/pref_registry/pref_registry_syncable.h"
#include "components/prefs/pref_service.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/web_contents.h"
#include "ui/views/controls/menu/menu_controller.h"

namespace spaces {

namespace {

constexpr base::TimeDelta kCheckInterval = base::Minutes(1);

std::string GetSpaceIdOf(BrowserWindowInterface* browser) {
  const SpaceGroup* const group = SpaceGroup::From(browser);
  return group ? group->space_id() : std::string();
}

// The tab strips of the space of `browser`, one per window, that of `browser`
// among them. Empty for a browser that shows no space, as a popup.
std::vector<TabStripModel*> GetTabStripsOfSpace(
    BrowserWindowInterface* browser) {
  std::vector<TabStripModel*> tab_strips;
  const std::string space_id = GetSpaceIdOf(browser);
  if (space_id.empty()) {
    return tab_strips;
  }
  for (BrowserWindowInterface* other : GetAllBrowserWindowInterfaces()) {
    if (GetSpaceIdOf(other) == space_id &&
        other->GetProfile() == browser->GetProfile() &&
        !other->IsDeleteScheduled() &&
        !other->GetTabStripModel()->closing_all()) {
      tab_strips.push_back(other->GetTabStripModel());
    }
  }
  return tab_strips;
}

int CountUnpinnedTabs(TabStripModel* tab_strip) {
  return tab_strip->count() - tab_strip->IndexOfFirstNonPinnedTab();
}

bool IsIdle(tabs::TabInterface* tab, base::Time idle_since) {
  content::WebContents* const contents = tab->GetContents();
  // ponytail: a page that may ask before it closes, as one with unsaved input,
  // always stays. Ask it with DispatchBeforeUnload(/*auto_cancel=*/true) if
  // too many tabs stay for that reason.
  return !tab->IsActivated() && !tab->IsSplit() &&
         !contents->IsCurrentlyAudible() &&
         !contents->NeedToFireBeforeUnload() &&
         contents->GetLastActiveTime() < idle_since;
}

// Closes the idle tabs of one space, given the tab strips that show it. Every
// window holds a copy of each tab that is not pinned, in the same order, and
// one copy at most has the live page. A tab is idle when all its copies are.
// Closing one copy closes the others, see space_tabs.h.
void ArchiveIdleTabs(const std::vector<TabStripModel*>& tab_strips,
                     base::Time idle_since) {
  const int tab_count = CountUnpinnedTabs(tab_strips.front());
  for (TabStripModel* tab_strip : tab_strips) {
    // The windows are out of step for now, as while a tab moves.
    if (CountUnpinnedTabs(tab_strip) != tab_count) {
      return;
    }
  }

  // Each close changes the tab strips, so the tabs are picked first.
  std::vector<std::pair<TabStripModel*, base::WeakPtr<content::WebContents>>>
      idle_tabs;
  for (int shared_index = 0; shared_index < tab_count; ++shared_index) {
    TabStripModel* close_in = nullptr;
    content::WebContents* to_close = nullptr;
    bool to_close_is_live = false;
    bool idle = true;
    for (TabStripModel* tab_strip : tab_strips) {
      tabs::TabInterface* const tab = tab_strip->GetTabAtIndex(
          tab_strip->IndexOfFirstNonPinnedTab() + shared_index);
      content::WebContents* const contents = tab->GetContents();
      if (!IsIdle(tab, idle_since) ||
          (to_close &&
           to_close->GetVisibleURL() != contents->GetVisibleURL())) {
        idle = false;
        break;
      }
      // The live page goes to Recently Closed with its latest state.
      const bool is_live = contents->GetPrimaryMainFrame()->IsRenderFrameLive();
      if (!to_close || (is_live && !to_close_is_live)) {
        close_in = tab_strip;
        to_close = contents;
        to_close_is_live = is_live;
      }
    }
    if (idle) {
      idle_tabs.emplace_back(close_in, to_close->GetWeakPtr());
    }
  }

  // The active tab always stays, so no tab strip gets empty and closes.
  for (const auto& [tab_strip, contents] : idle_tabs) {
    if (contents && tab_strip->GetIndexOfWebContents(contents.get()) !=
                        TabStripModel::kNoTab) {
      tab_strip->CloseWebContents(contents.get(),
                                  TabCloseTypes::CLOSE_CREATE_HISTORICAL_TAB);
    }
  }
}

void ArchiveIdleTabsOfEverySpace() {
  // Nothing moves under the user while a menu is open or a tab is dragged. The
  // next check catches up.
  if (views::MenuController::GetActiveInstance() ||
      TabDragController::IsActive()) {
    return;
  }
  std::set<std::pair<Profile*, std::string>> checked;
  for (BrowserWindowInterface* browser : GetAllBrowserWindowInterfaces()) {
    Profile* const profile = browser->GetProfile();
    const int minutes =
        profile->GetPrefs()->GetInteger(kArchiveIdleTabsAfterMinutesPref);
    if (minutes <= 0 ||
        !checked.emplace(profile, GetSpaceIdOf(browser)).second) {
      continue;
    }
    const std::vector<TabStripModel*> tab_strips = GetTabStripsOfSpace(browser);
    if (!tab_strips.empty()) {
      ArchiveIdleTabs(tab_strips, base::Time::Now() - base::Minutes(minutes));
    }
  }
}

}  // namespace

void RegisterTabArchiverPrefs(user_prefs::PrefRegistrySyncable* registry) {
  registry->RegisterIntegerPref(kArchiveIdleTabsAfterMinutesPref, 0);
}

void StartTabArchiver() {
  static base::NoDestructor<base::RepeatingTimer> timer;
  if (!timer->IsRunning()) {
    timer->Start(FROM_HERE, kCheckInterval,
                 base::BindRepeating(&ArchiveIdleTabsOfEverySpace));
  }
}

void ClearUnpinnedTabs(BrowserWindowInterface* browser) {
  TabStripModel* const tab_strip = browser->GetTabStripModel();
  std::vector<tabs::TabHandle> unpinned_tabs;
  for (int index = tab_strip->IndexOfFirstNonPinnedTab();
       index < tab_strip->count(); ++index) {
    unpinned_tabs.push_back(tab_strip->GetTabAtIndex(index)->GetHandle());
  }
  if (unpinned_tabs.empty()) {
    return;
  }
  // A browser without tabs closes. Pinned tabs are not part of the space, so
  // each of its windows counts.
  if (std::ranges::any_of(
          GetTabStripsOfSpace(browser), [](TabStripModel* other) {
            return other->IndexOfFirstNonPinnedTab() == 0;
          })) {
    chrome::NewTab(browser, NewTabTypes::kNoUserAction);
  }
  tab_strip->ExecuteCloseTabsCommand(
      base::BindRepeating(
          [](const std::vector<tabs::TabHandle>& tabs) { return tabs; },
          std::move(unpinned_tabs)),
      /*delete_groups=*/false);
}

}  // namespace spaces
