// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/space_config.h"

#include <algorithm>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/barrier_closure.h"
#include "base/files/file_path.h"
#include "base/functional/bind.h"
#include "base/functional/callback.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/task/sequenced_task_runner.h"
#include "base/time/time.h"
#include "base/values.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/lifetime/browser_shutdown.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/sessions/session_restore.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/create_browser_window.h"
#include "chrome/browser/ui/browser_window/public/profile_browser_collection.h"
#include "chrome/browser/ui/spaces/space_group.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"
#include "chrome/browser/ui/window_metadata/window_metadata_controller.h"
#include "chrome/common/pref_names.h"
#include "chrome/common/webui_url_constants.h"
#include "components/prefs/pref_service.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/web_contents.h"

namespace spaces {

namespace {

// Saving waits until the saved spaces are back, so that a window that is
// still starting does not replace them.
bool g_spaces_restored = false;
bool g_restore_scheduled = false;

// A space of the window that gets the saved spaces at start and saves them.
base::WeakPtr<BrowserWindowInterface>& SpacesWindow() {
  static base::NoDestructor<base::WeakPtr<BrowserWindowInterface>> window;
  return *window;
}

// Every space of that window at its last save, so the window stays known when
// the one space above closes or a restore replaces it.
std::vector<base::WeakPtr<BrowserWindowInterface>>& SavedWindowSpaces() {
  static base::NoDestructor<std::vector<base::WeakPtr<BrowserWindowInterface>>>
      spaces;
  return *spaces;
}

// A space that was deleted is in no window any more, so it stands for none.
bool IsInItsWindow(BrowserWindowInterface* space) {
  return space && std::ranges::contains(GetSpaces(space), space);
}

// A live space of the window of the saved spaces, or null once that window
// closed.
BrowserWindowInterface* LiveSpacesWindow() {
  if (IsInItsWindow(SpacesWindow().get())) {
    return SpacesWindow().get();
  }
  for (const base::WeakPtr<BrowserWindowInterface>& each :
       SavedWindowSpaces()) {
    if (IsInItsWindow(each.get())) {
      SpacesWindow() = each;
      return each.get();
    }
  }
  return nullptr;
}

// How long the restore waits for the sessions of the profiles.
constexpr base::TimeDelta kRestoreDelay = base::Milliseconds(500);
// The longest the restore waits for the profiles that startup opens.
constexpr base::TimeDelta kStartupWait = base::Seconds(10);
base::TimeTicks g_restore_deadline;

PrefService* GetLocalState() {
  return g_browser_process->local_state();
}

// Whether the spaces of `profile_name` may still arrive on their own: its
// session is restoring, or startup opens it and it has no window yet.
bool IsProfileStarting(const std::string& profile_name) {
  ProfileManager* const profile_manager = g_browser_process->profile_manager();
  Profile* const profile = profile_manager->GetProfileByPath(
      profile_manager->user_data_dir().Append(
          base::FilePath::FromUTF8Unsafe(profile_name)));
  if (profile && SessionRestore::IsRestoring(profile)) {
    return true;
  }
  const bool opened_at_startup = std::ranges::contains(
      GetLocalState()->GetList(prefs::kProfilesLastActive),
      base::Value(profile_name));
  if (!opened_at_startup) {
    return false;
  }
  return !profile ||
         ProfileBrowserCollection::GetForProfile(profile)->IsEmpty();
}

std::string GetProfileName(BrowserWindowInterface* space) {
  return space->GetProfile()->GetBaseName().AsUTF8Unsafe();
}

// Whether `space` is a space of the user, which a popup or an app is not.
bool IsUserSpace(BrowserWindowInterface* space) {
  return space &&
         space->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL &&
         !space->GetProfile()->IsOffTheRecord();
}

bool IsClosing(BrowserWindowInterface* space) {
  if (browser_shutdown::IsTryingToQuit()) {
    return true;
  }
  BrowserView* const space_view = BrowserView::GetBrowserViewForBrowser(space);
  return !space_view || space_view->browser_widget()->closing_all_spaces();
}

// The spaces that the restore opened with a new tab because their session was
// not back. A session that the user brings back later, as after a crash, takes
// their place.
std::vector<base::WeakPtr<BrowserWindowInterface>>& StandInSpaces() {
  static base::NoDestructor<std::vector<base::WeakPtr<BrowserWindowInterface>>>
      stand_in_spaces;
  return *stand_in_spaces;
}

// Whether the space holds only the new tab it opened with.
bool IsUntouched(BrowserWindowInterface* space) {
  TabStripModel* const tab_strip = space->GetTabStripModel();
  if (!tab_strip || tab_strip->count() != 1) {
    return false;
  }
  content::WebContents* const contents = tab_strip->GetWebContentsAt(0);
  return contents->GetController().GetEntryCount() <= 1 &&
         contents->GetURL() == chrome::ChromeUINewTabURLAsGURL();
}

void CloseIfUntouched(base::WeakPtr<BrowserWindowInterface> space) {
  if (space && IsUntouched(space.get())) {
    space->GetWindow()->Close();
  }
}

void ApplySavedSpace(BrowserWindowInterface* space,
                     const base::DictValue& saved) {
  if (const std::string* const name = saved.FindString(SpaceGroup::kNameKey)) {
    WindowMetadataController::From(space)->SetWindowUserTitle(*name);
  }
  const std::string* const color = saved.FindString(SpaceGroup::kColorKey);
  if (color && !color->empty()) {
    SpaceTheme::From(space)->RestoreFromSessionValue(*color);
  } else {
    SpaceTheme::From(space)->SetColor(std::nullopt);
  }
  const std::string* const icon = saved.FindString(SpaceGroup::kIconKey);
  SpaceTheme::From(space)->SetIcon(icon ? *icon : std::string());
}

// Pairs each saved space with a space of the window: the first space with its
// profile that no saved space before it took. Spaces that are missing pair
// with null.
std::vector<BrowserWindowInterface*> MatchSavedSpaces(
    BrowserWindowInterface* browser,
    const base::ListValue& saved) {
  std::vector<BrowserWindowInterface*> free_spaces = GetSpaces(browser);
  std::vector<BrowserWindowInterface*> matches;
  for (const base::Value& entry : saved) {
    BrowserWindowInterface* match = nullptr;
    const std::string* const profile_name =
        entry.is_dict() ? entry.GetDict().FindString(SpaceGroup::kProfileKey)
                        : nullptr;
    if (profile_name) {
      for (auto it = free_spaces.begin(); it != free_spaces.end(); ++it) {
        if (GetProfileName(*it) == *profile_name) {
          match = *it;
          free_spaces.erase(it);
          break;
        }
      }
    }
    matches.push_back(match);
  }
  return matches;
}

void FinishRestore(base::WeakPtr<BrowserWindowInterface> browser,
                   base::WeakPtr<BrowserWindowInterface> shown_space) {
  g_spaces_restored = true;
  if (!browser) {
    return;
  }
  // The saved spaces take the first places, in their order. Spaces that are
  // not saved, such as one that a link opened at startup, follow.
  size_t index = 0;
  for (BrowserWindowInterface* space :
       MatchSavedSpaces(browser.get(),
                        GetLocalState()->GetList(SpaceGroup::kSpacesPref))) {
    if (space) {
      MoveSpace(space, index++);
    }
  }
  if (shown_space) {
    ShowSpace(shown_space.get());
  }
  SaveSpaces(browser.get());
}

void OpenSavedSpace(base::WeakPtr<BrowserWindowInterface> browser,
                    base::DictValue saved,
                    base::OnceClosure done,
                    Profile* profile) {
  // The window may have closed while the profile loaded, and the profile may
  // be gone.
  if (browser && profile) {
    BrowserWindowCreateParams params(*profile, /*from_user_gesture=*/false);
    params.space_window_browser = browser.get();
    BrowserWindowInterface* const space =
        CreateBrowserWindow(std::move(params));
    chrome::NewTab(space, NewTabTypes::kNewTabCommand);
    ApplySavedSpace(space, saved);
    StandInSpaces().push_back(space->GetWeakPtr());
    space->GetWindow()->Show();
  }
  std::move(done).Run();
}

void RestoreSpaces(base::WeakPtr<BrowserWindowInterface> browser) {
  if (!browser) {
    g_restore_scheduled = false;
    return;
  }
  // The sessions bring back spaces too, so the restore waits for those of
  // every saved profile, up to a limit.
  ProfileManager* const profile_manager = g_browser_process->profile_manager();
  for (const base::Value& entry :
       GetLocalState()->GetList(SpaceGroup::kSpacesPref)) {
    const std::string* const profile_name =
        entry.is_dict() ? entry.GetDict().FindString(SpaceGroup::kProfileKey)
                        : nullptr;
    if (profile_name && IsProfileStarting(*profile_name) &&
        base::TimeTicks::Now() < g_restore_deadline) {
      base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
          FROM_HERE, base::BindOnce(&RestoreSpaces, browser), kRestoreDelay);
      return;
    }
  }

