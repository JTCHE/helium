// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_CONFIG_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_CONFIG_H_

class BrowserWindowInterface;

// The spaces the user made are settings of the browser, kept in Local State:
// each space with its profile, its name and its color, in their order. They
// come back at the next start after any exit, also a crash, while the session
// of each profile brings back only the tabs.
namespace spaces {

// Saves the spaces of the window of `space` as the spaces of the user. Does
// nothing while the saved spaces are not back yet, or while the window or the
// browser closes, so that a window that starts or closes keeps them.
void SaveSpaces(BrowserWindowInterface* space);

// Brings the saved spaces back to the window of `space`, once session
// restore is done: gives each space its saved name, color and place, and
// opens the spaces that are missing. Call it for every space that opens; only
// the first call at startup does something.
void ScheduleRestoreSpaces(BrowserWindowInterface* space);

// Closes a space that the restore opened with only a new tab for a session
// that was not back, when `space`, a space of its profile from that session,
// joins its window, the window of `window`, later: as the session that the
// user restores after a crash does.
void ReplaceStandInSpace(BrowserWindowInterface* space,
                         BrowserWindowInterface* window);

// Returns the window of the saved spaces that `space` joins, or null. While the
// saved spaces come back at start, a browser joins if they hold more spaces of
// its profile. A `restored` browser whose own window is gone also joins later,
// in place of the stand-in of its profile.
BrowserWindowInterface* FindSavedSpacesWindow(BrowserWindowInterface* space,
                                              bool restored);

}  // namespace spaces

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_CONFIG_H_
