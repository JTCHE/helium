// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_SPACES_TAB_ARCHIVER_H_
#define CHROME_BROWSER_UI_SPACES_TAB_ARCHIVER_H_

class BrowserWindowInterface;

namespace user_prefs {
class PrefRegistrySyncable;
}  // namespace user_prefs

// Closes the tabs of a space that the user no longer uses. The closed tabs go
// to Recently Closed, which is the archive.
namespace spaces {

// The profile pref with the minutes after which an idle tab closes: 720 (12
// hours), 1440 (24 hours), 10080 (7 days) or 43200 (30 days). 0, the default,
// keeps every tab.
inline constexpr char kArchiveIdleTabsAfterMinutesPref[] =
    "helium.browser.archive_idle_tabs_after_minutes";

void RegisterTabArchiverPrefs(user_prefs::PrefRegistrySyncable* registry);

// Starts to look for idle tabs in every space. Later calls do nothing.
void StartTabArchiver();

// Closes every tab of the space of `browser` that is not pinned, in every
// window. The space stays: where no tab would be left, it gets a new tab.
void ClearUnpinnedTabs(BrowserWindowInterface* browser);

}  // namespace spaces

#endif  // CHROME_BROWSER_UI_SPACES_TAB_ARCHIVER_H_
