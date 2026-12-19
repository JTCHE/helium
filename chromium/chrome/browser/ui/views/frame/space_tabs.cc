// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/space_tabs.h"

#include <algorithm>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "base/auto_reset.h"
#include "base/logging.h"
#include "base/callback_list.h"
#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/profiles/profile.h"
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

std::unique_ptr<content::WebContents> MakeStandIn(
    content::WebContents* source,
    Profile* profile) {
  std::unique_ptr<content::WebContents> contents =
      content::WebContents::Create(content::WebContents::CreateParams(profile));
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

class SpaceTabs : public TabStripModelObserver {
 public:
  static SpaceTabs& Get() {
    static base::NoDestructor<SpaceTabs> space_tabs;
    return *space_tabs;
  }

  void Share(BrowserWindowInterface* browser, bool drop_own_tab) {
    if (IsWatched(browser)) {
      return;
    }
    const std::vector<BrowserWindowInterface*> twins = Twins(browser);
    TabStripModel* const tab_strip = browser->GetTabStripModel();
    if (!twins.empty() && tab_strip->count() == 1) {
      base::AutoReset<bool> mirroring(&mirroring_, true);
      TabStripModel* const source = twins.front()->GetTabStripModel();
      const int own_count = tab_strip->count();
      const int first = source->IndexOfFirstNonPinnedTab();
      for (int index = first; index < source->count(); ++index) {
        tab_strip->InsertWebContentsAt(
            StripIndex(tab_strip, index - first),
            MakeStandIn(source->GetWebContentsAt(index), browser->GetProfile()),
            AddTabTypes::ADD_NONE);
      }
      const int own_index = tab_strip->count() - own_count;
      if (drop_own_tab && source->count() > first) {
        tab_strip->ActivateTabAt(StripIndex(
            tab_strip, source->active_index() >= first
                           ? source->active_index() - first
                           : 0));
        tab_strip->CloseWebContentsAt(own_index, TabCloseTypes::CLOSE_NONE);
      } else {
        // The new tab of a new window joins the space in every window.
        content::WebContents* const own = tab_strip->GetWebContentsAt(own_index);
        for (BrowserWindowInterface* twin : twins) {
          TabStripModel* const other = twin->GetTabStripModel();
          other->InsertWebContentsAt(
              other->count(), MakeStandIn(own, twin->GetProfile()),
              AddTabTypes::ADD_NONE);
        }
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
    // A window that closes takes only its own copy of the space: the other
    // windows keep their tabs.
    if (mirroring_ || tab_strip->closing_all()) {
      return;
    }
    BrowserWindowInterface* const browser = FindBrowser(tab_strip);
    if (browser && browser->IsDeleteScheduled()) {
      return;
    }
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
      case TabStripModelChange::kRemoved:
        for (const auto& removed : change.GetRemove()->contents) {
          const int shared = SharedIndex(tab_strip, removed.index);
          if (shared < 0) {
            continue;
          }
          for (BrowserWindowInterface* twin : twins) {
            TabStripModel* const other = twin->GetTabStripModel();
            const int index = StripIndex(other, shared);
            if (index < other->count()) {
              other->CloseWebContentsAt(index, TabCloseTypes::CLOSE_NONE);
            }
          }
        }
        break;
      case TabStripModelChange::kMoved: {
        const TabStripModelChange::Move* const move = change.GetMove();
        const int from = SharedIndex(tab_strip, move->from_index);
        const int to = SharedIndex(tab_strip, move->to_index);
        if (from < 0 || to < 0) {
          break;
        }
        for (BrowserWindowInterface* twin : twins) {
          TabStripModel* const other = twin->GetTabStripModel();
          if (StripIndex(other, std::max(from, to)) < other->count()) {
            other->MoveWebContentsAt(StripIndex(other, from),
                                     StripIndex(other, to),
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
      const int shared = SharedIndex(tab_strip, index);
      if (shared < 0) {
        return;
      }
      base::AutoReset<bool> mirroring(&mirroring_, true);
      for (BrowserWindowInterface* twin : Twins(browser)) {
        TabStripModel* const other = twin->GetTabStripModel();
        const int other_index = StripIndex(other, shared);
        if (other_index >= other->count()) {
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
    return subscriptions_.contains(browser->GetSessionID());
  }

  void Watch(BrowserWindowInterface* browser) {
    browser->GetTabStripModel()->AddObserver(this);
    // Back in a window, the tab it shows takes its page.
    subscriptions_[browser->GetSessionID()] = browser->RegisterDidBecomeActive(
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

  // Moves the live page of the tab `browser` shows into it.
  void TakePage(BrowserWindowInterface* browser) {
    TabStripModel* const tab_strip = browser->GetTabStripModel();
    content::WebContents* const stand_in = tab_strip->GetActiveWebContents();
    if (!IsStandIn(stand_in)) {
      return;
    }
    const int shared = SharedIndex(tab_strip, tab_strip->active_index());
    if (shared < 0) {
      return;
    }
    base::AutoReset<bool> mirroring(&mirroring_, true);
    for (BrowserWindowInterface* twin : Twins(browser)) {
      TabStripModel* const other = twin->GetTabStripModel();
      const int other_index = StripIndex(other, shared);
      if (other_index >= other->count()) {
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
      LogTabs("took", browser);
      LogTabs("gave", twin);
      return;
    }
    // No window holds the page, as after a restore: the stand-in loads.
    stand_in->RemoveUserData(StandIn::UserDataKey());
    stand_in->GetController().SetNeedsReload();
    stand_in->GetController().LoadIfNecessary();
  }

  bool mirroring_ = false;
  std::map<SessionID, base::CallbackListSubscription> subscriptions_;
};

}  // namespace

void ShareSpaceTabs(BrowserWindowInterface* browser, bool drop_own_tab) {
  SpaceTabs::Get().Share(browser, drop_own_tab);
}

}  // namespace spaces
