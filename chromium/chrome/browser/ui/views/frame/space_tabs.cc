// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/space_tabs.h"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "base/auto_reset.h"
#include "base/logging.h"
#include "base/callback_list.h"
#include "base/functional/bind.h"
#include "base/memory/raw_ptr.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/tab_list/tab_removed_reason.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tab_ui_helper.h"
#include "chrome/common/webui_url_constants.h"
#include "components/strings/grit/components_strings.h"
#include "ui/base/l10n/l10n_util.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface_iterator.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"
#include "chrome/browser/ui/views/frame/space_config.h"
#include "components/sessions/core/session_id.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/invalidate_type.h"
#include "content/public/browser/navigation_controller.h"
#include "content/public/browser/navigation_entry.h"
#include "content/public/browser/render_frame_host.h"
#include "content/public/browser/restore_type.h"
#include "content/public/browser/web_contents.h"
#include "content/public/browser/web_contents_user_data.h"

namespace spaces {

namespace {

// Marks the page of a tab whose live page is in another window.
class StandIn : public content::WebContentsUserData<StandIn> {
 public:
  ~StandIn() override = default;

 private:
  friend class content::WebContentsUserData<StandIn>;
  explicit StandIn(content::WebContents* contents)
      : content::WebContentsUserData<StandIn>(*contents) {}
  WEB_CONTENTS_USER_DATA_KEY_DECL();
};

WEB_CONTENTS_USER_DATA_KEY_IMPL(StandIn);

bool IsStandIn(content::WebContents* contents) {
  return contents && StandIn::FromWebContents(contents);
}

// Ties the copies of one tab in the windows of a space: the live page and its
// stand-ins carry the same id. Windows find the twin of a tab by this id, so
// one tab list that drifts does not make a close or a move hit another tab.
class PageId : public content::WebContentsUserData<PageId> {
 public:
  ~PageId() override = default;

  int id() const { return id_; }

 private:
  friend class content::WebContentsUserData<PageId>;
  PageId(content::WebContents* contents, int id)
      : content::WebContentsUserData<PageId>(*contents), id_(id) {}

  const int id_;
  WEB_CONTENTS_USER_DATA_KEY_DECL();
};

WEB_CONTENTS_USER_DATA_KEY_IMPL(PageId);

// The id of the page, or 0 when it has none yet.
int GetPageId(content::WebContents* contents) {
  PageId* const page_id = contents ? PageId::FromWebContents(contents) : nullptr;
  return page_id ? page_id->id() : 0;
}

void SetPageId(content::WebContents* contents, int id) {
  if (!GetPageId(contents)) {
    PageId::CreateForWebContents(contents, id);
  }
}

int EnsurePageId(content::WebContents* contents) {
  static int next_id = 0;
  if (!GetPageId(contents)) {
    ++next_id;
    PageId::CreateForWebContents(contents, next_id);
  }
  return GetPageId(contents);
}

// The index of the tab of `tab_strip` that is a copy of `contents`, among the
// tabs that are not pinned, or TabStripModel::kNoTab.
int FindTwinTab(TabStripModel* tab_strip, content::WebContents* contents) {
  const int id = GetPageId(contents);
  if (!id) {
    return TabStripModel::kNoTab;
  }
  for (int index = tab_strip->IndexOfFirstNonPinnedTab();
       index < tab_strip->count(); ++index) {
    if (GetPageId(tab_strip->GetWebContentsAt(index)) == id) {
      return index;
    }
  }
  return TabStripModel::kNoTab;
}

std::unique_ptr<content::WebContents> MakeStandIn(
    content::WebContents* source,
    Profile* profile) {
  std::unique_ptr<content::WebContents> contents =
      content::WebContents::Create(content::WebContents::CreateParams(profile));
  SetPageId(contents.get(), EnsurePageId(source));
  if (source->GetController().GetLastCommittedEntry() &&
      !source->GetController().GetLastCommittedEntry()->IsInitialEntry()) {
    // No reload: the stand-in keeps the history and the title, and never
    // loads.
    contents->GetController().CopyStateFrom(&source->GetController(),
                                            /*needs_reload=*/false);
  } else {
    // A page that has not committed yet, as a new tab: its address and title
    // as one entry, restored without loading.
    std::vector<std::unique_ptr<content::NavigationEntry>> entries;
    entries.push_back(content::NavigationEntry::Create());
    entries.back()->SetURL(source->GetVisibleURL());
    entries.back()->SetVirtualURL(source->GetVisibleURL());
    // The title the tab shows, as "New Tab" for a new tab.
    tabs::TabInterface* const tab =
        tabs::TabInterface::MaybeGetFromContents(source);
    std::u16string title = tab && TabUIHelper::From(tab)
                               ? TabUIHelper::From(tab)->GetTitle()
                               : source->GetTitle();
    if (source->GetVisibleURL() == chrome::ChromeUINewTabURLAsGURL()) {
      title = l10n_util::GetStringUTF16(IDS_NEW_TAB_TITLE);
    }
    entries.back()->SetTitle(title);
    contents->GetController().Restore(0, content::RestoreType::kRestored,
                                      &entries);
  }
  StandIn::CreateForWebContents(contents.get());
  return contents;
}

BrowserWidget* GetWidget(BrowserWindowInterface* browser) {
  BrowserView* const view = BrowserView::GetBrowserViewForBrowser(browser);
  return view ? view->browser_widget() : nullptr;
}

// The place of a tab among the tabs that are not pinned, or -1 for a pinned
// one.
int SharedIndex(TabStripModel* tab_strip, int index) {
  const int first = tab_strip->IndexOfFirstNonPinnedTab();
  return index < first ? -1 : index - first;
}

int StripIndex(TabStripModel* tab_strip, int shared_index) {
  return tab_strip->IndexOfFirstNonPinnedTab() + shared_index;
}

// The place among the tabs of `tab_strip` that are not pinned of one that shows
// `url` and is not in `except`, or -1.
int FindSharedPage(TabStripModel* tab_strip,
                   const GURL& url,
                   const std::set<int>& except) {
  for (int index = tab_strip->IndexOfFirstNonPinnedTab();
       index < tab_strip->count(); ++index) {
    const int shared = SharedIndex(tab_strip, index);
    if (!except.contains(shared) &&
        tab_strip->GetWebContentsAt(index)->GetVisibleURL() == url) {
      return shared;
    }
  }
  return -1;
}

class SpaceTabs : public TabStripModelObserver {
 public:
  static SpaceTabs& Get() {
    static base::NoDestructor<SpaceTabs> space_tabs;
    return *space_tabs;
  }

