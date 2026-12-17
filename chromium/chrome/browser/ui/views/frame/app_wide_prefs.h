// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_APP_WIDE_PREFS_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_APP_WIDE_PREFS_H_

class Profile;

namespace spaces {

// Keeps the prefs that set up the window and the app, such as the layout, the
// toolbar buttons and the keyboard shortcuts, equal in every profile, so that
// every space of a window looks and acts the same whatever its profile. A
// change in one profile goes to Local State and to the other loaded profiles,
// and a profile takes the Local State values when it loads. The prefs about
// browsing data and privacy stay with each profile.
void WatchAppWidePrefs(Profile* profile);

}  // namespace spaces

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_APP_WIDE_PREFS_H_
