// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_switcher.h"

#include <memory>
#include <string>
#include <vector>

#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "chrome/browser/ui/views/tabs/vertical/space_theme_bubble.h"
#include "chrome/browser/ui/views/tabs/vertical/top_container_button.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/controls/menu/menu_runner.h"
#include "ui/views/widget/widget.h"

namespace {

enum Command {
  kNameSpace,
  kChangeColor,
};

void ShowSpace(base::WeakPtr<BrowserWindowInterface> space) {
  // The space may have closed while another space was shown.
  if (space) {
    spaces::ShowSpace(space.get());
  }
}

}  // namespace

SpaceSwitcher::SpaceSwitcher(BrowserWindowInterface* browser)
    : browser_(browser) {
  menu_model_.AddItemWithStringId(kNameSpace, IDS_NAME_SPACE);
  menu_model_.AddItemWithStringId(kChangeColor, IDS_CHANGE_SPACE_COLOR);
}

SpaceSwitcher::~SpaceSwitcher() = default;

void SpaceSwitcher::VisibilityChanged(views::View* starting_from,
                                      bool is_visible) {
  if (is_visible) {
    UpdateButtons();
  }
}

void SpaceSwitcher::UpdateButtons() {
  menu_button_ = nullptr;
  RemoveAllChildViews();
  spaces_.clear();

  const std::vector<BrowserWindowInterface*> spaces =
      spaces::GetSpaces(browser_);
  if (spaces.size() < 2) {
    return;
  }

  for (BrowserWindowInterface* space : spaces) {
    auto button = std::make_unique<TopContainerButton>();
    button->SetCallback(base::BindRepeating(&ShowSpace, space->GetWeakPtr()));
    button->SetImageModel(views::Button::STATE_NORMAL,
                          spaces::GetSpaceIcon(space));
    const std::u16string name = spaces::GetSpaceName(space);
    button->SetTooltipText(name);
    button->GetViewAccessibility().SetName(name);
    button->set_context_menu_controller(this);
    if (space == browser_) {
      button->SetBackground(views::CreateRoundedRectBackground(
          kColorTabBackgroundActiveFrameActive,
          GetLayoutConstant(LayoutConstant::kVerticalTabCornerRadius)));
    }
    AddChildView(std::move(button));
    spaces_.push_back(space->GetWeakPtr());
  }
}

void SpaceSwitcher::ShowContextMenuForViewImpl(
    views::View* source,
    const gfx::Point& point,
    ui::mojom::MenuSourceType source_type) {
  menu_button_ = source;
  menu_space_ = spaces_[GetIndexOf(source).value()];
  menu_runner_ = std::make_unique<views::MenuRunner>(
      &menu_model_, views::MenuRunner::CONTEXT_MENU);
  menu_runner_->RunMenuAt(GetWidget(), nullptr, gfx::Rect(point, gfx::Size()),
                          views::MenuAnchorPosition::kTopLeft, source_type);
}

void SpaceSwitcher::ExecuteCommand(int command_id, int event_flags) {
  // The space may have closed while the menu was open.
  if (!menu_space_) {
    return;
  }

  // The name prompt and the theme belong to the space, so the space shows
  // first.
  spaces::ShowSpace(menu_space_.get());
  switch (command_id) {
    case kNameSpace:
      chrome::PromptToNameWindow(menu_space_.get());
      break;
    case kChangeColor:
      // The old bubble goes before its widget.
      theme_bubble_widget_.reset();
      theme_bubble_ =
          std::make_unique<SpaceThemeBubble>(menu_button_, menu_space_.get());
      theme_bubble_widget_ = theme_bubble_->Show(base::BindOnce(
          [](std::unique_ptr<views::Widget>* widget) { widget->reset(); },
          base::Unretained(&theme_bubble_widget_)));
      break;
  }
}

BEGIN_METADATA(SpaceSwitcher)
END_METADATA
