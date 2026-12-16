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
#include "base/i18n/case_conversion.h"
#include "base/i18n/rtl.h"
#include "base/memory/weak_ptr.h"
#include "base/no_destructor.h"
#include "base/task/sequenced_task_runner.h"
#include "cc/paint/paint_flags.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "chrome/browser/ui/views/tabs/vertical/space_menu.h"
#include "chrome/browser/ui/views/tabs/vertical/top_container_button.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/models/image_model.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/font_list.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/menu/menu_types.h"
#include "ui/views/style/typography.h"
#include "ui/views/style/typography_provider.h"
#include "ui/views/view_utils.h"

namespace {

void ShowSpace(base::WeakPtr<BrowserWindowInterface> space) {
  // The space may have closed while another space was shown.
  if (space) {
    spaces::ShowSpace(space.get());
  }
}

// The narrowest a space button gets when many spaces share the row. Its mark
// still fits.
constexpr int kMinimumButtonWidth = 18;
// The opacity of the mark of a space with a color that is not shown.
constexpr SkAlpha kHiddenColorAlpha = 0x99;

// The first letter of `name`. When another of `other_names` starts with the
// same letter, the letter where the two first differ follows, so "Research"
// and "Renders" show "Rs" and "Rn".
std::u16string GetLetterMark(const std::u16string& name,
                             const std::vector<std::u16string>& other_names) {
  if (name.empty()) {
    return name;
  }
  const std::u16string lower_name = base::i18n::ToLower(name);
  size_t second = 0;
  for (const std::u16string& other : other_names) {
    const std::u16string lower_other = base::i18n::ToLower(other);
    if (lower_other == lower_name || lower_other.empty() ||
        lower_other[0] != lower_name[0]) {
      continue;
    }
    size_t differ = 1;
    while (differ < lower_name.size() && differ < lower_other.size() &&
           lower_name[differ] == lower_other[differ]) {
      ++differ;
    }
    second = std::max(second, differ);
  }
  std::u16string mark = base::i18n::ToUpper(name.substr(0, 1));
  if (second > 0 && second < name.size() && name[second] != u' ') {
    mark += lower_name[second];
  }
  return mark;
}

// The mark of a space in the bar: the first letters of its name, in the color
// of the space. Dragging
// the mark along the others moves the space.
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
    UpdateName();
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
    SetTooltipText(name);
    GetViewAccessibility().SetName(name);
    SchedulePaint();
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
    return gfx::Size(switcher_->GetButtonWidth(), size);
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
      // A square chip, also when many spaces make the button narrow.
      gfx::Rect chip = GetLocalBounds();
      const int side = std::min(chip.width(), chip.height());
      chip.ClampToCenteredSize(gfx::Size(side, side));
      canvas->DrawRoundRect(chip, GetCornerRadius(), flags);
    }

    if (!space_) {
      return;
    }
    const std::optional<SpaceColor> color =
        SpaceTheme::From(space_.get())->color();
    SkColor text_color =
        color ? SpaceTheme::GetSeedColor(*color)
              : color_provider->GetColor(
                    selected_ ? kColorTabForegroundActiveFrameActive
                              : kColorTabForegroundInactiveFrameActive);
    // The color of a space that is not shown stays quieter than the shown
    // space.
    if (color && !selected_) {
      text_color = SkColorSetA(text_color, kHiddenColorAlpha);
    }
    canvas->DrawStringRectWithFlags(
        GetMark(), GetMarkFont(), text_color, GetLocalBounds(),
        gfx::Canvas::TEXT_ALIGN_CENTER | gfx::Canvas::NO_SUBPIXEL_RENDERING);
  }

  std::u16string GetMark() const {
    const std::u16string name = spaces::GetSpaceName(space_.get());
    std::vector<std::u16string> other_names;
    for (BrowserWindowInterface* other : spaces::GetSpaces(space_.get())) {
      if (other != space_.get()) {
        other_names.push_back(spaces::GetSpaceName(other));
      }
    }
    return GetLetterMark(name, other_names);
  }

  static const gfx::FontList& GetMarkFont() {
    static const base::NoDestructor<gfx::FontList> font(
        views::TypographyProvider::Get()
            .GetFont(views::style::CONTEXT_LABEL, views::style::STYLE_PRIMARY)
            .DeriveWithWeight(gfx::Font::Weight::SEMIBOLD));
    return *font;
  }

  const raw_ptr<SpaceSwitcher> switcher_;
  const base::WeakPtr<BrowserWindowInterface> space_;
  const bool selected_;
  gfx::Point press_point_;
  bool dragging_ = false;
  base::CallbackListSubscription theme_subscription_;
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

void SpaceSwitcher::UpdateNames() {
  for (views::View* child : children()) {
    if (auto* const button = views::AsViewClass<SpaceButton>(child)) {
      button->UpdateName();
    }
  }
}

int SpaceSwitcher::GetButtonWidth() const {
  const int full_width =
      GetLayoutConstant(LayoutConstant::kVerticalTabStripCollapseButtonSize);
  return button_width_ > 0 ? button_width_ : full_width;
}

void SpaceSwitcher::OnBoundsChanged(const gfx::Rect& previous_bounds) {
  // ponytail: below the minimum width the row is cut off; scroll it if people
  // keep more than about ten spaces.
  const int full_width =
      GetLayoutConstant(LayoutConstant::kVerticalTabStripCollapseButtonSize);
  int width_for_spaces = width();
  if (!children().empty()) {
    width_for_spaces -= children().back()->GetPreferredSize().width();
  }
  width_for_spaces -=
      GetBetweenChildSpacing() * static_cast<int>(children().size());
  int button_width = full_width;
  if (GetOrientation() == views::BoxLayout::Orientation::kHorizontal &&
      !spaces_.empty()) {
    button_width = std::clamp(
        width_for_spaces / static_cast<int>(spaces_.size()),
        kMinimumButtonWidth, full_width);
  }
  if (button_width == button_width_) {
    return;
  }
  button_width_ = button_width;
  for (size_t i = 0; i < spaces_.size(); ++i) {
    children()[i]->InvalidateLayout();
  }
  InvalidateLayout();
}

void SpaceSwitcher::UpdateButtons() {
  // The menu is anchored to a button that goes.
  menu_.reset();
  RemoveAllChildViews();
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

  auto new_space_button = std::make_unique<TopContainerButton>();
  new_space_button->SetCallback(base::BindRepeating(
      [](SpaceSwitcher* switcher, views::View* button) {
        switcher->ShowNewItemMenu(button);
      },
      base::Unretained(this), base::Unretained(new_space_button.get())));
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
