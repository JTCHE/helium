// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_switcher.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "base/functional/bind.h"
#include "base/i18n/rtl.h"
#include "base/memory/weak_ptr.h"
#include "base/task/sequenced_task_runner.h"
#include "cc/paint/paint_flags.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/browser_commands.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "chrome/browser/ui/views/tabs/vertical/space_theme_bubble.h"
#include "chrome/browser/ui/views/tabs/vertical/top_container_button.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/base_window.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/models/menu_separator_types.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/menu/menu_runner.h"
#include "ui/views/widget/widget.h"

namespace {

enum Command {
  kNameSpace,
  kChangeColor,
  kCloseSpace,
  kProfileMenu,
  // The profiles of the profile menu follow, in its order.
  kFirstProfile,
};

void ShowSpace(base::WeakPtr<BrowserWindowInterface> space) {
  // The space may have closed while another space was shown.
  if (space) {
    spaces::ShowSpace(space.get());
  }
}

// A dot in the color of a space, which is neutral for a space without one.
// Dragging the dot along the others moves the space.
class SpaceButton : public views::Button {
  METADATA_HEADER(SpaceButton, views::Button)

 public:
  SpaceButton(SpaceSwitcher* switcher,
              BrowserWindowInterface* space,
              bool selected)
      : views::Button(base::BindRepeating(&ShowSpace, space->GetWeakPtr())),
        switcher_(switcher),
        space_(space->GetWeakPtr()),
        selected_(selected) {
    views::FocusRing::Install(this);
    views::InstallRoundRectHighlightPathGenerator(this, gfx::Insets(),
                                                  GetCornerRadius());
    const std::u16string name = spaces::GetSpaceName(space);
    SetTooltipText(name);
    GetViewAccessibility().SetName(name);
  }

 private:
  static int GetCornerRadius() {
    return GetLayoutConstant(LayoutConstant::kVerticalTabCornerRadius);
  }

  // views::Button:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override {
    const int size =
        GetLayoutConstant(LayoutConstant::kVerticalTabStripCollapseButtonSize);
    return gfx::Size(size, size);
  }

  bool OnMousePressed(const ui::MouseEvent& event) override {
    press_point_ = event.location();
    dragging_ = false;
    return views::Button::OnMousePressed(event);
  }

  bool OnMouseDragged(const ui::MouseEvent& event) override {
    if (!dragging_ && event.IsOnlyLeftMouseButton() &&
        ExceededDragThreshold(event.location() - press_point_)) {
      dragging_ = true;
    }
    if (dragging_) {
      gfx::Point point = event.location();
      ConvertPointToTarget(this, switcher_, &point);
      switcher_->OnSpaceDragged(this, point);
      return true;
    }
    return views::Button::OnMouseDragged(event);
  }

  void OnMouseReleased(const ui::MouseEvent& event) override {
    if (!dragging_) {
      views::Button::OnMouseReleased(event);
      return;
    }
    dragging_ = false;
    SetState(STATE_NORMAL);
    switcher_->OnSpaceDropped(this);
  }

  void OnMouseCaptureLost() override {
    dragging_ = false;
    views::Button::OnMouseCaptureLost();
  }

  void PaintButtonContents(gfx::Canvas* canvas) override {
    const ui::ColorProvider* const color_provider = GetColorProvider();
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    if (selected_ || GetState() == STATE_HOVERED ||
        GetState() == STATE_PRESSED) {
      flags.setColor(color_provider->GetColor(
          selected_ ? kColorTabBackgroundActiveFrameActive
                    : kColorTabBackgroundInactiveHoverFrameActive));
      canvas->DrawRoundRect(GetLocalBounds(), GetCornerRadius(), flags);
    }

    const std::optional<SpaceColor> color =
        space_ ? SpaceTheme::From(space_.get())->color() : std::nullopt;
    flags.setColor(color ? SpaceTheme::GetSeedColor(*color)
                         : color_provider->GetColor(
                               kColorTabForegroundInactiveFrameActive));
    canvas->DrawCircle(gfx::PointF(GetLocalBounds().CenterPoint()),
                       kDotDiameter / 2.0f, flags);
  }

  static constexpr int kDotDiameter = 8;

  const raw_ptr<SpaceSwitcher> switcher_;
  const base::WeakPtr<BrowserWindowInterface> space_;
  const bool selected_;
  gfx::Point press_point_;
  bool dragging_ = false;
};

BEGIN_METADATA(SpaceButton)
END_METADATA

}  // namespace

SpaceSwitcher::SpaceSwitcher(BrowserWindowInterface* browser)
    : browser_(browser) {
  browser_collection_observation_.Observe(
      GlobalBrowserCollection::GetInstance());
}

SpaceSwitcher::~SpaceSwitcher() = default;