  bool Share(BrowserWindowInterface* browser,
             bool drop_own_tab,
             bool match_own_tabs) {
    if (IsWatched(browser)) {
      return false;
    }
    bool dropped = false;
    const std::vector<BrowserWindowInterface*> twins = Twins(browser);
    TabStripModel* const tab_strip = browser->GetTabStripModel();
    if (!twins.empty() && !tab_strip->empty()) {
      base::AutoReset<bool> mirroring(&mirroring_, true);
      TabStripModel* const source = twins.front()->GetTabStripModel();
      const int source_first = source->IndexOfFirstNonPinnedTab();
      const int source_count = source->count() - source_first;
      std::vector<content::WebContents*> own_tabs;
      for (int index = tab_strip->IndexOfFirstNonPinnedTab();
           index < tab_strip->count(); ++index) {
        own_tabs.push_back(tab_strip->GetWebContentsAt(index));
      }
      for (int shared = 0; shared < source_count; ++shared) {
        tab_strip->InsertWebContentsAt(
            StripIndex(tab_strip, shared),
            MakeStandIn(source->GetWebContentsAt(source_first + shared),
                        browser->GetProfile()),
            AddTabTypes::ADD_NONE);
      }
      // The tabs of the space that a tab of `browser` stands for already.
      std::set<int> matched;
      for (content::WebContents* const own : own_tabs) {
        int shared = -1;
        if (drop_own_tab && source_count > 0) {
          shared = std::max(0, SharedIndex(source, source->active_index()));
        } else if (match_own_tabs) {
          shared = FindSharedPage(source, own->GetVisibleURL(), matched);
        }
        if (shared < 0) {
          // A tab the space lacks joins it in every window.
          for (BrowserWindowInterface* twin : twins) {
            TabStripModel* const other = twin->GetTabStripModel();
            other->InsertWebContentsAt(other->count(),
                                       MakeStandIn(own, twin->GetProfile()),
                                       AddTabTypes::ADD_NONE);
          }
          continue;
        }
        matched.insert(shared);
        if (own == tab_strip->GetActiveWebContents()) {
          tab_strip->ActivateTabAt(StripIndex(tab_strip, shared));
        }
        tab_strip->CloseWebContentsAt(tab_strip->GetIndexOfWebContents(own),
                                      TabCloseTypes::CLOSE_NONE);
        dropped = true;
      }
      if (dropped) {
        // The window the user is in shows the live page; the other keeps a
        // still of it. A click on the tab it already shows would not select it
        // again.
        PostTakePage(browser);
      }
    }
    Watch(browser);
    // The new tab may have loaded before the window watched it.
    for (int index = tab_strip->IndexOfFirstNonPinnedTab();
         index < tab_strip->count(); ++index) {
      RefreshStandIns(tab_strip->GetWebContentsAt(index));
    }
    LogTabs("shared", browser);
    for (BrowserWindowInterface* twin : twins) {
      LogTabs("twin", twin);
    }
    return dropped;
  }

