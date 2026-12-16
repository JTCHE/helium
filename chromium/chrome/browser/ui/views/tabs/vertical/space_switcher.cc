// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_switcher.h"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

#include "base/callback_list.h"
#include "base/functional/bind.h"
#include "base/i18n/rtl.h"
#include "base/strings/string_util.h"
#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "base/task/sequenced_task_runner.h"
#include "cc/paint/paint_flags.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/browser_process.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/profiles/profile_attributes_entry.h"
#include "chrome/browser/profiles/profile_attributes_storage.h"
#include "chrome/browser/profiles/profile_manager.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "chrome/browser/ui/views/tabs/vertical/space_icons.h"
#include "chrome/browser/ui/views/tabs/vertical/space_menu.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/gfx/paint_vector_icon.h"
#include "ui/gfx/vector_icon_types.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/menu/menu_types.h"
#include "ui/views/view_utils.h"

namespace {

void ShowSpace(base::WeakPtr<BrowserWindowInterface> space) {
  // The space may have closed while another space was shown.
  if (space) {
    spaces::ShowSpace(space.get());
  }
}

// The chips of the bar sit in the bottom corner of the window, so their
// corners are concentric with it.
int GetChipRadius() {
  return SpaceSwitcher::kWindowCornerRadius - SpaceSwitcher::kBarInset;
}

int GetBarButtonSize() {
  return GetLayoutConstant(LayoutConstant::kVerticalTabStripCollapseButtonSize);
}

// Fills the chip of a button of the bar in `color_id`.
void PaintChip(views::View* button, gfx::Canvas* canvas, ui::ColorId color_id) {
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setColor(button->GetColorProvider()->GetColor(color_id));
  canvas->DrawRoundRect(button->GetLocalBounds(), GetChipRadius(), flags);
}

// The glyphs of spaces that are not shown fade, so the shown space stands
// out without a fill behind it.
constexpr SkAlpha kHiddenSpaceAlpha = 0x73;
// A space with a color keeps it on its faded mark, so the color helps find it.
constexpr SkAlpha kHiddenColoredSpaceAlpha = 0x66;
constexpr int kBarIconSize = 16;
// A space without an icon shows a dot, of about the ink area of an icon.
constexpr int kDotDiameter = 8;
// A crowded row narrows the marks down to this width before it hides any.
constexpr int kMinimumMarkWidth = 18;

// The mark of a space in the bar: its icon, or a dot without one. Its name
// shows as a tooltip. Dragging the mark along
// the others moves the space.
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
                                                  GetChipRadius());
    UpdateName();
    width_ = GetBarButtonSize();
    // The dot and the chip take the new color of the space.
    theme_subscription_ = SpaceTheme::From(space)->RegisterChangedCallback(
        base::BindRepeating(&views::View::SchedulePaint,
                            base::Unretained(this)));
  }

  void UpdateName() {
    if (!space_) {
      return;
    }
    const std::u16string name = spaces::GetSpaceName(space_.get());
    // With several profiles, the tooltip also says which one the space uses.
    std::u16string tooltip = name;
    ProfileAttributesStorage& storage =
        g_browser_process->profile_manager()->GetProfileAttributesStorage();
    if (storage.GetNumberOfProfiles() > 1) {
      if (ProfileAttributesEntry* const entry =
              storage.GetProfileAttributesWithPath(
                  space_->GetProfile()->GetPath())) {
        tooltip = l10n_util::GetStringFUTF16(IDS_SPACE_TOOLTIP_WITH_PROFILE,
                                             name, entry->GetName());
      }
    }
    SetTooltipText(tooltip);
    GetViewAccessibility().SetName(tooltip);
    SchedulePaint();
  }

  bool selected() const { return selected_; }

  void SetMarkWidth(int width) {
    if (width_ == width) {
      return;
    }
    width_ = width;
    PreferredSizeChanged();
  }

 private:
  // views::Button:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override {
    return gfx::Size(width_, GetBarButtonSize());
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
    if (GetState() == STATE_HOVERED || GetState() == STATE_PRESSED) {
      PaintChip(this, canvas, kColorTabBackgroundInactiveHoverFrameActive);
    }
    if (!space_) {
      return;
    }
    // The window takes the color of the shown space, so the glyphs stay in
    // the color of the text.
    const SpaceTheme* const theme = SpaceTheme::From(space_.get());
    // A space with a color shows it on its mark, at full strength when it is
    // the shown space, so its mark keeps one look in both states.
    const std::optional<SpaceColor> color = theme->color();
    SkColor glyph_color =
        color ? SpaceTheme::GetSeedColor(*color)
              : GetColorProvider()->GetColor(
                    kColorTabForegroundActiveFrameActive);
    if (!selected_) {
      glyph_color = SkColorSetA(
          glyph_color, color ? kHiddenColoredSpaceAlpha : kHiddenSpaceAlpha);
    }
    if (const gfx::VectorIcon* const icon = FindSpaceIcon(theme->icon())) {
      const gfx::ImageSkia image =
          gfx::CreateVectorIcon(*icon, kBarIconSize, glyph_color);
      canvas->DrawImageInt(image, (width() - image.width()) / 2,
                           (height() - image.height()) / 2);
      return;
    }
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    flags.setColor(glyph_color);
    canvas->DrawCircle(gfx::PointF(GetLocalBounds().CenterPoint()),
                       kDotDiameter / 2.0f, flags);
  }

  const raw_ptr<SpaceSwitcher> switcher_;
  const base::WeakPtr<BrowserWindowInterface> space_;
  const bool selected_;
  gfx::Point press_point_;
  bool dragging_ = false;
  int width_ = 0;
  base::CallbackListSubscription theme_subscription_;
};

