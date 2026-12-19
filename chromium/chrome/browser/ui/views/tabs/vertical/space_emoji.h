// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_EMOJI_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_EMOJI_H_

#include <span>

// An emoji a space can show as its icon. The text is what the space saves.
struct SpaceEmoji {
  // UTF-8.
  const char* text;
  // The Unicode name in plain ASCII, which the search matches.
  const char* name;
  // The category of the picker's category bar: smileys and people, nature,
  // food, activities, travel, objects, symbols, flags.
  int group;
};

inline constexpr int kSpaceEmojiGroupCount = 8;

// The emoji of the picker, in Unicode's order.
std::span<const SpaceEmoji> GetSpaceEmoji();

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_EMOJI_H_
