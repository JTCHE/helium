// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_

#include "base/memory/raw_ptr.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/layout/box_layout_view.h"

class BrowserWindowInterface;

// A button for every space in the window of `browser`, which shows the space
// when pressed. The button of the space of `browser` is highlighted. Empty
// while the window has a single space.
class SpaceSwitcher : public views::BoxLayoutView {
  METADATA_HEADER(SpaceSwitcher, views::BoxLayoutView)

 public:
  explicit SpaceSwitcher(BrowserWindowInterface* browser);
  SpaceSwitcher(const SpaceSwitcher&) = delete;
  SpaceSwitcher& operator=(const SpaceSwitcher&) = delete;
  ~SpaceSwitcher() override;

 private:
  // views::View:
  void VisibilityChanged(views::View* starting_from, bool is_visible) override;

  // The spaces of the window change only while another space is shown, so
  // the buttons are made again each time this space is shown.
  void UpdateButtons();

  const raw_ptr<BrowserWindowInterface> browser_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_SWITCHER_H_