BEGIN_METADATA(SpaceButton)
END_METADATA

// A button of the bar with an icon, as "+": the size, chip and spacing of the
// space marks.
class BarIconButton : public views::Button {
  METADATA_HEADER(BarIconButton, views::Button)

 public:
  BarIconButton(const gfx::VectorIcon& icon, int name_id)
      : icon_(icon) {
    views::FocusRing::Install(this);
    views::InstallRoundRectHighlightPathGenerator(this, gfx::Insets(),
                                                  GetChipRadius());
    const std::u16string name = l10n_util::GetStringUTF16(name_id);
    SetTooltipText(name);
    GetViewAccessibility().SetName(name);
  }

 private:
  // views::Button:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override {
    return gfx::Size(GetBarButtonSize(), GetBarButtonSize());
  }

  void PaintButtonContents(gfx::Canvas* canvas) override {
    if (GetState() == STATE_HOVERED || GetState() == STATE_PRESSED) {
      PaintChip(this, canvas, kColorTabBackgroundInactiveHoverFrameActive);
    }
    // "+" and the overflow are secondary: the shown space is the one bright
    // thing in the bar. They come up under the pointer.
    const bool active =
        GetState() == STATE_HOVERED || GetState() == STATE_PRESSED;
    // At rest they are as quiet as the marks of the spaces not shown.
    const SkColor text_color =
        GetColorProvider()->GetColor(kColorTabForegroundActiveFrameActive);
    const gfx::ImageSkia image = gfx::CreateVectorIcon(
        *icon_, kBarIconSize,
        active ? text_color : SkColorSetA(text_color, kHiddenSpaceAlpha));
    canvas->DrawImageInt(image, (width() - image.width()) / 2,
                         (height() - image.height()) / 2);
  }

  const raw_ref<const gfx::VectorIcon> icon_;
};

BEGIN_METADATA(BarIconButton)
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

void SpaceSwitcher::UpdateNames() {
  for (views::View* child : children()) {
    if (auto* const button = views::AsViewClass<SpaceButton>(child)) {
      button->UpdateName();
    }
  }
}

void SpaceSwitcher::OnBoundsChanged(const gfx::Rect& previous_bounds) {
  UpdateOverflow();
}

// static
int SpaceSwitcher::GetButtonSize() {
  return GetBarButtonSize();
}

