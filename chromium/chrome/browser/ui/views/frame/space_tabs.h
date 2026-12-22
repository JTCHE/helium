// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_TABS_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_TABS_H_

class BrowserWindowInterface;

namespace content {
class WebContents;
}

// A space shows the same tabs in every window. The browsers of one space, one
// per window, keep their tab strips in step: a tab opened, closed or moved in
// one is opened, closed or moved in the others, and groups and splits follow.
// Pinned tabs stay out of it, as they move between the spaces of a profile.
//
// The page of a tab lives in one window only. The other windows hold a
// stand-in: a page with the same history that never loads. When a window shows
// a stand-in, as when the user picks the tab or comes back to the window, the
// page moves there and the window it left gets the stand-in, under a dimmed
// still of the page with a "Show here" button.
namespace spaces {

// Call once `browser` shows its space. It first gets the tabs of the space from
// another window. Its own tabs join the space in every window, except:
// - with `drop_own_tab` its new tab closes, as in a window that opened the space
//   only to complete itself, or in a new window;
// - with `match_own_tabs` a tab the space holds already becomes a stand-in, as
//   in a window that comes back with the tabs it had.
// Returns whether it closed a tab of its own.
bool ShareSpaceTabs(BrowserWindowInterface* browser,
                    bool drop_own_tab,
                    bool match_own_tabs);

// Moves the live page of the tab `browser` shows into it, when that tab is a
// stand-in, and the one next to it in a split. Call before a stand-in leaves
// its space, so the page keeps its state.
void TakeSpacePage(BrowserWindowInterface* browser);

// The same for the tab of `browser` that holds `contents`, which is gone after
// the swap.
void TakeSpacePage(BrowserWindowInterface* browser,
                   content::WebContents* contents);

}  // namespace spaces

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_TABS_H_
