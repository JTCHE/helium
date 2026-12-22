// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_menu.h"

#include <memory>
#include <vector>

#include "base/functional/bind.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/app/chrome_command_ids.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "chrome/browser/ui/views/frame/space_config.h"
#include "chrome/browser/ui/views/tabs/vertical/space_header_view.h"
#include "chrome/browser/ui/views/tabs/vertical/space_icon_bubble.h"
#include "chrome/browser/ui/views/tabs/vertical/space_theme_bubble.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/base_window.h"
#include "ui/base/models/menu_separator_types.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/views/bubble/bubble_dialog_delegate_view.h"
#include "ui/views/controls/menu/menu_runner.h"
#include "ui/views/view.h"
#include "ui/views/widget/widget.h"

namespace {

enum Command {
  kNewSpace,
  kNewTab,
  kRenameSpace,
  kChangeColor,
  kChangeIcon,
  kDeleteSpace,
  kSpaceOptions,
  kProfileMenu,
  // The profiles of the profile menu follow, in its order.
  kFirstProfile,
  // The spaces of the window, by their index, for the hidden spaces menu.
  kFirstSpace = 10000,
};

// Marks the widgets of the spaces pickers, so that a menu closes only them and
// not the other bubbles of the window, as the crash restore bubble.
constexpr char kSpacePickerProperty[] = "HeliumSpacePicker";

}  // namespace

SpaceMenu::SpaceMenu(BrowserWindowInterface* space,
                     views::View* anchor,
                     Kind kind)
    : space_(space->GetWeakPtr()), anchor_(anchor), kind_(kind) {
  anchor_observation_.Observe(anchor_);
}

SpaceMenu::~SpaceMenu() = default;

void SpaceMenu::OnViewRemovedFromWidget(views::View* view) {
  bubble_widget_.reset();
}

void SpaceMenu::OnViewIsDeleting(views::View* view) {
  anchor_observation_.Reset();
}

void SpaceMenu::Run(const gfx::Rect& bounds,
                    views::MenuAnchorPosition anchor_position,
                    ui::mojom::MenuSourceType source_type) {
  Build();
  // One popup at a time: a menu closes the spaces pickers that are open in the
  // same window, as the icon picker. Other bubbles stay open.
  if (views::Widget* const window = anchor_->GetWidget()) {
    for (views::Widget* widget :
         views::Widget::GetAllOwnedWidgets(window->GetNativeView())) {
      if (widget->IsVisible() &&
          widget->GetNativeWindowProperty(kSpacePickerProperty)) {
        widget->Close();
      }
    }
    // A picker that closes gives the activation back only when its window is
    // destroyed, a moment later, and a change of activation closes a menu. So
    // the window takes it back before the menu opens.
    if (!window->IsActive()) {
      window->Activate();
    }
  }
  menu_runner_ = std::make_unique<views::MenuRunner>(
      &menu_model_,
      views::MenuRunner::CONTEXT_MENU | views::MenuRunner::HAS_MNEMONICS);
  menu_runner_->RunMenuAt(anchor_->GetWidget(), nullptr, bounds,
                          anchor_position, source_type);
}

void SpaceMenu::ShowThemeBubble() {
  if (!space_) {
    return;
  }
  // The old widget goes before the new bubble replaces its delegate.
  bubble_widget_.reset();
  auto bubble = std::make_unique<SpaceThemeBubble>(anchor_, space_.get());
  bubble_widget_ = bubble->Show(
      base::BindOnce(&SpaceMenu::OnBubbleClosed, base::Unretained(this)));
  bubble_widget_->SetNativeWindowProperty(kSpacePickerProperty, this);
  bubble_ = std::move(bubble);
}

void SpaceMenu::ShowIconBubble() {
  if (!space_) {
    return;
  }
  bubble_widget_.reset();
  auto bubble = std::make_unique<SpaceIconBubble>(anchor_, space_.get());
  bubble_widget_ = bubble->Show(
      base::BindOnce(&SpaceMenu::OnBubbleClosed, base::Unretained(this)));
  bubble_widget_->SetNativeWindowProperty(kSpacePickerProperty, this);
  bubble_ = std::move(bubble);
}

void SpaceMenu::OnBubbleClosed() {
  // The bubble closes in the middle of an event of its own widget, as when it
  // loses activation, so the widget and then the bubble go after that event.
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](std::unique_ptr<views::Widget> widget,
                        std::unique_ptr<views::BubbleDialogDelegate> bubble) {
                       widget.reset();
                       bubble.reset();
                     },
                     std::move(bubble_widget_), std::move(bubble_)));
}

