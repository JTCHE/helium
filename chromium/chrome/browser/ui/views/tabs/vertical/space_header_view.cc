// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_header_view.h"

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "cc/paint/paint_flags.h"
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
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/tabs/vertical/space_menu.h"
#include "chrome/browser/ui/window_metadata/window_metadata_controller.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/color/color_provider.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/canvas.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/border.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/button/label_button.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/focus/focus_manager.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/style/typography.h"
#include "ui/views/style/typography_provider.h"
#include "ui/views/vector_icons.h"
#include "ui/views/view_utils.h"

namespace {

// The dot takes the room of a favicon, so it lines up with the icons of the
// tabs below it.
constexpr int kIconSize = 16;
constexpr int kDotDiameter = 8;
constexpr int kButtonIconSize = 14;
constexpr int kSpacing = 4;
// The icon of a tab starts this far into the tab.
constexpr int kTabIconInset = 8;

// A dot in the color of the space, which is neutral for a space without one.
class SpaceDot : public views::View {
  METADATA_HEADER(SpaceDot, views::View)

 public:
  explicit SpaceDot(BrowserWindowInterface* space)
      : space_(space->GetWeakPtr()) {
    SetPreferredSize(gfx::Size(kIconSize, kIconSize));
    SetCanProcessEventsWithinSubtree(false);
  }

  void OnPaint(gfx::Canvas* canvas) override {
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    const std::optional<SpaceColor> color =
        space_ ? SpaceTheme::From(space_.get())->color() : std::nullopt;
    flags.setColor(color ? SpaceTheme::GetSeedColor(*color)
                         : GetColorProvider()->GetColor(
                               kColorTabForegroundInactiveFrameActive));
    canvas->DrawCircle(gfx::PointF(GetLocalBounds().CenterPoint()),
                       kDotDiameter / 2.0f, flags);
  }

 private:
  const base::WeakPtr<BrowserWindowInterface> space_;
};

BEGIN_METADATA(SpaceDot)
END_METADATA

// The header shown by `space`, if its tab strip is shown.
// The header of `space`, if it is drawn or `drawn_only` is false.
SpaceHeaderView* FindHeader(BrowserWindowInterface* space,
                            bool drawn_only = true) {
  BrowserView* const browser_view =
      BrowserView::GetBrowserViewForBrowser(space);
  if (!browser_view) {
    return nullptr;
  }
  std::vector<views::View*> views = {browser_view};
  while (!views.empty()) {
    views::View* const view = views.back();
    views.pop_back();
    if (auto* const header = views::AsViewClass<SpaceHeaderView>(view)) {
      return !drawn_only || header->IsDrawn() ? header : nullptr;
    }
    for (views::View* child : view->children()) {
      views.push_back(child);
    }
  }
  return nullptr;
}

std::unique_ptr<views::ImageButton> MakeIconButton(
    views::Button::PressedCallback callback,
    const gfx::VectorIcon& icon,
    int tooltip_id) {
  auto button = views::CreateVectorImageButton(std::move(callback));
  views::SetImageFromVectorIconWithColor(
      button.get(), icon, kButtonIconSize,
      views::IconColors(kColorTabForegroundInactiveFrameActive,
                        kColorTabForegroundInactiveFrameActive,
                        kColorTabForegroundActiveFrameActive));
  button->SetTooltipText(l10n_util::GetStringUTF16(tooltip_id));
  return button;
}

}  // namespace

