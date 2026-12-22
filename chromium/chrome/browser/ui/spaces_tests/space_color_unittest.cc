// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/spaces/space_color.h"

#include "testing/gtest/include/gtest/gtest.h"

namespace {

TEST(SpaceColorTest, SavesAndReadsEveryTheme) {
  EXPECT_EQ(SpaceColorToSavedValue(SpaceColor{SpaceColorTheme::kPurple, 6}),
            "purple 6");
  for (const SpaceColorThemeInfo& info : kSpaceColorThemes) {
    if (info.theme == SpaceColorTheme::kNeutral) {
      continue;
    }
    for (int level = 0; level <= SpaceColor::kMaximumLevel; ++level) {
      const SpaceColor color{info.theme, level};
      EXPECT_EQ(SpaceColorFromSavedValue(SpaceColorToSavedValue(color)), color);
    }
  }
}

TEST(SpaceColorTest, NeutralIsNoColor) {
  EXPECT_EQ(SpaceColorToSavedValue(std::nullopt), "");
  EXPECT_EQ(SpaceColorToSavedValue(SpaceColor{SpaceColorTheme::kNeutral, 6}),
            "");
  EXPECT_EQ(SpaceColorFromSavedValue("neutral 6"), std::nullopt);
}

TEST(SpaceColorTest, ReadsOldValues) {
  EXPECT_EQ(SpaceColorFromSavedValue("256.2 0.000"),
            (SpaceColor{SpaceColorTheme::kBlue, 2}));
  EXPECT_EQ(SpaceColorFromSavedValue("156.9 0.325"),
            (SpaceColor{SpaceColorTheme::kGreen, 4}));
  EXPECT_EQ(SpaceColorFromSavedValue("300.0 1.000"),
            (SpaceColor{SpaceColorTheme::kPurple, 9}));
  // The oldest values are a hue alone.
  EXPECT_EQ(SpaceColorFromSavedValue("80"),
            (SpaceColor{SpaceColorTheme::kYellow, 5}));
  // The nearest hue is on the other side of 0 degrees.
  EXPECT_EQ(SpaceColorFromSavedValue("359.0 0.500"),
            (SpaceColor{SpaceColorTheme::kPink, 6}));
}

TEST(SpaceColorTest, RejectsOtherValues) {
  for (const char* value : {"", "purple", "purple six", "purple 6 6", "teal 6",
                            "nan 0.5", "120 0.5 1"}) {
    EXPECT_EQ(SpaceColorFromSavedValue(value), std::nullopt) << value;
  }
  EXPECT_EQ(SpaceColorFromSavedValue("purple 12"),
            (SpaceColor{SpaceColorTheme::kPurple, 11}));
}

}  // namespace
