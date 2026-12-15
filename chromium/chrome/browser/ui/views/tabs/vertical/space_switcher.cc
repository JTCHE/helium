// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_switcher.h"

#include <memory>
#include <string>
#include <vector>

#include "base/functional/bind.h"
#include "base/memory/weak_ptr.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "chrome/browser/ui/views/tabs/shared/new_space_menu_model.h"
#include "chrome/browser/ui/views/tabs/vertical/space_theme_bubble.h"
#include "chrome/browser/ui/views/tabs/vertical/top_container_button.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/base_window.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/models/menu_separator_types.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/controls/menu/menu_runner.h"
#include "ui/views/widget/widget.h"

namespace {

enum Command {
  kNameSpace,
  kChangeColor,
  kCloseSpace,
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
  menu_model_.AddSeparator(ui::NORMAL_SEPARATOR);
  menu_model_.AddItemWithStringId(kCloseSpace, IDS_CLOSE_SPACE);
  browser_collection_observation_.Observe(
      GlobalBrowserCollection::GetInstance());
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
  new_space_button_ = nullptr;
  RemoveAllChildViews();
  spaces_.clear();

  for (BrowserWindowInterface* space : spaces::GetSpaces(browser_)) {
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

  auto new_space_button = std::make_unique<TopContainerButton>();
  new_space_button->SetCallback(base::BindRepeating(
      &SpaceSwitcher::OnNewSpacePressed, base::Unretained(this)));
  new_space_button->UpdateIcon(ui::ImageModel::FromVectorIcon(kAddIcon));
  const std::u16string new_space_name =
      l10n_util::GetStringUTF16(IDS_NEW_SPACE);
  new_space_button->SetTooltipText(new_space_name);
  new_space_button->GetViewAccessibility().SetName(new_space_name);
  new_space_button_ = AddChildView(std::move(new_space_button));
}

void SpaceSwitcher::ScheduleUpdateButtons() {
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](base::WeakPtr<SpaceSwitcher> switcher) {
                       if (switcher && switcher->IsDrawn()) {
                         switcher->UpdateButtons();
                       }
                     },
                     weak_ptr_factory_.GetWeakPtr()));
}

void SpaceSwitcher::OnBrowserCreated(BrowserWindowInterface* browser) {
  ScheduleUpdateButtons();
}

void SpaceSwitcher::OnBrowserClosed(BrowserWindowInterface* browser) {
  ScheduleUpdateButtons();
}

void SpaceSwitcher::OnNewSpacePressed() {
  new_space_menu_model_ = std::make_unique<NewSpaceMenuModel>(browser_);
  // With one profile there is nothing to pick.
  if (new_space_menu_model_->GetItemCount() < 2) {
    spaces::NewSpace(browser_);
    return;
  }
  new_space_menu_runner_ = std::make_unique<views::MenuRunner>(
      new_space_menu_model_.get(), views::MenuRunner::HAS_MNEMONICS);
  new_space_menu_runner_->RunMenuAt(
      GetWidget(), nullptr, new_space_button_->GetAnchorBoundsInScreen(),
      views::MenuAnchorPosition::kBubbleTopRight,
      ui::mojom::MenuSourceType::kNone);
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

  // The switcher shows only with other spaces, so the window stays open.
  if (command_id == kCloseSpace) {
    menu_space_->GetWindow()->Close();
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
