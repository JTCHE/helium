// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_TABS_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_TABS_H_

class BrowserWindowInterface;

// A space shows the same tabs in every window. The browsers of one space, one
// per window, keep their tab strips in step: a tab opened, closed or moved in
// one is opened, closed or moved in the others. Pinned tabs stay out of it, as
// they move between the spaces of a profile.
//
// The page of a tab lives in one window only. The other windows hold a
// stand-in: a page with the same history that never loads. When a window shows
// a stand-in, as when the user picks the tab or comes back to the window, the
// page moves there and the window it left gets the stand-in.
namespace spaces {

// Call once `browser` shows its space. A browser that holds only the new tab
// it opened with first gets the tabs of the space from another window, and
// with `drop_own_tab` closes that new tab, as a window that opened the space
// only to complete itself does, or a new window does. Returns whether it
// closed that tab.
bool ShareSpaceTabs(BrowserWindowInterface* browser, bool drop_own_tab);

}  // namespace spaces

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_TABS_H_
