// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/space_tabs.h"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <optional>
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
#include "base/task/bind_post_task.h"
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
#include "chrome/browser/ui/tabs/tab_group_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model_observer.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"
#include "chrome/browser/ui/views/frame/contents_container_view.h"
#include "chrome/browser/ui/views/frame/space_config.h"
#include "chrome/browser/ui/views/frame/space_page_still.h"
#include "components/sessions/core/session_id.h"
#include "components/split_tabs/split_tab_id.h"
#include "components/split_tabs/split_tab_visual_data.h"
#include "components/tab_groups/tab_group_id.h"
#include "components/tab_groups/tab_group_visual_data.h"
#include "components/tabs/public/split_tab_data.h"
#include "components/tabs/public/tab_group.h"
#include "components/tabs/public/tab_interface.h"
#include "content/public/browser/favicon_status.h"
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

// The index of the tab of `tab_strip` that holds a copy of the page `id`, among
// the tabs that are not pinned, or TabStripModel::kNoTab.
int FindTabOfPage(TabStripModel* tab_strip, int id) {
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

// The same, for the page that `contents` is a copy of.
int FindTwinTab(TabStripModel* tab_strip, content::WebContents* contents) {
  return FindTabOfPage(tab_strip, GetPageId(contents));
}

bool HasCommittedPage(content::WebContents* contents) {
  content::NavigationEntry* const entry =
      contents->GetController().GetLastCommittedEntry();
  return entry && !entry->IsInitialEntry();
}

// The title a stand-in of `source` shows.
std::u16string GetPageTitle(content::WebContents* source) {
  if (HasCommittedPage(source)) {
    return source->GetController().GetLastCommittedEntry()->GetTitle();
  }
  if (source->GetVisibleURL() == chrome::ChromeUINewTabURLAsGURL()) {
    return l10n_util::GetStringUTF16(IDS_NEW_TAB_TITLE);
  }
  tabs::TabInterface* const tab =
      tabs::TabInterface::MaybeGetFromContents(source);
  return tab && TabUIHelper::From(tab) ? TabUIHelper::From(tab)->GetTitle()
                                       : source->GetTitle();
}

// Makes a stand-in of `source`. It was last active when `replaced`, the page it
// takes the place of, was, or else when `source` was: the order of Ctrl+Tab
// does not change.
std::unique_ptr<content::WebContents> MakeStandIn(
    content::WebContents* source,
    Profile* profile,
    content::WebContents* replaced = nullptr) {
  content::WebContents* const last_active = replaced ? replaced : source;
  content::WebContents::CreateParams parameters(profile);
  parameters.last_active_time_ticks = last_active->GetLastActiveTimeTicks();
  parameters.last_active_time = last_active->GetLastActiveTime();
  std::unique_ptr<content::WebContents> contents =
      content::WebContents::Create(parameters);
  SetPageId(contents.get(), EnsurePageId(source));
  if (HasCommittedPage(source)) {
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
    entries.back()->SetTitle(GetPageTitle(source));
    contents->GetController().Restore(0, content::RestoreType::kRestored,
                                      &entries);
  }
  StandIn::CreateForWebContents(contents.get());
  return contents;
}

// Whether `stand_in` still has the history of `live`, so that only its title
// and its icon can be out of date.
bool HasSameHistory(content::WebContents* stand_in,
                    content::WebContents* live) {
  if (!HasCommittedPage(live)) {
    return stand_in->GetController().GetEntryCount() == 1 &&
           stand_in->GetVisibleURL() == live->GetVisibleURL();
  }
  content::NavigationController& copy = stand_in->GetController();
  content::NavigationController& original = live->GetController();
  return copy.GetEntryCount() == original.GetEntryCount() &&
         copy.GetLastCommittedEntryIndex() ==
             original.GetLastCommittedEntryIndex() &&
         copy.GetLastCommittedEntry()->GetURL() ==
             original.GetLastCommittedEntry()->GetURL() &&
         copy.GetLastCommittedEntry()->GetVirtualURL() ==
             original.GetLastCommittedEntry()->GetVirtualURL();
}

BrowserWidget* GetWidget(BrowserWindowInterface* browser) {
  BrowserView* const view = BrowserView::GetBrowserViewForBrowser(browser);
  return view ? view->browser_widget() : nullptr;
}

// The view of `browser` that shows `contents`, or nullptr when it shows none.
ContentsWebView* FindContentsView(BrowserWindowInterface* browser,
                                  content::WebContents* contents) {
  BrowserView* const view = BrowserView::GetBrowserViewForBrowser(browser);
  ContentsContainerView* const container =
      view ? view->GetContentsContainerViewFor(contents) : nullptr;
  return container ? container->contents_view() : nullptr;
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

bool HasVisited(content::WebContents* contents, const GURL& url) {
  content::NavigationController& controller = contents->GetController();
  for (int index = 0; index < controller.GetEntryCount(); ++index) {
    if (controller.GetEntryAtIndex(index)->GetVirtualURL() == url) {
      return true;
    }
  }
  return false;
}

// For each of `own_tabs`, the tabs of a window that comes back, the place among
// the shared tabs of `source` of the tab it stands for, or -1 when the space
// lacks it.
std::vector<int> MatchOwnTabs(
    TabStripModel* source,
    const std::vector<content::WebContents*>& own_tabs) {
  std::vector<int> matches;
  std::set<int> matched;
  for (content::WebContents* const own : own_tabs) {
    const int shared = FindSharedPage(source, own->GetVisibleURL(), matched);
    matches.push_back(shared);
    if (shared >= 0) {
      matched.insert(shared);
    }
  }
  // A tab that went on to another page in the space is found by its place. Its
  // history tells it from another tab, which must not get lost.
  const int source_count = source->count() - source->IndexOfFirstNonPinnedTab();
  const int last = std::min(source_count, static_cast<int>(own_tabs.size()));
  for (int shared = 0; shared < last; ++shared) {
    if (matches[shared] < 0 && !matched.contains(shared) &&
        HasVisited(source->GetWebContentsAt(StripIndex(source, shared)),
                   own_tabs[shared]->GetVisibleURL())) {
      matches[shared] = shared;
    }
  }
  return matches;
}

// A tab in one window and its copy in another.
struct TabCopy {
  raw_ptr<tabs::TabInterface> original;
  raw_ptr<tabs::TabInterface> copy;
};

// Whether the split of `tab` holds the same tabs in both windows.
bool HasSameSplit(const std::vector<TabCopy>& tabs, const TabCopy& tab) {
  return tab.original->IsSplit() && tab.copy->IsSplit() &&
         std::ranges::all_of(tabs, [&tab](const TabCopy& other) {
           return (other.original->GetSplit() == tab.original->GetSplit()) ==
                  (other.copy->GetSplit() == tab.copy->GetSplit());
         });
}

void Unsplit(TabStripModel* tab_strip, tabs::TabInterface* tab) {
  if (tab->IsSplit()) {
    tab_strip->RemoveSplit(tab->GetSplit().value());
  }
}

void Ungroup(TabStripModel* tab_strip, tabs::TabInterface* tab) {
  if (tab->GetGroup()) {
    tab_strip->RemoveFromGroup({tab_strip->GetIndexOfTab(tab)});
  }
}

// Gives the tabs `target` shares with `source` the order, the groups and the
// splits they have in `source`. What matches already stays as it is, and the
// other tabs of `target` keep theirs. A group has an id of its own in each
// window, as code outside the spaces finds the window of a group by its id.
// Whether a group is collapsed is up to each window, like its active tab.
void CopyLayout(TabStripModel* source, TabStripModel* target) {
  std::vector<TabCopy> tabs;
  for (int index = source->IndexOfFirstNonPinnedTab(); index < source->count();
       ++index) {
    const int target_index =
        FindTwinTab(target, source->GetWebContentsAt(index));
    if (target_index != TabStripModel::kNoTab) {
      tabs.push_back(
          {source->GetTabAtIndex(index), target->GetTabAtIndex(target_index)});
    }
  }

  // What does not match goes first, as it stands in the way of the rest.
  for (const TabCopy& tab : tabs) {
    if (!HasSameSplit(tabs, tab)) {
      Unsplit(target, tab.copy);
    }
  }
  // The group in `target` of each group in `source`.
  std::map<tab_groups::TabGroupId, tab_groups::TabGroupId> groups;
  std::set<tab_groups::TabGroupId> used_groups;
  for (const TabCopy& tab : tabs) {
    const std::optional<tab_groups::TabGroupId> group =
        tab.original->GetGroup();
    const std::optional<tab_groups::TabGroupId> copy_group =
        tab.copy->GetGroup();
    if (group && copy_group && !groups.contains(*group) &&
        used_groups.insert(*copy_group).second) {
      groups.emplace(*group, *copy_group);
    }
  }
  for (const TabCopy& tab : tabs) {
    const std::optional<tab_groups::TabGroupId> group =
        tab.original->GetGroup();
    const auto found = group ? groups.find(*group) : groups.end();
    if (found == groups.end() || tab.copy->GetGroup() != found->second) {
      Ungroup(target, tab.copy);
    }
  }
  const bool in_order = std::ranges::is_sorted(
      tabs, {},
      [target](const TabCopy& tab) { return target->GetIndexOfTab(tab.copy); });
  if (!in_order) {
    // ponytail: a changed order builds every group again, expanded. Move the
    // groups as a whole if that shows.
    groups.clear();
    for (const TabCopy& tab : tabs) {
      Unsplit(target, tab.copy);
      Ungroup(target, tab.copy);
    }
    int position = target->IndexOfFirstNonPinnedTab();
    for (const TabCopy& tab : tabs) {
      target->MoveWebContentsAt(target->GetIndexOfTab(tab.copy), position,
                                /*select_after_move=*/false);
      ++position;
    }
  }

  for (const TabCopy& tab : tabs) {
    const std::optional<tab_groups::TabGroupId> group =
        tab.original->GetGroup();
    if (!group || tab.copy->GetGroup()) {
      continue;
    }
    // All at once, so that they keep their order.
    std::vector<int> indices;
    for (const TabCopy& other : tabs) {
      if (other.original->GetGroup() == group && !other.copy->GetGroup()) {
        indices.push_back(target->GetIndexOfTab(other.copy));
      }
    }
    const auto [found, is_new] =
        groups.try_emplace(*group, tab_groups::TabGroupId::GenerateNew());
    // Unlike AddToNewGroup(), this does not save the group: the group in
    // `source` is saved already.
    target->AddToGroupForRestore(indices, found->second);
  }
  for (const auto& [group, copy_group] : groups) {
    const tab_groups::TabGroupVisualData* const visuals =
        source->group_model()->GetTabGroup(group)->visual_data();
    const tab_groups::TabGroupVisualData* const copy_visuals =
        target->group_model()->GetTabGroup(copy_group)->visual_data();
    const tab_groups::TabGroupVisualData wanted(
        visuals->title(), visuals->color(), copy_visuals->is_collapsed());
    if (wanted != *copy_visuals) {
      target->ChangeTabGroupVisuals(copy_group, wanted);
    }
  }

  for (const TabCopy& tab : tabs) {
    if (!tab.original->IsSplit()) {
      continue;
    }
    const split_tabs::SplitTabId split = tab.original->GetSplit().value();
    const split_tabs::SplitTabVisualData wanted =
        *source->GetSplitData(split)->visual_data();
    if (tab.copy->IsSplit()) {
      const split_tabs::SplitTabId copy_split = tab.copy->GetSplit().value();
      if (*target->GetSplitData(copy_split)->visual_data() != wanted) {
        target->UpdateSplitLayout(copy_split, wanted.split_layout());
        target->UpdateSplitRatio(copy_split, wanted.split_ratio());
      }
      continue;
    }
    std::vector<int> indices;
    for (const TabCopy& other : tabs) {
      if (other.original->GetSplit() == split) {
        indices.push_back(target->GetIndexOfTab(other.copy));
      }
    }
    // One half alone, when `target` lacks the other, is no split.
    if (indices.size() == 2) {
      target->RestoreSplit(split_tabs::SplitTabId::GenerateNew(), indices,
                           wanted);
    }
  }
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
      const bool drop = drop_own_tab && source_count > 0;
      // The tabs of the space that a tab of `browser` stands for already.
      std::vector<int> matches(own_tabs.size(), -1);
      if (match_own_tabs && !drop) {
        matches = MatchOwnTabs(source, own_tabs);
      }
      // Both windows hold a page of a matched tab, as after a restart. The one
      // of the other window stays live.
      std::set<int> matched;
      for (size_t i = 0; i < own_tabs.size(); ++i) {
        if (matches[i] < 0) {
          continue;
        }
        matched.insert(matches[i]);
        tab_strip->DiscardWebContents(
            own_tabs[i],
            MakeStandIn(source->GetWebContentsAt(source_first + matches[i]),
                        browser->GetProfile(), own_tabs[i]));
      }
      for (int shared = 0; shared < source_count; ++shared) {
        if (matched.contains(shared)) {
          continue;
        }
        tab_strip->InsertWebContentsAt(
            StripIndex(tab_strip, shared),
            MakeStandIn(source->GetWebContentsAt(source_first + shared),
                        browser->GetProfile()),
            AddTabTypes::ADD_NONE);
      }
      CopyLayout(source, tab_strip);
      for (size_t i = 0; i < own_tabs.size(); ++i) {
        content::WebContents* const own = own_tabs[i];
        if (drop) {
          if (own == tab_strip->GetActiveWebContents()) {
            const int shared =
                std::max(0, SharedIndex(source, source->active_index()));
            tab_strip->ActivateTabAt(FindTwinTab(
                tab_strip, source->GetWebContentsAt(source_first + shared)));
          }
          tab_strip->CloseWebContentsAt(tab_strip->GetIndexOfWebContents(own),
                                        TabCloseTypes::CLOSE_NONE);
          dropped = true;
        } else if (matches[i] < 0) {
          // A tab the space lacks joins it in every window.
          for (BrowserWindowInterface* twin : twins) {
            TabStripModel* const other = twin->GetTabStripModel();
            other->InsertWebContentsAt(other->count(),
                                       MakeStandIn(own, twin->GetProfile()),
                                       AddTabTypes::ADD_NONE);
          }
        }
      }
      if (dropped || (!matched.empty() && browser->IsActive())) {
        // The window the user is in shows the live page; the other keeps a
        // still of it. A click on the tab it already shows would not select it
        // again. A restored window that is not active takes the page once it
        // becomes active.
        PostTakePage(browser);
      }
    }
    Watch(browser);
    // The new tab may have loaded before the window watched it.
    for (int index = tab_strip->IndexOfFirstNonPinnedTab();
         index < tab_strip->count(); ++index) {
      RefreshStandIns(tab_strip->GetWebContentsAt(index));
    }
    // The groups and splits of its own tabs.
    MirrorLayout(browser);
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
    // A tab that joins, leaves or moves can change the group or the split
    // around it.
    if (change.type() == TabStripModelChange::kInserted ||
        change.type() == TabStripModelChange::kRemoved ||
        change.type() == TabStripModelChange::kMoved) {
      PostMirrorLayout(browser);
    }
    if (selection.active_tab_changed() &&
        selection.reason != CHANGE_REASON_REPLACED) {
      PostTakePage(browser);
    }
  }

  void TabGroupedStateChanged(TabStripModel* tab_strip,
                              std::optional<tab_groups::TabGroupId> old_group,
                              std::optional<tab_groups::TabGroupId> new_group,
                              tabs::TabInterface* tab,
                              int index) override {
    if (BrowserWindowInterface* const browser = MirroredBrowser(tab_strip)) {
      PostMirrorLayout(browser);
    }
  }

  void OnTabGroupChanged(const TabGroupChange& change) override {
    if (change.type == TabGroupChange::kEditorOpened) {
      return;
    }
    if (BrowserWindowInterface* const browser = MirroredBrowser(change.model)) {
      PostMirrorLayout(browser);
    }
  }

  void OnSplitTabChanged(const SplitTabChange& change) override {
    // The twins follow a resize once it ends.
    if (change.type == SplitTabChange::Type::kVisualsChanged &&
        change.GetVisualsChange()->is_intermediate()) {
      return;
    }
    if (BrowserWindowInterface* const browser = MirroredBrowser(change.model)) {
      PostMirrorLayout(browser);
      // The tab that joined the shown one may be a stand-in.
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
    PostMirrorLayout(browser);
  }

  // Gives the twins of `browser` the order, the groups and the splits of its
  // tabs.
  void MirrorLayout(BrowserWindowInterface* browser) {
    TabStripModel* const tab_strip = browser->GetTabStripModel();
    if (!MirroredBrowser(tab_strip)) {
      return;
    }
    base::AutoReset<bool> mirroring(&mirroring_, true);
    for (BrowserWindowInterface* twin : Twins(browser)) {
      CopyLayout(tab_strip, twin->GetTabStripModel());
      LogTabs("arranged", twin);
    }
  }

  // Moves the live pages `browser` shows into it: the page of the active tab,
  // and the one next to it in a split.
  void TakeShownPages(BrowserWindowInterface* browser) {
    TabStripModel* const tab_strip = browser->GetTabStripModel();
    tabs::TabInterface* const active = tab_strip->GetActiveTab();
    if (!active) {
      return;
    }
    std::vector<tabs::TabInterface*> shown = {active};
    if (active->IsSplit()) {
      shown = tab_strip->GetSplitData(active->GetSplit().value())->ListTabs();
    }
    for (tabs::TabInterface* const tab : shown) {
      TakePage(browser, tab->GetContents());
    }
  }

  // Moves the live page of the tab of `browser` that holds `stand_in` into it,
  // which destroys `stand_in`. Does nothing for a live page.
  void TakePage(BrowserWindowInterface* browser,
                content::WebContents* stand_in) {
    if (!IsStandIn(stand_in)) {
      return;
    }
    TabStripModel* const tab_strip = browser->GetTabStripModel();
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
      std::unique_ptr<content::WebContents> page = GivePage(twin, live);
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
    if (ContentsWebView* const view = FindContentsView(browser, stand_in)) {
      SpacePageStill::Remove(view);
    }
    stand_in->RemoveUserData(StandIn::UserDataKey());
    stand_in->GetController().SetNeedsReload();
    stand_in->GetController().LoadIfNecessary();
  }

  // Gives the stand-ins of `contents` in the other windows its history, title
  // and icon again.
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
        if (IsStandIn(stand_in) && HasSameHistory(stand_in, contents)) {
          // A page can change its title every second: no new stand-in for it.
          content::NavigationEntry* const entry =
              stand_in->GetController().GetLastCommittedEntry();
          entry->SetTitle(GetPageTitle(contents));
          if (HasCommittedPage(contents)) {
            entry->GetFavicon() =
                contents->GetController().GetLastCommittedEntry()->GetFavicon();
          }
          stand_in->NotifyNavigationStateChanged(
              static_cast<content::InvalidateTypes>(
                  content::INVALIDATE_TYPE_TAB |
                  content::INVALIDATE_TYPE_TITLE));
          VLOG(1) << "spaces: retitled stand-in in " << twin->GetSessionID()
                  << " to " << stand_in->GetTitle();
        } else if (IsStandIn(stand_in)) {
          std::unique_ptr<content::WebContents> fresh =
              MakeStandIn(contents, twin->GetProfile(), stand_in);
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
                           Get().TakeShownPages(browser.get());
                         }
                       },
                       browser->GetWeakPtr()));
  }

  // The tab strip is still in the change that calls this, which can report many
  // steps: the twins follow once it is done, in one go.
  void PostMirrorLayout(BrowserWindowInterface* browser) {
    if (!pending_layouts_.insert(browser->GetSessionID()).second) {
      return;
    }
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(
                       [](base::WeakPtr<BrowserWindowInterface> browser,
                          SessionID session_id) {
                         Get().pending_layouts_.erase(session_id);
                         if (browser) {
                           Get().MirrorLayout(browser.get());
                         }
                       },
                       browser->GetWeakPtr(), browser->GetSessionID()));
  }

  // Selects the tab of the page `id` in `browser` and takes the page. In a
  // split, the still that was clicked may be over the tab that is not active.
  void ShowPageHere(BrowserWindowInterface* browser, int id) {
    TabStripModel* const tab_strip = browser->GetTabStripModel();
    const int index = FindTabOfPage(tab_strip, id);
    if (index == TabStripModel::kNoTab) {
      return;
    }
    if (index != tab_strip->active_index()) {
      // The selection would take the pages of both halves of a split.
      base::AutoReset<bool> mirroring(&mirroring_, true);
      tab_strip->ActivateTabAt(index);
    }
    TakePage(browser, tab_strip->GetWebContentsAt(index));
  }

  // Takes the live page `live` out of `giver`, which keeps a stand-in. Where
  // the page showed, a still of it covers the stand-in.
  std::unique_ptr<content::WebContents> GivePage(BrowserWindowInterface* giver,
                                                 content::WebContents* live) {
    ContentsWebView* const view = FindContentsView(giver, live);
    std::unique_ptr<SpacePageStill> still;
    if (view) {
      const int page_id = EnsurePageId(live);
      still = std::make_unique<SpacePageStill>(
          live,
          base::BindRepeating(
              [](int id, content::WebContents* contents) {
                return IsStandIn(contents) && GetPageId(contents) == id;
              },
              page_id),
          // Later, as the page removes the still that was clicked.
          base::BindPostTaskToCurrentDefault(base::BindRepeating(
              [](base::WeakPtr<BrowserWindowInterface> browser, int id) {
                if (browser) {
                  Get().ShowPageHere(browser.get(), id);
                }
              },
              giver->GetWeakPtr(), page_id)));
    }
    std::unique_ptr<content::WebContents> page =
        giver->GetTabStripModel()->DiscardWebContents(
            live, MakeStandIn(live, giver->GetProfile()));
    if (still) {
      SpacePageStill::Show(std::move(still), view);
    }
    return page;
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
      std::unique_ptr<content::WebContents> page = GivePage(twin, live);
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
      // The page may stay: it goes back to its group, which the twins kept.
      const std::vector<BrowserWindowInterface*> twins = Twins(browser);
      if (!twins.empty()) {
        CopyLayout(twins.front()->GetTabStripModel(), tab_strip);
      }
    }
    tab_strip->CloseWebContentsAt(tab_strip->GetIndexOfWebContents(contents),
                                  TabCloseTypes::CLOSE_USER_GESTURE);
  }

  bool mirroring_ = false;
  // Browsers whose groups and splits are about to be mirrored.
  std::set<SessionID> pending_layouts_;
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
  SpaceTabs::Get().TakeShownPages(browser);
}

void TakeSpacePage(BrowserWindowInterface* browser,
                   content::WebContents* contents) {
  SpaceTabs::Get().TakePage(browser, contents);
}

}  // namespace spaces
