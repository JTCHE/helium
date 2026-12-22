// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/space_config.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "base/files/file_path.h"
#include "base/files/file_util.h"
#include "base/functional/bind.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/logging.h"
#include "base/no_destructor.h"
#include "base/task/sequenced_task_runner.h"
#include "base/task/thread_pool.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/lifetime/browser_shutdown.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/sessions/session_restore.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_init_state.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/browser_window/public/create_browser_window.h"
#include "chrome/browser/ui/spaces/space_group.h"
#include "chrome/browser/ui/spaces/space_store.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"
#include "chrome/browser/ui/views/frame/command_bar_view.h"  // nogncheck
#include "chrome/browser/ui/views/frame/space_tabs.h"
#include "chrome/browser/ui/views/tabs/vertical/space_header_view.h"
#include "chrome/browser/ui/window_metadata/window_metadata_controller.h"
#include "chrome/common/webui_url_constants.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/web_contents.h"

namespace spaces {

namespace {

using Space = SpaceStore::Space;

// A space the window of a browser gets, keyed by the window. The window is
// only compared, never used, so a window that closed meanwhile does no harm.
using WindowSpace = std::pair<const BrowserWidget*, std::string>;

// The spaces whose browser a window waits for while its profile loads.
std::set<WindowSpace>& PendingSpaces() {
  static base::NoDestructor<std::set<WindowSpace>> pending;
  return *pending;
}

// The space a window shows once it holds it, as the user made it there.
std::optional<WindowSpace>& SpaceToShow() {
  static base::NoDestructor<std::optional<WindowSpace>> space;
  return *space;
}

bool g_sync_posted = false;

bool IsUntouched(BrowserWindowInterface* browser);

// The browsers a window opened for spaces it lacked. One gives way to a
// browser of the same space that a session restore or a startup opens.
std::set<SessionID>& StandInBrowsers() {
  static base::NoDestructor<std::set<SessionID>> browsers;
  return *browsers;
}

// Browsers that brought a deleted space back, as Ctrl+Shift+T does. The next
// sync gives their name, color and icon to the store, once the restore gave
// them their look.
std::vector<base::WeakPtr<BrowserWindowInterface>>& RestoredSpaces() {
  static base::NoDestructor<std::vector<base::WeakPtr<BrowserWindowInterface>>>
      browsers;
  return *browsers;
}

bool HasTwinInOtherWindow(BrowserWindowInterface* browser);

// A stand-in still holds only its new tab, or copies of the tabs that another
// window shows for its space.
bool IsStandIn(BrowserWindowInterface* browser) {
  return StandInBrowsers().contains(browser->GetSessionID()) &&
         (IsUntouched(browser) || HasTwinInOtherWindow(browser));
}

std::string GetProfileName(BrowserWindowInterface* browser) {
  return browser->GetProfile()->GetBaseName().AsUTF8Unsafe();
}

base::FilePath GetProfilePath(const std::string& profile_name) {
  return g_browser_process->profile_manager()->user_data_dir().Append(
      base::FilePath::FromUTF8Unsafe(profile_name));
}

// Whether the user still has the profile, which a deleted one is not.
bool IsLiveProfile(const std::string& profile_name) {
  return g_browser_process->profile_manager()
             ->GetProfileAttributesStorage()
             .GetProfileAttributesWithPath(GetProfilePath(profile_name)) !=
         nullptr;
}

BrowserWidget* GetWidget(BrowserWindowInterface* browser) {
  BrowserView* const view = BrowserView::GetBrowserViewForBrowser(browser);
  return view ? view->browser_widget() : nullptr;
}

bool IsClosing(BrowserWidget* widget) {
  return !widget || widget->IsClosed() || widget->closing_all_spaces() ||
         browser_shutdown::IsTryingToQuit();
}

// A browser on its way out, which no longer stands for its space.
bool IsGoing(BrowserWindowInterface* browser) {
  return browser->IsDeleteScheduled() ||
         browser->GetTabStripModel()->closing_all() ||
         browser->GetTabStripModel()->empty();
}

// Whether the browser holds only the new tab it opened with.
bool IsUntouched(BrowserWindowInterface* browser) {
  TabStripModel* const tab_strip = browser->GetTabStripModel();
  if (tab_strip->count() != 1) {
    return false;
  }
  content::WebContents* const contents = tab_strip->GetWebContentsAt(0);
  return contents->GetController().GetEntryCount() <= 1 &&
         contents->GetURL() == chrome::ChromeUINewTabURLAsGURL();
}

// The user spaces of `widget`, without those on their way out.
std::vector<BrowserWindowInterface*> GetUserSpaces(BrowserWidget* widget) {
  std::vector<BrowserWindowInterface*> spaces;
  for (BrowserView* view : widget->GetBrowserViews()) {
    BrowserWindowInterface* const browser = view->browser();
    if (IsUserSpace(browser) && !IsGoing(browser)) {
      spaces.push_back(browser);
    }
  }
  return spaces;
}

// Every window that shows user spaces and stays open, the last active first.
std::vector<BrowserWidget*> GetSpaceWindows() {
  std::vector<BrowserWidget*> widgets;
  ForEachCurrentBrowserWindowInterfaceOrderedByActivation(
      [&widgets](BrowserWindowInterface* browser) {
        BrowserWidget* const widget = GetWidget(browser);
        if (IsUserSpace(browser) && !IsClosing(widget) &&
            !std::ranges::contains(widgets, widget)) {
          widgets.push_back(widget);
        }
        return true;
      });
  return widgets;
}

// Whether a window other than that of `browser` shows the space of `browser`.
bool HasTwinInOtherWindow(BrowserWindowInterface* browser) {
  BrowserWidget* const widget = GetWidget(browser);
  const std::string space_id = GetSpaceId(browser);
  return std::ranges::any_of(GetSpaceWindows(), [&](BrowserWidget* other) {
    return other != widget &&
           std::ranges::contains(GetUserSpaces(other), space_id, &GetSpaceId);
  });
}

// The browser of `space_id` in `widget` with the profile of the space, or
// null.
BrowserWindowInterface* FindSpaceBrowser(BrowserWidget* widget,
                                         const Space& space) {
  for (BrowserWindowInterface* browser : GetUserSpaces(widget)) {
    if (GetSpaceId(browser) == space.id &&
        GetProfileName(browser) == space.profile) {
      return browser;
    }
  }
  return nullptr;
}

void SaveSpaceIdToSession(BrowserWindowInterface* browser) {
  if (SessionService* const session_service =
          SessionServiceFactory::GetForProfileIfExisting(
              browser->GetProfile())) {
    session_service->AddWindowExtraData(browser->GetSessionID(),
                                        SpaceGroup::kSpaceIdSessionKey,
                                        GetSpaceId(browser));
  }
}

// Gives `browser` the name, the color and the icon of `space`.
void ApplySpace(BrowserWindowInterface* browser, const Space& space) {
  WindowMetadataController* const metadata =
      WindowMetadataController::From(browser);
  if (metadata->user_title() != space.name) {
    metadata->SetWindowUserTitle(space.name);
  }
  SpaceTheme* const theme = SpaceTheme::From(browser);
  // Compares colors, as the store may still hold a value of an older version.
  const std::optional<SpaceColor> color = SpaceColorFromSavedValue(space.color);
  if (theme->color() != color) {
    theme->SetColor(color);
    if (SessionService* const session_service =
            SessionServiceFactory::GetForProfileIfExisting(
                browser->GetProfile())) {
      session_service->AddWindowExtraData(browser->GetSessionID(),
                                          SpaceTheme::kSessionKey,
                                          theme->ToSessionValue());
    }
  }
  if (theme->icon() != space.icon) {
    theme->SetIcon(space.icon);
  }
}

void SyncWindows();

void PostSyncWindows() {
  if (g_sync_posted) {
    return;
  }
  g_sync_posted = true;
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(&SyncWindows));
}

// Brings the store to the windows: every change of the store syncs them.
class StoreObserver : public SpaceStore::Observer {
 public:
  void OnSpacesChanged() override { PostSyncWindows(); }
};

void ObserveStore() {
  static base::NoDestructor<StoreObserver> observer;
  static bool observing = false;
  if (!observing) {
    observing = true;
    GetSpaceStore().AddObserver(observer.get());
  }
}

void ShowIfWanted(BrowserWidget* widget, BrowserWindowInterface* space) {
  if (SpaceToShow() != WindowSpace(widget, GetSpaceId(space))) {
    return;
  }
  SpaceToShow().reset();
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

// Opens the browser of the space of `key` in the window of `window`, once
// `profile`, which has the name `profile_name`, is loaded. A browser of the
// space with another profile, as before the user changed it, gives its tabs and
// closes. A profile that fails to load is null: the space then goes back to the
// profile of the browser it still has.
void OpenSpaceBrowser(base::WeakPtr<BrowserWindowInterface> window,
                      WindowSpace key,
                      const std::string& profile_name,
                      Profile* profile) {
  PendingSpaces().erase(key);
  if (!window) {
    return;
  }
  BrowserWidget* const widget = GetWidget(window.get());
  const Space* const found = GetSpaceStore().Find(key.second);
  if (IsClosing(widget) || widget != key.first || !found) {
    return;
  }
  const Space space = *found;
  // The profile of the space changed again while this one loaded.
  if (profile_name != space.profile) {
    PostSyncWindows();
    return;
  }
  if (FindSpaceBrowser(widget, space)) {
    return;
  }
  BrowserWindowInterface* old_browser = nullptr;
  for (BrowserWindowInterface* browser : GetUserSpaces(widget)) {
    if (GetSpaceId(browser) == space.id) {
      old_browser = browser;
    }
  }
  if (!profile) {
    if (old_browser && IsLiveProfile(GetProfileName(old_browser))) {
      VLOG(1) << "spaces: space " << space.id << " goes back to profile "
              << GetProfileName(old_browser);
      GetSpaceStore().SetProfile(space.id, GetProfileName(old_browser));
    }
    return;
  }
  VLOG(1) << "spaces: opens space " << space.id << " in window " << widget;

  BrowserWindowCreateParams params(*profile, /*from_user_gesture=*/false);
  params.space_window_browser = window.get();
  params.space_id = space.id;
  BrowserWindowInterface* const new_browser =
      CreateBrowserWindow(std::move(params));
  bool shown = false;
  if (old_browser) {
    // ponytail: tabs open again from their address, so their history and
    // groups stay behind; carry them over if that matters.
    TabStripModel* const tabs = old_browser->GetTabStripModel();
    for (int index = 0; index < tabs->count(); ++index) {
      if (!tabs->IsTabPinned(index)) {
        chrome::AddTabAt(new_browser,
                         tabs->GetWebContentsAt(index)->GetVisibleURL(),
                         /*index=*/-1,
                         /*foreground=*/index == tabs->active_index());
      }
    }
    shown = widget->browser_view() ==
            BrowserView::GetBrowserViewForBrowser(old_browser);
  }
  if (new_browser->GetTabStripModel()->empty()) {
    chrome::NewTab(new_browser, NewTabTypes::kNoUserAction);
    StandInBrowsers().insert(new_browser->GetSessionID());
  }
  ApplySpace(new_browser, space);
  if (shown) {
    new_browser->GetWindow()->Show();
  }
  ShowIfWanted(widget, new_browser);
  if (old_browser) {
    old_browser->GetWindow()->Close();
  }
}

void LoadProfileWithFolder(const base::FilePath& path,
                           ProfileManager::ProfileLoadedCallback callback,
                           bool has_folder) {
  if (!has_folder) {
    LOG(WARNING) << "spaces: no folder for profile " << path.BaseName();
    std::move(callback).Run(nullptr);
    return;
  }
  // Null while the browser shuts down.
  ProfileManager* const profile_manager = g_browser_process->profile_manager();
  if (profile_manager) {
    profile_manager->LoadProfileByPath(path, /*incognito=*/false,
                                       std::move(callback));
  }
}

// Loads the profile of a space. The load of a profile whose folder cannot be
// made never ends upstream: SegregatedPrefStore does not pass the failure on.
// So the folder is made first, and `callback` gets null when that fails.
void LoadSpaceProfile(const std::string& name,
                      ProfileManager::ProfileLoadedCallback callback) {
  const base::FilePath path = GetProfilePath(name);
  if (g_browser_process->profile_manager()->GetProfileByPath(path) ||
      !IsLiveProfile(name)) {
    LoadProfileWithFolder(path, std::move(callback), /*has_folder=*/true);
    return;
  }
  base::ThreadPool::PostTaskAndReplyWithResult(
      FROM_HERE, {base::MayBlock(), base::TaskPriority::USER_BLOCKING},
      base::BindOnce([](const base::FilePath& folder) {
        return base::CreateDirectory(folder);
      }, path),
      base::BindOnce(&LoadProfileWithFolder, path, std::move(callback)));
}

// Brings one window in line with the store.
void SyncWindow(BrowserWidget* widget) {
  SpaceStore& store = GetSpaceStore();
  const std::vector<BrowserWindowInterface*> browsers = GetUserSpaces(widget);
  // A window that is still empty gets its spaces once its browser is in.
  if (browsers.empty()) {
    return;
  }

  // Browsers of a space that is gone close. Of two browsers of one space, the
  // one the user worked in stays; one that holds only a new tab closes, else
  // the second gives its tabs to the first.
  std::vector<BrowserWindowInterface*> to_close;
  std::vector<BrowserWindowInterface*> kept;
  std::vector<BrowserWindowInterface*> old_profile;
  for (BrowserWindowInterface* browser : browsers) {
    const Space* const space = store.Find(GetSpaceId(browser));
    if (!space) {
      to_close.push_back(browser);
      continue;
    }
    if (GetProfileName(browser) != space->profile) {
      // Replaced once the browser of the new profile is open.
      old_profile.push_back(browser);
      continue;
    }
    const auto twin = std::ranges::find_if(
        kept, [&space](BrowserWindowInterface* other) {
          return GetSpaceId(other) == space->id;
        });
    if (twin == kept.end()) {
      kept.push_back(browser);
      continue;
    }
    // A stand-in gives way first, then a browser that holds only a new tab.
    if (IsStandIn(*twin) || (IsUntouched(*twin) && !IsUntouched(browser))) {
      to_close.push_back(*twin);
      *twin = browser;
      continue;
    }
    if (IsStandIn(browser) || IsUntouched(browser)) {
      to_close.push_back(browser);
      continue;
    }
    TabStripModel* const from = browser->GetTabStripModel();
    TabStripModel* const into = (*twin)->GetTabStripModel();
    // The last tab that leaves closes the browser on its own.
    while (!from->empty()) {
      std::unique_ptr<tabs::TabModel> tab = from->DetachTabAtForInsertion(0);
      into->InsertDetachedTabAt(into->count(), std::move(tab),
                                AddTabTypes::ADD_NONE);
    }
  }

  // A browser of an old profile closes once its space has a browser of the
  // new one.
  for (BrowserWindowInterface* browser : old_profile) {
    if (std::ranges::contains(kept, GetSpaceId(browser), &GetSpaceId)) {
      to_close.push_back(browser);
    }
  }

  // Spaces the window lacks open, each once its profile is loaded.
  for (const Space& space : store.spaces()) {
    if (std::ranges::contains(kept, space.id, &GetSpaceId)) {
      continue;
    }
    const WindowSpace key(widget, space.id);
    if (!PendingSpaces().insert(key).second) {
      continue;
    }
    LoadSpaceProfile(
        space.profile,
        base::BindOnce(&OpenSpaceBrowser, browsers.front()->GetWeakPtr(), key,
                       space.profile));
  }

  // The spaces take the order of the store, and its name, color and icon.
  std::ranges::sort(kept, {}, [&store](BrowserWindowInterface* browser) {
    return store.IndexOf(GetSpaceId(browser)).value_or(0);
  });
  for (size_t index = 0; index < kept.size(); ++index) {
    widget->MoveBrowserView(BrowserView::GetBrowserViewForBrowser(kept[index]),
                            index);
    ApplySpace(kept[index], *store.Find(GetSpaceId(kept[index])));
    ShowIfWanted(widget, kept[index]);
  }
  // The order may come from another window.
  for (BrowserWindowInterface* browser : kept) {
    SpaceHeaderView::UpdateSpaceBar(browser);
  }

  // ponytail: a browser whose page refuses to unload stays, and closes at
  // the next sync after the user allows it.
  for (BrowserWindowInterface* browser : to_close) {
    VLOG(1) << "spaces: closes browser " << browser->GetSessionID()
            << " of space " << GetSpaceId(browser) << " in window " << widget;
    if (!IsGoing(browser)) {
      browser->GetWindow()->Close();
    }
  }
}

void SyncWindows() {
  g_sync_posted = false;
  for (const base::WeakPtr<BrowserWindowInterface>& browser :
       std::exchange(RestoredSpaces(), {})) {
    if (browser) {
      SaveSpace(browser.get());
    }
  }
  for (BrowserWidget* widget : GetSpaceWindows()) {
    SyncWindow(widget);
  }
}

// The first space of `profile_name` in the store that `widget` lacks, or null.
const Space* FindMissingSpace(BrowserWidget* widget,
                              const std::string& profile_name,
                              BrowserWindowInterface* except) {
  for (const Space& space : GetSpaceStore().spaces()) {
    if (space.profile != profile_name) {
      continue;
    }
    const bool held = widget && std::ranges::any_of(
                                    GetUserSpaces(widget),
                                    [&](BrowserWindowInterface* browser) {
                                      return browser != except &&
                                             GetSpaceId(browser) == space.id &&
                                             !IsUntouched(browser);
                                    });
    if (!held) {
      return &space;
    }
  }
  return nullptr;
}

}  // namespace

SpaceStore& GetSpaceStore() {
  return SpaceStore::Get(g_browser_process->local_state());
}

bool IsUserSpace(BrowserWindowInterface* browser) {
  return browser &&
         browser->GetType() == BrowserWindowInterface::Type::TYPE_NORMAL &&
         !browser->GetProfile()->IsOffTheRecord();
}

std::string GetSpaceId(BrowserWindowInterface* browser) {
  const SpaceGroup* const group = SpaceGroup::From(browser);
  return group ? group->space_id() : std::string();
}

BrowserWindowInterface* FindWindowToJoin(BrowserWindowInterface* browser,
                                         const std::string& space_id) {
  if (!IsUserSpace(browser)) {
    return nullptr;
  }
  const std::vector<BrowserWidget*> widgets = GetSpaceWindows();
  const Space* const space = GetSpaceStore().Find(space_id);
  // A profile without a space gets one. When it comes back with a session
  // restore, as at startup, that space joins the window that is open.
  const bool restores_new_space =
      !space && SessionRestore::IsRestoring(browser->GetProfile()) &&
      !std::ranges::contains(GetSpaceStore().spaces(), GetProfileName(browser),
                             &Space::profile);
  for (BrowserWidget* widget : widgets) {
    const std::vector<BrowserWindowInterface*> others = GetUserSpaces(widget);
    if (others.empty()) {
      continue;
    }
    const bool lacks_space =
        space ? !std::ranges::any_of(others,
                                     [space](BrowserWindowInterface* other) {
                                       return GetSpaceId(other) == space->id &&
                                              !IsUntouched(other);
                                     })
              : FindMissingSpace(widget, GetProfileName(browser), nullptr) !=
                    nullptr;
    if (lacks_space || restores_new_space) {
      return others.front();
    }
  }
  // A browser of a space that every window holds opens a window of its own,
  // as a second restored window or a link opened in a new window does.
  return nullptr;
}

void OnSpaceBrowserAdded(BrowserWindowInterface* browser,
                         const std::string& space_id,
                         BrowserWidget* widget) {
  if (!IsUserSpace(browser)) {
    return;
  }
  ObserveStore();
  SpaceStore& store = GetSpaceStore();
  std::string id = space_id;
  // A session can name a space that the list lost. Its tabs then take a space
  // that still waits for its browser, if there is one, and add none.
  const bool takes_missing_space =
      BrowserInitState::From(browser)->create_params().creation_source ==
          BrowserWindowCreateParams::CreationSource::kSessionRestore &&
      FindMissingSpace(widget, GetProfileName(browser), browser);
  if (!id.empty() && !store.Find(id) && !takes_missing_space) {
    // A deleted space comes back with its id and in its place, as Ctrl+Shift+T
    // brings it.
    Space space;
    space.id = id;
    space.profile = GetProfileName(browser);
    const int place =
        BrowserInitState::From(browser)->create_params().space_order;
    store.Add(std::move(space), place >= 0 ? static_cast<size_t>(place)
                                           : store.spaces().size());
    RestoredSpaces().push_back(browser->GetWeakPtr());
  }
  if (!store.Find(id)) {
    const Space* const missing =
        FindMissingSpace(widget, GetProfileName(browser), browser);
    if (missing) {
      id = missing->id;
    } else {
      Space space;
      space.profile = GetProfileName(browser);
      id = store.Add(std::move(space), store.spaces().size());
    }
  }
  SpaceGroup::From(browser)->set_space_id(id);
  SaveSpaceIdToSession(browser);
  // Once its first tab is in, the browser shares the tabs of its space.
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](base::WeakPtr<BrowserWindowInterface> browser) {
                       if (!browser) {
                         return;
                       }
                       // A new window shows the tabs of its space, not a new
                       // tab of its own: like Arc, it opens the command bar
                       // instead.
                       const bool stand_in = IsStandIn(browser.get());
                       const bool blank = IsUntouched(browser.get());
                       // A browser made for a space it names holds the tabs
                       // the space had, as after a restore.
                       const bool names_space =
                           !BrowserInitState::From(browser.get())
                                ->create_params()
                                .space_id.empty();
                       if (ShareSpaceTabs(browser.get(), stand_in || blank,
                                          names_space) &&
                           blank && !stand_in) {
                         if (BrowserView* const view =
                                 BrowserView::GetBrowserViewForBrowser(
                                     browser.get())) {
                           CommandBarView::Open(view, /*for_new_tab=*/true);
                         }
                       }
                     },
                     browser->GetWeakPtr()));
  VLOG(1) << "spaces: browser " << browser->GetSessionID() << " of "
          << GetProfileName(browser) << " shows space " << id << " (asked "
          << space_id << ") in window " << widget;
  PostSyncWindows();
}