  static void LogTabs(const char* label, BrowserWindowInterface* browser) {
    if (!VLOG_IS_ON(1)) {
      return;
    }
    TabStripModel* const tab_strip = browser->GetTabStripModel();
    std::string titles;
    for (int index = 0; index < tab_strip->count(); ++index) {
      content::WebContents* const contents = tab_strip->GetWebContentsAt(index);
      titles += "[" + std::string(IsStandIn(contents) ? "stand-in " : "") +
                contents->GetVisibleURL().spec() + "] ";
    }
    VLOG(1) << "spaces: " << label << " " << browser->GetSessionID()
            << " pinned " << tab_strip->IndexOfFirstNonPinnedTab() << ": "
            << titles;
  }

  // TabStripModelObserver:
  void OnTabStripModelChanged(
      TabStripModel* tab_strip,
      const TabStripModelChange& change,
      const TabStripSelectionChange& selection) override {
    // The pin state of each removed tab when it left, as the tab strip only
    // reports the removal once the pinned tabs end elsewhere.
    std::vector<bool> removed_pinned;
    if (change.type() == TabStripModelChange::kRemoved) {
      for (const auto& removed : change.GetRemove()->contents) {
        const auto found = removing_pinned_.find(removed.tab.get());
        removed_pinned.push_back(found != removing_pinned_.end());
        if (found != removing_pinned_.end()) {
          removing_pinned_.erase(found);
        }
      }
    }
    // Memory Saver discards a tab by giving it a new page: the page stays the
    // same one to the other windows.
    if (change.type() == TabStripModelChange::kReplaced) {
      const TabStripModelChange::Replace* const replace = change.GetReplace();
      if (const int page_id = GetPageId(replace->old_contents)) {
        SetPageId(replace->new_contents, page_id);
      }
    }
    BrowserWindowInterface* const browser = MirroredBrowser(tab_strip);
    if (!browser) {
      return;
    }
    base::AutoReset<bool> mirroring(&mirroring_, true);
    const std::vector<BrowserWindowInterface*> twins = Twins(browser);
    VLOG(1) << "spaces: change " << static_cast<int>(change.type()) << " in "
            << browser->GetSessionID() << " to " << twins.size() << " twins";
    switch (change.type()) {
      case TabStripModelChange::kInserted:
        for (const auto& inserted : change.GetInsert()->contents) {
          const int shared = SharedIndex(tab_strip, inserted.index);
          if (shared < 0) {
            continue;
          }
          for (BrowserWindowInterface* twin : twins) {
            TabStripModel* const other = twin->GetTabStripModel();
            other->InsertWebContentsAt(
                std::min(StripIndex(other, shared), other->count()),
                MakeStandIn(inserted.contents, twin->GetProfile()),
                AddTabTypes::ADD_NONE);
          }
        }
        break;
      case TabStripModelChange::kRemoved: {
        const std::vector<TabStripModelChange::RemovedTab>& removed_tabs =
            change.GetRemove()->contents;
        // The first tab that was not pinned, before the removal.
        const int old_first =
            tab_strip->IndexOfFirstNonPinnedTab() +
            static_cast<int>(std::ranges::count(removed_pinned, true));
        for (size_t i = 0; i < removed_tabs.size(); ++i) {
          // Pinned tabs stay out of the space.
          if (removed_pinned[i]) {
            continue;
          }
          const TabStripModelChange::RemovedTab& removed = removed_tabs[i];
          if (TabRemoveReasonUtils::WillDeleteWebContents(
                  removed.remove_reason) &&
              CloseLivePageHere(browser, removed.contents,
                                removed.index - old_first,
                                selection.old_contents == removed.contents)) {
            continue;
          }
          for (BrowserWindowInterface* twin : twins) {
            TabStripModel* const other = twin->GetTabStripModel();
            const int index = FindTwinTab(other, removed.contents);
            if (index != TabStripModel::kNoTab) {
              other->CloseWebContentsAt(index, TabCloseTypes::CLOSE_NONE);
            }
          }
        }
        break;
      }
      case TabStripModelChange::kMoved: {
        const TabStripModelChange::Move* const move = change.GetMove();
        // A tab that is pinned or unpinned moves across the pinned boundary:
        // OnTabPinnedStateChanged() mirrors it.
        const int from = SharedIndex(tab_strip, move->from_index);
        const int to = SharedIndex(tab_strip, move->to_index);
        if (from < 0 || to < 0) {
          break;
        }
        for (BrowserWindowInterface* twin : twins) {
          TabStripModel* const other = twin->GetTabStripModel();
          const int other_from = FindTwinTab(other, move->contents);
          if (other_from != TabStripModel::kNoTab) {
            other->MoveWebContentsAt(
                other_from, std::min(StripIndex(other, to), other->count() - 1),
                /*select_after_move=*/false);
          }
        }
        break;
      }
      default:
        break;
    }
    if (selection.active_tab_changed() &&
        selection.reason != CHANGE_REASON_REPLACED &&
        IsStandIn(selection.new_contents)) {
      PostTakePage(browser);
    }
  }

