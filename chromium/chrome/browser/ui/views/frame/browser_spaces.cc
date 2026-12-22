// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/browser_spaces.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <variant>
#include <vector>

#include "base/files/file_path.h"
#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/strings/string_number_conversions.h"
#include "base/strings/utf_string_conversions.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/browser_tabstrip.h"
#include "chrome/browser/ui/browser_window.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/spaces/space_store.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/tabs/tab_enums.h"
#include "chrome/browser/ui/tabs/tab_model.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"
#include "chrome/browser/ui/views/frame/space_config.h"
#include "chrome/browser/ui/views/frame/space_tabs.h"
#include "chrome/browser/ui/views/tabs/vertical/space_icons.h"  // nogncheck
#include "chrome/browser/ui/window_metadata/window_metadata_controller.h"
#include "chrome/grit/generated_resources.h"
#include "components/tabs/public/split_tab_collection.h"
#include "components/tabs/public/tab_group_tab_collection.h"
#include "content/public/browser/web_contents.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/models/image_model.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/point_f.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/size.h"
#include "ui/gfx/image/canvas_image_source.h"
#include "ui/gfx/image/image_skia.h"
#include "url/gurl.h"

namespace spaces {

namespace {

constexpr int kSpaceIconSize = 16;
// An emoji draws wider than its font size, so it takes a smaller one to fit.
constexpr int kSpaceEmojiSize = 12;
constexpr float kSpaceDotRadius = 4.0f;

// Draws the mark of a space: its icon or emoji, else a dot.
class SpaceIconSource : public gfx::CanvasImageSource {
 public:
  SpaceIconSource(std::string icon, SkColor color)
      : gfx::CanvasImageSource(gfx::Size(kSpaceIconSize, kSpaceIconSize)),
        icon_(std::move(icon)),
        color_(color) {}

  // gfx::CanvasImageSource:
  void Draw(gfx::Canvas* canvas) override {
    const gfx::Rect bounds(size());
    if (HasSpaceIcon(icon_)) {
      PaintSpaceIcon(canvas, bounds, icon_,
                     IsSpaceEmoji(icon_) ? kSpaceEmojiSize : kSpaceIconSize,
                     color_);
      return;
    }
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    flags.setColor(color_);
    canvas->DrawCircle(gfx::PointF(bounds.CenterPoint()), kSpaceDotRadius,
                       flags);
  }