  BrowserView* const shown_view = BrowserView::GetBrowserViewForBrowser(
      browser.get());
  base::WeakPtr<BrowserWindowInterface> shown_space;
  if (shown_view) {
    shown_space = shown_view->browser_widget()->browser_view()->browser()
                      ->GetWeakPtr();
  }

  const base::ListValue& saved =
      GetLocalState()->GetList(SpaceGroup::kSpacesPref);
  const std::vector<BrowserWindowInterface*> matches =
      MatchSavedSpaces(browser.get(), saved);
  std::vector<base::DictValue> missing;
  for (size_t i = 0; i < matches.size(); ++i) {
    if (!saved[i].is_dict()) {
      continue;
    }
    if (matches[i]) {
      ApplySavedSpace(matches[i], saved[i].GetDict());
    } else {
      missing.push_back(saved[i].GetDict().Clone());
    }
  }

  const base::RepeatingClosure done = base::BarrierClosure(
      missing.size(), base::BindOnce(&FinishRestore, browser, shown_space));
  for (base::DictValue& entry : missing) {
    const std::string* const profile_name =
        entry.FindString(SpaceGroup::kProfileKey);
    if (!profile_name) {
      done.Run();
      continue;
    }
    const base::FilePath profile_path = profile_manager->user_data_dir().Append(
        base::FilePath::FromUTF8Unsafe(*profile_name));
    if (!profile_manager->LoadProfileByPath(
            profile_path, /*incognito=*/false,
            base::BindOnce(&OpenSavedSpace, browser, std::move(entry), done))) {
      done.Run();
    }
  }
}

}  // namespace