SpaceHeaderView::SpaceHeaderView(BrowserWindowInterface* space)
    : space_(space) {
  const int padding =
      GetLayoutConstant(LayoutConstant::kVerticalTabStripHorizontalPadding);
  auto* const layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
      views::BoxLayout::Orientation::kHorizontal,
      gfx::Insets::TLBR(0, padding + kTabIconInset, 0, padding + kSpacing),
      kSpacing));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  SetNotifyEnterExitOnChild(true);
  set_context_menu_controller(this);

  AddChildView(std::make_unique<SpaceDot>(space));

  name_ = AddChildView(std::make_unique<views::Textfield>());
  name_->set_controller(this);
  name_->AddObserver(this);
  name_->SetBorder(nullptr);
  name_->SetBackgroundEnabled(false);
  name_->SetFontList(views::TypographyProvider::Get()
                         .GetFont(views::style::CONTEXT_LABEL,
                                  views::style::STYLE_PRIMARY)
                         .DeriveWithWeight(gfx::Font::Weight::SEMIBOLD));
  name_->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_NAME));
  layout->SetFlexForView(name_, 1);

  profile_button_ = AddChildView(std::make_unique<views::LabelButton>(
      base::BindRepeating(&SpaceHeaderView::OnProfilePressed,
                          base::Unretained(this))));
  profile_button_->SetTooltipText(l10n_util::GetStringUTF16(IDS_SPACE_PROFILE));
  profile_button_->SetLabelStyle(views::style::STYLE_SECONDARY);
  // The sidebar paints to a layer that is not opaque.
  profile_button_->SetTextSubpixelRenderingEnabled(false);
  profile_button_->SetBorder(views::CreateEmptyBorder(gfx::Insets::VH(2, 6)));

  color_button_ = AddChildView(MakeIconButton(
      base::BindRepeating(&SpaceHeaderView::OnColorPressed,
                          base::Unretained(this)),
      vector_icons::kEditIcon, IDS_CHANGE_SPACE_COLOR));
  menu_button_ = AddChildView(MakeIconButton(
      base::BindRepeating(&SpaceHeaderView::OnMenuPressed,
                          base::Unretained(this)),
      views::kMoreHorizIcon, IDS_SPACE_OPTIONS));

  color_menu_ = std::make_unique<SpaceMenu>(space, color_button_,
                                            SpaceMenu::Kind::kSpace);
  menu_ = std::make_unique<SpaceMenu>(space, menu_button_,
                                      SpaceMenu::Kind::kSpace);
  profile_menu_ = std::make_unique<SpaceMenu>(space, profile_button_,
                                              SpaceMenu::Kind::kProfile);
  sidebar_menu_ =
      std::make_unique<SpaceMenu>(space, this, SpaceMenu::Kind::kSidebar);
  theme_subscription_ = SpaceTheme::From(space)->RegisterChangedCallback(
      base::BindRepeating(&views::View::SchedulePaint, base::Unretained(this)));

  Update();
  UpdateButtonsVisibility();
}

SpaceHeaderView::~SpaceHeaderView() {
  name_->RemoveObserver(this);
}

// static
bool SpaceHeaderView::StartRenaming(BrowserWindowInterface* space) {
  SpaceHeaderView* const header = FindHeader(space);
  if (!header) {
    return false;
  }
  header->Update();
  header->name_->RequestFocus();
  // The window gives the focus back to the name, not to the page, when it is
  // active again after the menu that started the rename.
  if (views::FocusManager* const focus_manager = header->GetFocusManager()) {
    focus_manager->SetStoredFocusView(header->name_);
  }
  header->UpdateButtonsVisibility();
  return true;
}

// static
void SpaceHeaderView::UpdateName(BrowserWindowInterface* space) {
  if (SpaceHeaderView* const header =
          FindHeader(space, /*drawn_only=*/false)) {
    header->Update();
  }
}

// static
bool SpaceHeaderView::ShowColorPicker(BrowserWindowInterface* space) {
  SpaceHeaderView* const header = FindHeader(space);
  if (!header) {
    return false;
  }
  header->UpdateButtonsVisibility();
  header->color_menu_->ShowThemeBubble();
  return true;
}