  void OnTabChangedAt(tabs::TabInterface* tab,
                      TabChangeType change_type) override {
    if (change_type == TabChangeType::kAll) {
      RefreshStandIns(tab->GetContents());
    }
  }

  void OnTabWillBeRemoved(tabs::TabInterface* tab, int index) override {
    if (tab->IsPinned()) {
      removing_pinned_.insert(tab);
    }
  }

  void OnTabPinnedStateChanged(tabs::TabInterface* tab, int index) override {
    if (mirroring_) {
      return;
    }
    // The tab strip is still in the pin, and other observers may change the
    // other windows from it: the twins follow once it is done.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(
                       [](tabs::TabHandle handle) {
                         if (tabs::TabInterface* const tab = handle.Get()) {
                           Get().MirrorPinState(tab);
                         }
                       },
                       tab->GetHandle()));
  }

  void OnTabStripModelDestroyed(TabStripModel* tab_strip) override {
    subscriptions_.erase(tab_strip);
  }

  // A pinned tab leaves the space, and an unpinned one joins it.
  void MirrorPinState(tabs::TabInterface* tab) {
    // A tab in a drag between windows is in no window.
    BrowserWindowInterface* const owner = tab->GetBrowserWindowInterface();
    if (!owner) {
      return;
    }
    TabStripModel* const tab_strip = owner->GetTabStripModel();
    BrowserWindowInterface* const browser = MirroredBrowser(tab_strip);
    if (!browser) {
      return;
    }
    base::AutoReset<bool> mirroring(&mirroring_, true);
    for (BrowserWindowInterface* twin : Twins(browser)) {
      TabStripModel* const other = twin->GetTabStripModel();
      const int other_index = FindTwinTab(other, tab->GetContents());
      if (!tab->IsPinned()) {
        if (other_index == TabStripModel::kNoTab) {
          other->InsertWebContentsAt(
              std::min(StripIndex(other, SharedIndex(
                                             tab_strip,
                                             tab_strip->GetIndexOfTab(tab))),
                       other->count()),
              MakeStandIn(tab->GetContents(), twin->GetProfile()),
              AddTabTypes::ADD_NONE);
        }
        continue;
      }
      if (other_index == TabStripModel::kNoTab) {
        continue;
      }
      content::WebContents* const copy = other->GetWebContentsAt(other_index);
      if (IsStandIn(tab->GetContents()) && !IsStandIn(copy)) {
        // The pin keeps the live page.
        tab_strip->DiscardWebContents(
            tab->GetContents(),
            other->DiscardWebContents(copy,
                                      MakeStandIn(copy, twin->GetProfile())));
      }
      other->CloseWebContentsAt(other_index, TabCloseTypes::CLOSE_NONE);
    }
  }