void SaveSpaces(BrowserWindowInterface* space) {
  if (!g_spaces_restored || !IsUserSpace(space) || IsClosing(space)) {
    return;
  }
  // Only the window of the saved spaces saves; another window, as Ctrl+N
  // opens, keeps its spaces to itself. A space of the window stands for it,
  // and when that space is gone the next window that saves takes its place.
  const std::vector<BrowserWindowInterface*> window_spaces = GetSpaces(space);
  BrowserWindowInterface* const saved_window = LiveSpacesWindow();
  if (saved_window && !std::ranges::contains(window_spaces, saved_window)) {
    return;
  }
  if (!saved_window) {
    // The window of the saved spaces closed. Another window takes them over
    // only with as many spaces, so that a lone Ctrl+N window cannot wipe them.
    const size_t user_space_count =
        std::ranges::count_if(window_spaces, &IsUserSpace);
    if (user_space_count <
        GetLocalState()->GetList(SpaceGroup::kSpacesPref).size()) {
      return;
    }
  }
  SpacesWindow() = space->GetWeakPtr();
  SavedWindowSpaces().clear();
  for (BrowserWindowInterface* each : window_spaces) {
    SavedWindowSpaces().push_back(each->GetWeakPtr());
  }
  base::ListValue spaces;
  for (BrowserWindowInterface* each : window_spaces) {
    if (!IsUserSpace(each)) {
      continue;
    }
    base::DictValue entry;
    entry.Set(SpaceGroup::kProfileKey, GetProfileName(each));
    entry.Set(SpaceGroup::kNameKey,
              WindowMetadataController::From(each)->user_title());
    entry.Set(SpaceGroup::kColorKey, SpaceTheme::From(each)->ToSessionValue());
    entry.Set(SpaceGroup::kIconKey, SpaceTheme::From(each)->icon());
    spaces.Append(std::move(entry));
  }
  PrefService* const local_state = GetLocalState();
  if (local_state->GetList(SpaceGroup::kSpacesPref) == spaces) {
    return;
  }
  // ponytail: one window owns the saved spaces; spaces in other windows need a
  // list per window.
  local_state->SetList(SpaceGroup::kSpacesPref, std::move(spaces));
  // The spaces are written now, so that a crash right after keeps them.
  local_state->CommitPendingWrite();
}