void SpaceSwitcher::OnSpaceDragged(views::View* button,
                                   const gfx::Point& point) {
  const bool horizontal =
      GetOrientation() == views::BoxLayout::Orientation::kHorizontal;
  // In a row read from right to left, the dots before the pointer are on its
  // right.
  const bool reversed = horizontal && base::i18n::IsRTL();
  const int position = horizontal ? point.x() : point.y();
  size_t index = 0;
  for (size_t i = 0; i < spaces_.size(); ++i) {
    views::View* const other = children()[i];
    if (other == button) {
      continue;
    }
    const gfx::Point center = other->GetMirroredBounds().CenterPoint();
    const int other_position = horizontal ? center.x() : center.y();
    if (reversed ? position < other_position : position > other_position) {
      ++index;
    }
  }

  const size_t current = GetIndexOf(button).value();
  if (index == current) {
    return;
  }
  ReorderChildView(button, index);
  const base::WeakPtr<BrowserWindowInterface> space = spaces_[current];
  spaces_.erase(spaces_.begin() + current);
  spaces_.insert(spaces_.begin() + index, space);
}

void SpaceSwitcher::OnSpaceDropped(views::View* button) {
  const size_t index = GetIndexOf(button).value();
  if (spaces_[index]) {
    spaces::MoveSpace(spaces_[index].get(), index);
  }
}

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

  for (BrowserWindowInterface* space : spaces::GetSpaces(browser_)) {
    auto button =
        std::make_unique<SpaceButton>(this, space, space == browser_.get());
    button->set_context_menu_controller(this);
    AddChildView(std::move(button));
    spaces_.push_back(space->GetWeakPtr());
  }

  auto new_space_button = std::make_unique<TopContainerButton>();
  new_space_button->SetCallback(base::BindRepeating(
      [](BrowserWindowInterface* browser) { spaces::NewSpace(browser); },
      base::Unretained(browser_.get())));
  new_space_button->UpdateIcon(ui::ImageModel::FromVectorIcon(kAddIcon));
  const std::u16string new_space_name =
      l10n_util::GetStringUTF16(IDS_NEW_SPACE);
  new_space_button->SetTooltipText(new_space_name);
  new_space_button->GetViewAccessibility().SetName(new_space_name);
  AddChildView(std::move(new_space_button));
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

void SpaceSwitcher::ShowContextMenuForViewImpl(
    views::View* source,
    const gfx::Point& point,
    ui::mojom::MenuSourceType source_type) {
  menu_button_ = source;
  menu_space_ = spaces_[GetIndexOf(source).value()];

  menu_model_.Clear();
  profile_menu_model_.Clear();
  profile_paths_.clear();
  menu_model_.AddItemWithStringId(kNameSpace, IDS_NAME_SPACE);
  menu_model_.AddItemWithStringId(kChangeColor, IDS_CHANGE_SPACE_COLOR);
  const std::vector<ProfileAttributesEntry*> profiles =
      g_browser_process->profile_manager()
          ->GetProfileAttributesStorage()
          .GetAllProfilesAttributesSortedByNameWithCheck();
  // With one profile there is nothing to pick.
  if (profiles.size() > 1) {
    for (ProfileAttributesEntry* profile : profiles) {
      profile_menu_model_.AddCheckItem(
          kFirstProfile + static_cast<int>(profile_paths_.size()),
          profile->GetName());
      profile_paths_.push_back(profile->GetPath());
    }
    menu_model_.AddSubMenuWithStringId(kProfileMenu, IDS_SPACE_PROFILE,
                                       &profile_menu_model_);
  }
  menu_model_.AddSeparator(ui::NORMAL_SEPARATOR);
  menu_model_.AddItemWithStringId(kCloseSpace, IDS_CLOSE_SPACE);

  menu_runner_ = std::make_unique<views::MenuRunner>(
      &menu_model_, views::MenuRunner::CONTEXT_MENU);
  menu_runner_->RunMenuAt(GetWidget(), nullptr, gfx::Rect(point, gfx::Size()),
                          views::MenuAnchorPosition::kTopLeft, source_type);
}

bool SpaceSwitcher::IsCommandIdEnabled(int command_id) const {
  // The window always keeps one space.
  return command_id != kCloseSpace || spaces_.size() > 1;
}

bool SpaceSwitcher::IsCommandIdChecked(int command_id) const {
  const size_t profile_index = command_id - kFirstProfile;
  return command_id >= kFirstProfile && menu_space_ &&
         profile_index < profile_paths_.size() &&
         profile_paths_[profile_index] == menu_space_->GetProfile()->GetPath();
}

void SpaceSwitcher::ExecuteCommand(int command_id, int event_flags) {
  // The space may have closed while the menu was open.
  if (!menu_space_) {
    return;
  }

  if (command_id >= kFirstProfile) {
    const size_t profile_index = command_id - kFirstProfile;
    if (profile_index < profile_paths_.size()) {
      spaces::SetSpaceProfile(menu_space_.get(), profile_paths_[profile_index]);
    }
    return;
  }

  // The window has other spaces, so it stays open.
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