  // Moves the live page of the tab `browser` shows into it.
  void TakePage(BrowserWindowInterface* browser) {
    TabStripModel* const tab_strip = browser->GetTabStripModel();
    content::WebContents* const stand_in = tab_strip->GetActiveWebContents();
    if (!IsStandIn(stand_in)) {
      return;
    }
    base::AutoReset<bool> mirroring(&mirroring_, true);
    for (BrowserWindowInterface* twin : Twins(browser)) {
      TabStripModel* const other = twin->GetTabStripModel();
      const int other_index = FindTwinTab(other, stand_in);
      if (other_index == TabStripModel::kNoTab) {
        continue;
      }
      content::WebContents* const live = other->GetWebContentsAt(other_index);
      if (IsStandIn(live)) {
        continue;
      }
      std::unique_ptr<content::WebContents> page = other->DiscardWebContents(
          live, MakeStandIn(live, twin->GetProfile()));
      std::unique_ptr<content::WebContents> old_stand_in =
          tab_strip->DiscardWebContents(stand_in, std::move(page));
      // Memory Saver loads a page again only in the tab it discarded.
      if (live->WasDiscarded() &&
          !live->GetPrimaryMainFrame()->IsRenderFrameLive()) {
        live->GetController().SetNeedsReload();
        live->GetController().LoadIfNecessary();
      }
      LogTabs("took", browser);
      LogTabs("gave", twin);
      return;
    }
    // No window holds the page, as after a restore: the stand-in loads.
    stand_in->RemoveUserData(StandIn::UserDataKey());
    stand_in->GetController().SetNeedsReload();
    stand_in->GetController().LoadIfNecessary();
  }

  // Gives the stand-ins of `contents` in the other windows its history and
  // title again.
  void RefreshStandIns(content::WebContents* contents) {
    if (mirroring_ || IsStandIn(contents)) {
      return;
    }
    // A stand-in follows the history and the title of the live page.
    for (BrowserWindowInterface* browser : GetAllBrowserWindowInterfaces()) {
      TabStripModel* const tab_strip = browser->GetTabStripModel();
      const int index = tab_strip->GetIndexOfWebContents(contents);
      if (index == TabStripModel::kNoTab) {
        continue;
      }
      if (SharedIndex(tab_strip, index) < 0) {
        return;
      }
      base::AutoReset<bool> mirroring(&mirroring_, true);
      for (BrowserWindowInterface* twin : Twins(browser)) {
        TabStripModel* const other = twin->GetTabStripModel();
        const int other_index = FindTwinTab(other, contents);
        if (other_index == TabStripModel::kNoTab) {
          continue;
        }
        content::WebContents* const stand_in =
            other->GetWebContentsAt(other_index);
        if (IsStandIn(stand_in)) {
          std::unique_ptr<content::WebContents> fresh =
              MakeStandIn(contents, twin->GetProfile());
          content::WebContents* const fresh_contents = fresh.get();
          other->DiscardWebContents(stand_in, std::move(fresh));
          // A swap in a tab that is not shown draws nothing by itself: the
          // tab redraws its title and icon on a change.
          fresh_contents->NotifyNavigationStateChanged(
              static_cast<content::InvalidateTypes>(
                  content::INVALIDATE_TYPE_TAB |
                  content::INVALIDATE_TYPE_TITLE));
          VLOG(1) << "spaces: refreshed stand-in in " << twin->GetSessionID()
                  << " to " << fresh_contents->GetTitle();
        }
      }
      return;
    }
  }

 private:
  friend class base::NoDestructor<SpaceTabs>;
  SpaceTabs() = default;

  bool IsWatched(BrowserWindowInterface* browser) {
    return subscriptions_.contains(browser->GetTabStripModel());
  }

  void Watch(BrowserWindowInterface* browser) {
    browser->GetTabStripModel()->AddObserver(this);
    // Back in a window, the tab it shows takes its page.
    subscriptions_[browser->GetTabStripModel()] =
        browser->RegisterDidBecomeActive(
            base::BindRepeating([](BrowserWindowInterface* active) {
              Get().PostTakePage(active);
            }));
  }

  static BrowserWindowInterface* FindBrowser(TabStripModel* tab_strip) {
    for (BrowserWindowInterface* browser : GetAllBrowserWindowInterfaces()) {
      if (browser->GetTabStripModel() == tab_strip) {
        return browser;
      }
    }
    return nullptr;
  }

  // The browsers of the space of `browser` in the other windows.
  static std::vector<BrowserWindowInterface*> Twins(
      BrowserWindowInterface* browser) {
    std::vector<BrowserWindowInterface*> twins;
    const std::string space_id = GetSpaceId(browser);
    BrowserWidget* const widget = GetWidget(browser);
    if (space_id.empty()) {
      return twins;
    }
    for (BrowserWindowInterface* other : GetAllBrowserWindowInterfaces()) {
      if (other != browser && GetSpaceId(other) == space_id &&
          other->GetProfile() == browser->GetProfile() &&
          GetWidget(other) != widget && !other->IsDeleteScheduled() &&
          !other->GetTabStripModel()->closing_all() &&
          Get().IsWatched(other)) {
        twins.push_back(other);
      }
    }
    return twins;
  }

