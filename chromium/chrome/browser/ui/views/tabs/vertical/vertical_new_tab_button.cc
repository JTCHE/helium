// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/vertical_new_tab_button.h"

#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/command_bar_view.h"  // nogncheck
#include "chrome/grit/generated_resources.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"

namespace {

constexpr int kIconSize = 16;
constexpr int kBasePadding = 4;
constexpr int kBigPadding = kBasePadding * 2 - 1;

}  // namespace

VerticalNewTabButton::VerticalNewTabButton(BrowserWindowInterface* browser)
    : shared::NewTabButton(
          browser,
          GetLayoutConstant(LayoutConstant::kVerticalTabStripNewTabButtonSize),
          kIconSize),
      browser_(browser) {
  SetCornerRadius(GetLayoutConstant(LayoutConstant::kVerticalTabCornerRadius));
  SetForegroundColorId(kColorToolbarButtonIconDisabled);
  SetHorizontalAlignment(gfx::HorizontalAlignment::ALIGN_LEFT);
  // Align the icon with the tab favicons.
  const int horizontal_padding =
      GetLayoutConstant(LayoutConstant::kTabHorizontalPadding);
  SetLabelInsets(gfx::Insets::VH(kBasePadding, horizontal_padding),
                 gfx::Insets::VH(kBasePadding, horizontal_padding));
  SetImageLabelSpacing(kBigPadding);
  SetShouldShowLabel(true);
  SetLabelText(l10n_util::GetStringUTF16(IDS_ACCNAME_NEWTAB));
  SetPreferredSize(
      gfx::Size(-1, GetLayoutConstant(LayoutConstant::kVerticalTabHeight)));
}

VerticalNewTabButton::~VerticalNewTabButton() = default;

void VerticalNewTabButton::NotifyClick(const ui::Event& event) {
  // The new tab opens in the command bar, and exists once the user picks a
  // page.
  if (BrowserView* const browser_view =
          BrowserView::GetBrowserViewForBrowser(browser_);
      browser_view && CommandBarView::Open(browser_view, /*for_new_tab=*/true)) {
    return;
  }
  shared::NewTabButton::NotifyClick(event);
}

BEGIN_METADATA(VerticalNewTabButton)
END_METADATA
