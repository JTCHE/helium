// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_BROWSER_SPACES_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_BROWSER_SPACES_H_

#include <string>
#include <vector>

#include "components/tabs/public/tab_interface.h"

class BrowserWindowInterface;

namespace base {
class FilePath;
}  // namespace base

namespace ui {
class ImageModel;
}  // namespace ui

// A space is a browser that shares a window with other browsers. The window
// shows one space at a time, and each space has its own tabs and can have
// its own profile.
namespace spaces {

// Opens a new space with a new tab in the window of `browser`, and shows it.
// The space has the profile of `browser`.
void NewSpace(BrowserWindowInterface* browser);

// Same as NewSpace(), with the profile at `profile_path`, once it is loaded.
void NewSpaceWithProfile(BrowserWindowInterface* browser,
                         const base::FilePath& profile_path);

// Shows the first space of the window of `browser` with the profile at
// `profile_path`, or opens one if none has it, so that switching profiles
// stays in the window.
void ShowSpaceWithProfile(BrowserWindowInterface* browser,
                          const base::FilePath& profile_path);

// Shows the space after or before the one of `browser`, in the same window.
// The order wraps around.
void SelectNextSpace(BrowserWindowInterface* browser);
void SelectPreviousSpace(BrowserWindowInterface* browser);

// Gives `space` the profile at `profile_path`, once it is loaded. A space
// cannot change the profile of its tabs, so a new space with that profile takes
// its place, name and color, and opens its tabs again. Pinned tabs stay with
// the other spaces of the old profile.
void SetSpaceProfile(BrowserWindowInterface* space,
                     const base::FilePath& profile_path);

// Moves `space` to `index` among the spaces of its window, and saves the new
// order of the spaces for the next session.
void MoveSpace(BrowserWindowInterface* space, size_t index);

// Every space in the window of `browser`, in the order the user gave them.
std::vector<BrowserWindowInterface*> GetSpaces(BrowserWindowInterface* browser);

// Shows `space` in its window.
void ShowSpace(BrowserWindowInterface* space);

// Whether the window of `browser` shows `browser`, and not another space. True
// for a browser that shares its window with no other.
bool IsShownSpace(BrowserWindowInterface* browser);

// Moves `tabs`, which are in one browser, to the end of `space`, and leaves the
// shown space as it is. Pinned tabs stay, as the spaces of a profile share
// them. In a space with another profile the tabs open again from their address.
void MoveTabsToSpace(const std::vector<tabs::TabHandle>& tabs,
                     BrowserWindowInterface* space);

// The name that stands for `space`: the name the user gave it, else "Space"
// and its number in the window. The name of a space is the user title of its browser, see
// chrome::PromptToNameWindow().
std::u16string GetSpaceName(BrowserWindowInterface* space);

// The mark that stands for `space` in a menu: its icon or emoji, else a dot, in
// the color of the space.
ui::ImageModel GetSpaceIcon(BrowserWindowInterface* space);

}  // namespace spaces

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_BROWSER_SPACES_H_
