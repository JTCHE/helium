// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_BROWSER_SPACES_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_BROWSER_SPACES_H_

#include <string>
#include <vector>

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

// Every space in the window of `browser`, in the order they were opened.
std::vector<BrowserWindowInterface*> GetSpaces(BrowserWindowInterface* browser);

// Shows `space` in its window.
void ShowSpace(BrowserWindowInterface* space);

// The name that stands for `space`: the name the user gave it, else the name
// of its profile. The name of a space is the user title of its browser, see
// chrome::PromptToNameWindow().
std::u16string GetSpaceName(BrowserWindowInterface* space);

// The icon that stands for `space`: the avatar of its profile.
ui::ImageModel GetSpaceIcon(BrowserWindowInterface* space);

}  // namespace spaces

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_BROWSER_SPACES_H_