void SpaceHeaderView::OnMouseEntered(const ui::MouseEvent& event) {
  Update();
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnMouseExited(const ui::MouseEvent& event) {
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnPaint(gfx::Canvas* canvas) {
  views::View::OnPaint(canvas);
  if (!IsMouseHovered() && !name_->HasFocus()) {
    return;
  }
  const int padding =
      GetLayoutConstant(LayoutConstant::kVerticalTabStripHorizontalPadding);
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setColor(GetColorProvider()->GetColor(
      kColorTabBackgroundInactiveHoverFrameActive));
  gfx::Rect bounds = GetLocalBounds();
  bounds.Inset(gfx::Insets::VH(0, padding));
  canvas->DrawRoundRect(
      bounds, GetLayoutConstant(LayoutConstant::kVerticalTabCornerRadius),
      flags);
}

void SpaceHeaderView::OnThemeChanged() {
  views::View::OnThemeChanged();
  name_->SetTextColorId(kColorTabForegroundActiveFrameActive);
}

bool SpaceHeaderView::HandleKeyEvent(views::Textfield* sender,
                                     const ui::KeyEvent& key_event) {
  if (key_event.type() != ui::EventType::kKeyPressed) {
    return false;
  }
  if (key_event.key_code() == ui::VKEY_RETURN) {
    // The name is kept now, also when the name field never had the focus.
    CommitName();
    FocusPage();
    return true;
  }
  if (key_event.key_code() == ui::VKEY_ESCAPE) {
    reverting_ = true;
    FocusPage();
    reverting_ = false;
    Update();
    return true;
  }
  return false;
}

void SpaceHeaderView::OnAfterUserAction(views::Textfield* sender) {
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnViewFocused(views::View* observed_view) {
  // A name that gets focus is replaced as a whole when typed over, also when
  // the window gives the focus back after a menu.
  name_->SelectAll(/*reversed=*/false);
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnViewBlurred(views::View* observed_view) {
  if (!reverting_) {
    CommitName();
  }
  Update();
  UpdateButtonsVisibility();
}

void SpaceHeaderView::ShowContextMenuForViewImpl(
    views::View* source,
    const gfx::Point& point,
    ui::mojom::MenuSourceType source_type) {
  // The header has the menu of its space; the rest of the sidebar has the
  // menu of the sidebar.
  SpaceMenu* const menu = source == this ? menu_.get() : sidebar_menu_.get();
  menu->Run(gfx::Rect(point, gfx::Size()), views::MenuAnchorPosition::kTopLeft,
            source_type);
}

void SpaceHeaderView::Update() {
  if (!name_->HasFocus()) {
    name_->SetText(spaces::GetSpaceName(space_));
  }
  ProfileAttributesEntry* const entry =
      g_browser_process->profile_manager()
          ->GetProfileAttributesStorage()
          .GetProfileAttributesWithPath(space_->GetProfile()->GetPath());
  profile_button_->SetText(entry ? entry->GetName() : std::u16string());
  SchedulePaint();
}

void SpaceHeaderView::UpdateButtonsVisibility() {
  const bool visible = IsMouseHovered() || name_->HasFocus();
  profile_button_->SetVisible(visible);
  color_button_->SetVisible(visible);
  menu_button_->SetVisible(visible);
  SchedulePaint();
}

void SpaceHeaderView::CommitName() {
  // A closing space has no window, and its name field loses the focus as it
  // goes.
  if (!space_->GetWindow()) {
    return;
  }
  const std::u16string name(
      base::TrimWhitespace(name_->GetText(), base::TRIM_ALL));
  if (name == spaces::GetSpaceName(space_)) {
    return;
  }
  // An empty name gives the space back its default name.
  WindowMetadataController::From(space_)->SetWindowUserTitle(
      base::UTF16ToUTF8(name));
}

void SpaceHeaderView::FocusPage() {
  if (BrowserView* const browser_view =
          BrowserView::GetBrowserViewForBrowser(space_)) {
    browser_view->GetContentsView()->RequestFocus();
  }
}

void SpaceHeaderView::OnProfilePressed() {
  profile_menu_->Run(profile_button_->GetAnchorBoundsInScreen(),
                     views::MenuAnchorPosition::kTopLeft,
                     ui::mojom::MenuSourceType::kNone);
}

void SpaceHeaderView::OnColorPressed() {
  color_menu_->ShowThemeBubble();
}

void SpaceHeaderView::OnMenuPressed() {
  menu_->Run(menu_button_->GetAnchorBoundsInScreen(),
             views::MenuAnchorPosition::kTopRight,
             ui::mojom::MenuSourceType::kNone);
}

BEGIN_METADATA(SpaceHeaderView)
END_METADATA