  void PostTakePage(BrowserWindowInterface* browser) {
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(
                       [](base::WeakPtr<BrowserWindowInterface> browser) {
                         if (browser) {
                           Get().TakePage(browser.get());
                         }
                       },
                       browser->GetWeakPtr()));
  }

  // The browser whose change in `tab_strip` the twins mirror, or nullptr.
  // A window that closes takes only its own copy of the space: the other
  // windows keep their tabs.
  BrowserWindowInterface* MirroredBrowser(TabStripModel* tab_strip) {
    if (mirroring_ || tab_strip->closing_all()) {
      return nullptr;
    }
    BrowserWindowInterface* const browser = FindBrowser(tab_strip);
    if (!browser || browser->IsDeleteScheduled()) {
      return nullptr;
    }
    return browser;
  }

  // `removed` is a stand-in that closed in `browser`. When the live page in
  // another window can ask to stay (beforeunload), it moves to `browser` and
  // closes there: its prompt shows to the user who closed the tab, and its
  // removal mirrors like any other. Returns whether it did so.
  bool CloseLivePageHere(BrowserWindowInterface* browser,
                         content::WebContents* removed,
                         int shared,
                         bool active) {
    if (!IsStandIn(removed) || browser->GetTabStripModel()->empty()) {
      return false;
    }
    for (BrowserWindowInterface* twin : Twins(browser)) {
      TabStripModel* const other = twin->GetTabStripModel();
      const int other_index = FindTwinTab(other, removed);
      if (other_index == TabStripModel::kNoTab) {
        continue;
      }
      content::WebContents* const live = other->GetWebContentsAt(other_index);
      if (IsStandIn(live)) {
        continue;
      }
      if (!live->NeedToFireBeforeUnloadOrUnloadEvents()) {
        return false;
      }
      std::unique_ptr<content::WebContents> page = other->DiscardWebContents(
          live, MakeStandIn(live, twin->GetProfile()));
      // The tab strip of `browser` is still notifying its observers.
      base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
          FROM_HERE,
          base::BindOnce(
              [](base::WeakPtr<BrowserWindowInterface> browser,
                 std::unique_ptr<content::WebContents> page, int shared,
                 bool active) {
                // ponytail: a window gone before this task drops the page;
                // its stand-ins in other windows load when picked.
                if (browser && !browser->IsDeleteScheduled()) {
                  Get().ClosePage(browser.get(), std::move(page), shared,
                                  active);
                }
              },
              browser->GetWeakPtr(), std::move(page), shared, active));
      return true;
    }
    return false;
  }

  // Puts `page` back at `shared` in `browser`, where its twins already hold
  // stand-ins of it, and closes it.
  void ClosePage(BrowserWindowInterface* browser,
                 std::unique_ptr<content::WebContents> page,
                 int shared,
                 bool active) {
    TabStripModel* const tab_strip = browser->GetTabStripModel();
    content::WebContents* const contents = page.get();
    {
      base::AutoReset<bool> mirroring(&mirroring_, true);
      tab_strip->InsertWebContentsAt(
          std::min(StripIndex(tab_strip, shared), tab_strip->count()),
          std::move(page),
          active ? AddTabTypes::ADD_ACTIVE : AddTabTypes::ADD_NONE);
    }
    tab_strip->CloseWebContentsAt(tab_strip->GetIndexOfWebContents(contents),
                                  TabCloseTypes::CLOSE_USER_GESTURE);
  }

  bool mirroring_ = false;
  // Pinned tabs that are being removed, until the removal is reported.
  std::set<raw_ptr<const tabs::TabInterface>, std::less<>> removing_pinned_;
  std::map<const TabStripModel*, base::CallbackListSubscription> subscriptions_;
};

}  // namespace

bool ShareSpaceTabs(BrowserWindowInterface* browser,
                    bool drop_own_tab,
                    bool match_own_tabs) {
  return SpaceTabs::Get().Share(browser, drop_own_tab, match_own_tabs);
}

void TakeSpacePage(BrowserWindowInterface* browser) {
  SpaceTabs::Get().TakePage(browser);
}

}  // namespace spaces
