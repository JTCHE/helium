// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_CONFIG_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_CONFIG_H_

#include <string>

class BrowserWidget;
class BrowserWindowInterface;
class SpaceStore;

// The spaces of the user live in the SpaceStore. Every window that shows
// spaces is a view of the store: it holds one browser per space of the store,
// in the order of the store, with the name, color and icon of the store.
// Opening or closing a window leaves the spaces as they are. Each browser
// carries the id of its space, also in its saved session.
namespace spaces {

// The store of the browser process.
SpaceStore& GetSpaceStore();

// Whether `browser` is a space of the user, which a popup, an app or an
// off-the-record browser is not.
bool IsUserSpace(BrowserWindowInterface* browser);

// The id of the space `browser` shows, or an empty string.
std::string GetSpaceId(BrowserWindowInterface* browser);

// Returns a browser of the window that `browser`, a new browser without a
// window, joins, or null for a new window. A browser with the id of a space
// joins the last active window that lacks that space. A browser without one
// joins the last active window that lacks a space of its profile. A browser
// whose space every window holds opens a new window.
BrowserWindowInterface* FindWindowToJoin(BrowserWindowInterface* browser,
                                         const std::string& space_id);

// Call once `browser` is in `widget`, its window. Gives it the space
// `space_id`, or the first space of its profile that its window lacks, or a
// new space, then brings every window in line with the store.
void OnSpaceBrowserAdded(BrowserWindowInterface* browser,
                         const std::string& space_id,
                         BrowserWidget* widget);

// Makes `browser` show the space `space_id`, as a restore that brings its
// browser into an existing one does.
void SetSpaceId(BrowserWindowInterface* browser, const std::string& space_id);

// Saves the name, the color and the icon that the user gave `space` to the
// store, which shows them in every window.
void SaveSpace(BrowserWindowInterface* space);

// Removes the space of `space` from the store, which closes its browser in
// every window. The last space stays.
void DeleteSpace(BrowserWindowInterface* space);

// Shows the space `space_id` in the window of `browser` as soon as the window
// holds it, and starts naming it there.
void ShowNewSpace(BrowserWindowInterface* browser, const std::string& space_id);

// Brings every window in line with the store soon, for a window that skipped
// syncs while it was closing and then stayed open.
void SyncWindowsSoon();

}  // namespace spaces

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_CONFIG_H_