void SpaceSwitcher::UpdateOverflow() {
  if (!overflow_button_ || !new_space_button_) {
    return;
  }
  // In a crowded row the marks narrow first. The spaces that still do not
  // fit go in the menu of the overflow button, but the shown space always
  // keeps its mark, so the bar says where the window is.
  const int count = static_cast<int>(spaces_.size());
  int shown_count = count;
  int mark_width = GetBarButtonSize();
  if (GetOrientation() == views::BoxLayout::Orientation::kHorizontal &&
      count > 0) {
    const int spacing = GetBetweenChildSpacing();
    const int full_width = GetBarButtonSize();
    // The spacer before "+" takes a spacing of its own.
    const int room =
        width() - new_space_button_->GetPreferredSize().width() - 2 * spacing;
    // A narrowed row starts half the narrowing further in, so the first mark
    // stays centered on the icons of the tabs:
    // count * (width + spacing) + (full_width - width) / 2 <= room.
    const int fitting_width =
        (2 * room - 2 * count * spacing - full_width) / (2 * count - 1);
    mark_width = std::clamp(fitting_width, kMinimumMarkWidth, full_width);
    if (fitting_width < kMinimumMarkWidth) {
      const int room_with_overflow =
          room - (full_width - kMinimumMarkWidth) / 2 -
          overflow_button_->GetPreferredSize().width() - spacing;
      shown_count =
          std::max(1, room_with_overflow / (kMinimumMarkWidth + spacing));
    }
    SetInsideBorderInsets(
        gfx::Insets::TLBR(0, (full_width - mark_width) / 2, 0, 0));
  }
  int selected_index = -1;
  for (int i = 0; i < count; ++i) {
    if (static_cast<SpaceButton*>(children()[i])->selected()) {
      selected_index = i;
    }
  }
  // The last shown place goes to the shown space when it would be hidden.
  const int swapped_index =
      selected_index >= shown_count ? shown_count - 1 : -1;
  hidden_spaces_.clear();
  for (int i = 0; i < count; ++i) {
    auto* const button = static_cast<SpaceButton*>(children()[i]);
    button->SetMarkWidth(mark_width);
    const bool visible =
        (i < shown_count && i != swapped_index) || i == selected_index;
    button->SetVisible(visible);
    if (!visible) {
      hidden_spaces_.push_back(static_cast<size_t>(i));
    }
  }
  overflow_button_->SetVisible(!hidden_spaces_.empty());
}

void SpaceSwitcher::ShowHiddenSpaces(views::View* button) {
  menu_ = std::make_unique<SpaceMenu>(browser_.get(), button,
                                      SpaceMenu::Kind::kHiddenSpaces);
  menu_->set_hidden_spaces(hidden_spaces_);
  menu_->Run(button->GetBoundsInScreen(),
             views::MenuAnchorPosition::kBubbleTopRight,
             ui::mojom::MenuSourceType::kMouse);
}

void SpaceSwitcher::UpdateButtons() {
  // The menu is anchored to a button that goes.
  menu_.reset();
  RemoveAllChildViews();
  overflow_button_ = nullptr;
  new_space_button_ = nullptr;
  spaces_.clear();

  // A single space has nothing to switch to; its header names it.
  const std::vector<BrowserWindowInterface*> spaces =
      spaces::GetSpaces(browser_);
  for (BrowserWindowInterface* space : spaces) {
    if (spaces.size() < 2) {
      break;
    }
    auto button =
        std::make_unique<SpaceButton>(this, space, space == browser_.get());
    button->set_context_menu_controller(this);
    AddChildView(std::move(button));
    spaces_.push_back(space->GetWeakPtr());
  }

  auto overflow_button =
      std::make_unique<BarIconButton>(kChevronRightIcon, IDS_MORE_SPACES);
  overflow_button->SetCallback(base::BindRepeating(
      [](SpaceSwitcher* switcher, views::View* button) {
        switcher->ShowHiddenSpaces(button);
      },
      base::Unretained(this), base::Unretained(overflow_button.get())));
  overflow_button_ = AddChildView(std::move(overflow_button));

  // In a row, "+" sits at the far end.
  SetFlexForView(AddChildView(std::make_unique<views::View>()), 1);

  auto new_space_button =
      std::make_unique<BarIconButton>(kAddIcon, IDS_NEW_SPACE);
  new_space_button->SetCallback(base::BindRepeating(
      [](SpaceSwitcher* switcher, views::View* button) {
        switcher->ShowNewItemMenu(button);
      },
      base::Unretained(this), base::Unretained(new_space_button.get())));
  new_space_button_ = AddChildView(std::move(new_space_button));
  UpdateOverflow();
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
  const base::WeakPtr<BrowserWindowInterface> space =
      spaces_[GetIndexOf(source).value()];
  if (!space) {
    return;
  }
  menu_ = std::make_unique<SpaceMenu>(space.get(), source,
                                      SpaceMenu::Kind::kSpace);
  menu_->Run(gfx::Rect(point, gfx::Size()),
             views::MenuAnchorPosition::kTopLeft, source_type);
}

void SpaceSwitcher::ShowNewItemMenu(views::View* button) {
  menu_ = std::make_unique<SpaceMenu>(browser_.get(), button,
                                      SpaceMenu::Kind::kNewItem);
  menu_->Run(button->GetBoundsInScreen(),
             views::MenuAnchorPosition::kBubbleTopRight,
             ui::mojom::MenuSourceType::kMouse);
}

BEGIN_METADATA(SpaceSwitcher)
END_METADATA