void SetSpaceId(BrowserWindowInterface* browser, const std::string& space_id) {
  if (!IsUserSpace(browser) || space_id.empty() ||
      !GetSpaceStore().Find(space_id)) {
    return;
  }
  SpaceGroup::From(browser)->set_space_id(space_id);
  SaveSpaceIdToSession(browser);
  PostSyncWindows();
}

void SaveSpace(BrowserWindowInterface* space) {
  const std::string id = GetSpaceId(space);
  SpaceStore& store = GetSpaceStore();
  store.SetName(id, WindowMetadataController::From(space)->user_title());
  store.SetColor(id, SpaceTheme::From(space)->ToSessionValue());
  store.SetIcon(id, SpaceTheme::From(space)->icon());
}

void DeleteSpace(BrowserWindowInterface* space) {
  SpaceStore& store = GetSpaceStore();
  const std::string id = GetSpaceId(space);
  const std::optional<size_t> place = store.IndexOf(id);
  // A space whose profile is gone has no browser, so it cannot be the one that
  // stays.
  if (!place ||
      std::ranges::none_of(store.spaces(), [&id](const Space& other) {
        return other.id != id && IsLiveProfile(other.profile);
      })) {
    return;
  }
  // The browsers of the space keep its place for Ctrl+Shift+T.
  for (BrowserWindowInterface* browser : GetAllBrowserWindowInterfaces()) {
    if (GetSpaceId(browser) == id) {
      SpaceGroup::From(browser)->set_order(static_cast<int>(*place));
    }
  }
  store.Remove(id);
}

void ShowNewSpace(BrowserWindowInterface* browser,
                  const std::string& space_id) {
  SpaceToShow() = WindowSpace(GetWidget(browser), space_id);
  PostSyncWindows();
}

void SyncWindowsSoon() {
  PostSyncWindows();
}

}  // namespace spaces

void SetRestoredSpaceId(BrowserWindowInterface* space,
                        const std::string& space_id) {
  spaces::SetSpaceId(space, space_id);
}