 private:
  const std::string icon_;
  const SkColor color_;
};

// "Space N", with the smallest N that no space goes by.
std::string GetNewSpaceName(const SpaceStore& store) {
  std::vector<std::string> names;
  for (const SpaceStore::Space& space : store.spaces()) {
    // An unnamed space goes by its place, see GetSpaceName().
    names.push_back(space.name.empty()
                        ? l10n_util::GetStringFUTF8(
                              IDS_DEFAULT_SPACE_NAME,
                              base::NumberToString16(names.size() + 1))
                        : space.name);
  }
  size_t number = 1;
  while (true) {
    const std::string name = l10n_util::GetStringFUTF8(
        IDS_DEFAULT_SPACE_NAME, base::NumberToString16(number));
    if (!std::ranges::contains(names, name)) {
      return name;
    }
    ++number;
  }
}

// The places in `tab_strip` of `tabs`, in order, without the pinned ones. Both
// halves of a split move together.
std::vector<int> GetIndicesToMove(TabStripModel* tab_strip,
                                  const std::vector<tabs::TabHandle>& tabs) {
  std::vector<int> indices;
  for (int index = 0; index < tab_strip->count(); ++index) {
    const tabs::TabInterface* const tab = tab_strip->GetTabAtIndex(index);
    const bool moves =
        !tab->IsPinned() &&
        std::ranges::any_of(tabs, [tab](tabs::TabHandle handle) {
          const tabs::TabInterface* const other = handle.Get();
          return other &&
                 (other == tab ||
                  (tab->GetSplit() && tab->GetSplit() == other->GetSplit()));
        });
    if (moves) {
      indices.push_back(index);
    }
  }
  return indices;
}

// Moves the tabs at `indices` of `source` to the end of `target`, with their
// pages, groups and splits. Unlike chrome::MoveTabsToExistingWindow(), it does
// not show `target`.
void MoveTabsWithinProfile(BrowserWindowInterface* source,
                           BrowserWindowInterface* target,
                           const std::vector<int>& indices) {
  TabStripModel* const source_tabs = source->GetTabStripModel();
  TabStripModel* const target_tabs = target->GetTabStripModel();
  // The page of a tab may live in another window, which drops it once the tab
  // leaves the space.
  for (const int index : indices) {
    TakeSpacePage(source, source_tabs->GetWebContentsAt(index));
  }
  for (auto& detached :
       source_tabs->DetachTabsAndCollectionsForInsertion(indices)) {
    if (auto* const tab =
            std::get_if<std::unique_ptr<DetachedTab>>(&detached)) {
      target_tabs->InsertDetachedTabAt(
          target_tabs->count(), std::move((*tab)->tab), AddTabTypes::ADD_NONE);
      continue;
    }
    auto& collection =
        std::get<std::unique_ptr<DetachedTabCollection>>(detached);
    if (std::holds_alternative<std::unique_ptr<tabs::TabGroupTabCollection>>(
            collection->collection_)) {
      target_tabs->InsertDetachedTabGroupAt(std::move(collection),
                                            target_tabs->count());
    } else {
      target_tabs->InsertDetachedSplitTabAt(std::move(collection),
                                            target_tabs->count(),
                                            /*pinned=*/false);
    }
  }
}

// Opens the pages at `indices` of `source` again in `target`, and closes them
// in `source`: a page cannot change its profile.
// ponytail: the history and the groups stay behind, as in SetSpaceProfile(),
// and a page that refuses to close is then open in both spaces.
void ReopenTabs(BrowserWindowInterface* source,
                BrowserWindowInterface* target,
                const std::vector<int>& indices) {
  TabStripModel* const source_tabs = source->GetTabStripModel();
  std::vector<tabs::TabHandle> moved;
  for (const int index : indices) {
    moved.push_back(source_tabs->GetTabAtIndex(index)->GetHandle());
    chrome::AddTabAt(target,
                     source_tabs->GetWebContentsAt(index)->GetVisibleURL(),
                     /*index=*/-1, /*foreground=*/false);
  }
  for (const tabs::TabHandle handle : moved) {
    const int index = source_tabs->GetIndexOfTab(handle.Get());
    if (index != TabStripModel::kNoTab) {
      source_tabs->CloseWebContentsAt(
          index, TabCloseTypes::CLOSE_USER_GESTURE |
                     TabCloseTypes::CLOSE_CREATE_HISTORICAL_TAB);
    }
  }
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
  space.name = GetNewSpaceName(store);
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

bool IsShownSpace(BrowserWindowInterface* browser) {
  BrowserView* const browser_view =
      BrowserView::GetBrowserViewForBrowser(browser);
  return !browser_view || !browser_view->browser_widget() ||
         browser_view->browser_widget()->browser_view() == browser_view;
}

void MoveTabsToSpace(const std::vector<tabs::TabHandle>& tabs,
                     BrowserWindowInterface* space) {
  // A tab may have closed while the menu was open.
  const auto open_tab = std::ranges::find_if(
      tabs, [](tabs::TabHandle handle) { return handle.Get() != nullptr; });
  if (open_tab == tabs.end()) {
    return;
  }
  BrowserWindowInterface* const source =
      open_tab->Get()->GetBrowserWindowInterface();
  if (!source || source == space) {
    return;
  }
  TabStripModel* const source_tabs = source->GetTabStripModel();
  const std::vector<int> indices = GetIndicesToMove(source_tabs, tabs);
  if (indices.empty()) {
    return;
  }
  // A space closes with its last tab.
  if (static_cast<int>(indices.size()) == source_tabs->count()) {
    chrome::AddTabAt(source, GURL(), /*index=*/-1, /*foreground=*/true);
  }
  if (source->GetProfile() == space->GetProfile()) {
    MoveTabsWithinProfile(source, space, indices);
  } else {
    ReopenTabs(source, space, indices);
  }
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
  const SpaceTheme* const theme = SpaceTheme::From(space);
  return ui::ImageModel::FromImageGenerator(
      base::BindRepeating(
          [](const std::string& icon, std::optional<SpaceColor> color,
             const ui::ColorProvider* color_provider) {
            return gfx::CanvasImageSource::MakeImageSkia<SpaceIconSource>(
                icon, color ? SpaceTheme::GetSeedColor(*color)
                            : color_provider->GetColor(ui::kColorMenuIcon));
          },
          theme->icon(), theme->color()),
      gfx::Size(kSpaceIconSize, kSpaceIconSize));
}

}  // namespace spaces
