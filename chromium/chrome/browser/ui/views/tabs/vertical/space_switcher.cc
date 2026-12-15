// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_switcher.h"

#include <memory>
#include <string>
#include <vector>

#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "chrome/browser/ui/views/tabs/vertical/top_container_button.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"

namespace {

void ShowSpace(base::WeakPtr<BrowserWindowInterface> space) {
  // The space may have closed while another space was shown.
  if (space) {
    spaces::ShowSpace(space.get());
  }
}

}  // namespace

SpaceSwitcher::SpaceSwitcher(BrowserWindowInterface* browser)
    : browser_(browser) {}

SpaceSwitcher::~SpaceSwitcher() = default;

void SpaceSwitcher::VisibilityChanged(views::View* starting_from,
                                      bool is_visible) {
  if (is_visible) {
    UpdateButtons();
  }
}

void SpaceSwitcher::UpdateButtons() {
  RemoveAllChildViews();

  const std::vector<BrowserWindowInterface*> spaces =
      spaces::GetSpaces(browser_);
  if (spaces.size() < 2) {
    return;
  }

  for (BrowserWindowInterface* space : spaces) {
    auto button = std::make_unique<TopContainerButton>();
    button->SetCallback(
        base::BindRepeating(&ShowSpace, space->GetWeakPtr()));
    button->SetImageModel(views::Button::STATE_NORMAL,
                          spaces::GetSpaceIcon(space));
    const std::u16string name = spaces::GetSpaceName(space);
    button->SetTooltipText(name);
    button->GetViewAccessibility().SetName(name);
    if (space == browser_) {
      button->SetBackground(views::CreateRoundedRectBackground(
          kColorTabBackgroundActiveFrameActive,
          GetLayoutConstant(LayoutConstant::kVerticalTabCornerRadius)));
    }
    AddChildView(std::move(button));
  }
}

BEGIN_METADATA(SpaceSwitcher)
END_METADATA