void ScheduleRestoreSpaces(BrowserWindowInterface* space) {
  if (g_spaces_restored || g_restore_scheduled || !IsUserSpace(space)) {
    return;
  }
  g_restore_scheduled = true;
  g_restore_deadline = base::TimeTicks::Now() + kStartupWait;
  SpacesWindow() = space->GetWeakPtr();
  base::SequencedTaskRunner::GetCurrentDefault()->PostDelayedTask(
      FROM_HERE, base::BindOnce(&RestoreSpaces, space->GetWeakPtr()),
      kRestoreDelay);
}

void ReplaceStandInSpace(BrowserWindowInterface* space,
                         BrowserWindowInterface* window) {
  if (!IsUserSpace(space)) {
    return;
  }
  const std::string profile_name = GetProfileName(space);
  // `space` has no window yet: it joins the one of `window`.
  const std::vector<BrowserWindowInterface*> window_spaces = GetSpaces(window);
  for (base::WeakPtr<BrowserWindowInterface>& stand_in : StandInSpaces()) {
    BrowserWindowInterface* const candidate = stand_in.get();
    if (!candidate || candidate == space ||
        !std::ranges::contains(window_spaces, candidate) ||
        GetProfileName(candidate) != profile_name ||
        !IsUntouched(candidate)) {
      continue;
    }
    stand_in.reset();
    // The space closes once the browser that takes its place is made.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(&CloseIfUntouched, candidate->GetWeakPtr()));
    return;
  }
}

BrowserWindowInterface* FindSavedSpacesWindow(BrowserWindowInterface* space,
                                              bool restored) {
  BrowserWindowInterface* const window = LiveSpacesWindow();
  if (!window || window == space || !IsUserSpace(space)) {
    return nullptr;
  }
  const std::string profile_name = GetProfileName(space);
  // A session that comes back under another window, or after the restore,
  // takes the place of the stand-in of its profile.
  if (restored) {
    const std::vector<BrowserWindowInterface*> window_spaces =
        GetSpaces(window);
    for (const base::WeakPtr<BrowserWindowInterface>& stand_in :
         StandInSpaces()) {
      BrowserWindowInterface* const candidate = stand_in.get();
      if (candidate && std::ranges::contains(window_spaces, candidate) &&
          GetProfileName(candidate) == profile_name &&
          IsUntouched(candidate)) {
        return window;
      }
    }
  }
  if (g_spaces_restored) {
    return nullptr;
  }
  // The window takes as many spaces of the profile as were saved.
  int wanted = 0;
  for (const base::Value& entry :
       GetLocalState()->GetList(SpaceGroup::kSpacesPref)) {
    const std::string* const name =
        entry.is_dict() ? entry.GetDict().FindString(SpaceGroup::kProfileKey)
                        : nullptr;
    if (name && *name == profile_name) {
      ++wanted;
    }
  }
  for (BrowserWindowInterface* other : GetSpaces(window)) {
    if (IsUserSpace(other) && GetProfileName(other) == profile_name) {
      --wanted;
    }
  }
  return wanted > 0 ? window : nullptr;
}

}  // namespace spaces