void SpaceMenu::Build() {
  menu_model_.Clear();
  options_menu_model_.Clear();
  profile_menu_model_.Clear();
  profile_paths_.clear();

  switch (kind_) {
    case Kind::kSpace:
      AddSpaceOptions(menu_model_);
      break;
    case Kind::kSidebar:
      AddSpaceOptions(options_menu_model_);
      menu_model_.AddSubMenuWithStringId(kSpaceOptions, IDS_SPACE_OPTIONS,
                                         &options_menu_model_);
      menu_model_.AddSeparator(ui::NORMAL_SEPARATOR);
      menu_model_.AddItemWithStringId(kNewSpace, IDS_NEW_SPACE);
      menu_model_.AddItemWithStringId(kNewTab, IDS_NEW_TAB);
      break;
    case Kind::kNewItem:
      // Two siblings: no separator between them.
      menu_model_.AddItemWithStringId(kNewSpace, IDS_NEW_SPACE);
      menu_model_.AddItemWithStringId(kNewTab, IDS_NEW_TAB);
      break;
    case Kind::kHiddenSpaces: {
      const std::vector<BrowserWindowInterface*> spaces =
          spaces::GetSpaces(space_.get());
      for (const size_t index : hidden_spaces_) {
        if (index < spaces.size()) {
          menu_model_.AddItem(kFirstSpace + static_cast<int>(index),
                              spaces::GetSpaceName(spaces[index]));
        }
      }
      break;
    }
  }
}

void SpaceMenu::AddSpaceOptions(ui::SimpleMenuModel& model) {
  model.AddItemWithStringId(kRenameSpace, IDS_NAME_SPACE);
  model.AddItemWithStringId(kChangeIcon, IDS_CHANGE_SPACE_ICON);
  model.AddItemWithStringId(kChangeColor, IDS_CHANGE_SPACE_COLOR);
  if (AddProfiles(profile_menu_model_)) {
    model.AddSubMenuWithStringId(kProfileMenu, IDS_SPACE_PROFILE,
                                 &profile_menu_model_);
  }
  model.AddSeparator(ui::NORMAL_SEPARATOR);
  model.AddItemWithStringId(kDeleteSpace, IDS_CLOSE_SPACE);
}

bool SpaceMenu::AddProfiles(ui::SimpleMenuModel& model) {
  const std::vector<ProfileAttributesEntry*> profiles =
      g_browser_process->profile_manager()
          ->GetProfileAttributesStorage()
          .GetAllProfilesAttributesSortedByNameWithCheck();
  if (profiles.size() < 2) {
    return false;
  }
  for (ProfileAttributesEntry* profile : profiles) {
    model.AddCheckItem(kFirstProfile + static_cast<int>(profile_paths_.size()),
                       profile->GetName());
    profile_paths_.push_back(profile->GetPath());
  }
  return true;
}

bool SpaceMenu::IsCommandIdEnabled(int command_id) const {
  // The window always keeps one space.
  return command_id != kDeleteSpace ||
         (space_ && spaces::GetSpaces(space_.get()).size() > 1);
}

bool SpaceMenu::IsCommandIdChecked(int command_id) const {
  const size_t profile_index = command_id - kFirstProfile;
  return command_id >= kFirstProfile && space_ &&
         profile_index < profile_paths_.size() &&
         profile_paths_[profile_index] == space_->GetProfile()->GetPath();
}

void SpaceMenu::ExecuteCommand(int command_id, int event_flags) {
  // The space may have closed while the menu was open.
  if (!space_) {
    return;
  }

  if (command_id >= kFirstSpace) {
    const std::vector<BrowserWindowInterface*> spaces =
        spaces::GetSpaces(space_.get());
    const size_t space_index = command_id - kFirstSpace;
    if (space_index < spaces.size()) {
      spaces::ShowSpace(spaces[space_index]);
    }
    return;
  }

  if (command_id >= kFirstProfile) {
    const size_t profile_index = command_id - kFirstProfile;
    if (profile_index < profile_paths_.size()) {
      spaces::SetSpaceProfile(space_.get(), profile_paths_[profile_index]);
    }
    return;
  }

  switch (command_id) {
    case kNewSpace:
      spaces::NewSpace(space_.get());
      return;
    case kNewTab:
      chrome::ExecuteCommand(space_.get(), IDC_NEW_TAB);
      return;
    case kDeleteSpace:
      spaces::DeleteSpace(space_.get());
      return;
  }

  // Renaming and the color belong to the space, so the space shows first.
  spaces::ShowSpace(space_.get());
  if (command_id == kRenameSpace) {
    // The menu gives the focus back when it closes, so the rename starts
    // after.
    base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
        FROM_HERE, base::BindOnce(
                       [](base::WeakPtr<BrowserWindowInterface> space) {
                         if (space) {
                           SpaceHeaderView::StartRenaming(space.get());
                         }
                       },
                       space_));
  } else if (command_id == kChangeColor &&
             !SpaceHeaderView::ShowColorPicker(space_.get())) {
    // Without a header, as in a collapsed tab strip, the picker opens at the
    // anchor of the menu.
    ShowThemeBubble();
  } else if (command_id == kChangeIcon &&
             !SpaceHeaderView::ShowIconPicker(space_.get())) {
    ShowIconBubble();
  }
}
