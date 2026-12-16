// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_header_view.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "base/functional/bind.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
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
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/tabs/vertical/space_icons.h"
#include "chrome/browser/ui/views/tabs/vertical/space_menu.h"
#include "chrome/browser/ui/views/tabs/vertical/space_switcher.h"
#include "chrome/browser/ui/window_metadata/window_metadata_controller.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/color/color_provider.h"
#include "ui/color/color_id.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/gfx/paint_vector_icon.h"
#include "ui/gfx/range/range.h"
#include "ui/gfx/text_elider.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/border.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/button/label_button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/focus/focus_manager.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/style/typography.h"
#include "ui/views/style/typography_provider.h"
#include "ui/views/vector_icons.h"
#include "ui/views/view_class_properties.h"
#include "ui/views/view_utils.h"

namespace {

// The dot takes the room of a favicon, so it lines up with the icons of the
// tabs below it.
constexpr int kIconSize = 16;
constexpr int kDotDiameter = 8;
constexpr int kButtonIconSize = 14;
constexpr int kHoveredDotDiameter = 10;
constexpr int kSpacing = 4;
// The dot is centered on the icons of the tabs, which start this far into a
// tab.
constexpr int kTabIconInset = 7;
// The name starts on the titles of the tabs.
constexpr int kNameInset = 3;
// The fill of the hovered header stays clear of the tabs above and below.
constexpr int kFillInset = 2;
// The header sits closer to its tabs below than to the toolbar above.
constexpr int kTopGap = 6;
// The profile gives way to the name when the header is narrow.
constexpr int kProfileMaxWidthDivisor = 3;

// The icon of the space, or a dot for a space without one, in the color of
// the space, which is neutral for a space without one. Pressing it opens the
// icon picker.
class SpaceIconButton : public views::Button {
  METADATA_HEADER(SpaceIconButton, views::Button)

 public:
  SpaceIconButton(BrowserWindowInterface* space, PressedCallback callback)
      : views::Button(std::move(callback)), space_(space->GetWeakPtr()) {
    SetPreferredSize(gfx::Size(kIconSize, kIconSize));
    SetTooltipText(l10n_util::GetStringUTF16(IDS_CHANGE_SPACE_ICON));
    GetViewAccessibility().SetName(
        l10n_util::GetStringUTF16(IDS_CHANGE_SPACE_ICON));
    views::FocusRing::Install(this);
    views::InstallCircleHighlightPathGenerator(this);
  }

  void PaintButtonContents(gfx::Canvas* canvas) override {
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    const std::optional<SpaceColor> color =
        space_ ? SpaceTheme::From(space_.get())->color() : std::nullopt;
    const SkColor foreground =
        color ? SpaceTheme::GetSeedColor(*color)
              : GetColorProvider()->GetColor(
                    kColorTabForegroundInactiveFrameActive);
    const gfx::VectorIcon* const icon =
        space_ ? FindSpaceIcon(SpaceTheme::From(space_.get())->icon())
               : nullptr;
    if (icon) {
      const gfx::ImageSkia image =
          gfx::CreateVectorIcon(*icon, kIconSize, foreground);
      canvas->DrawImageInt(image, (width() - image.width()) / 2,
                           (height() - image.height()) / 2);
      return;
    }
    flags.setColor(foreground);
    // The dot grows under the pointer, to show that it is a button.
    const bool hovered =
        GetState() == STATE_HOVERED || GetState() == STATE_PRESSED;
    canvas->DrawCircle(
        gfx::PointF(GetLocalBounds().CenterPoint()),
        (hovered ? kHoveredDotDiameter : kDotDiameter) / 2.0f, flags);
  }

 private:
  const base::WeakPtr<BrowserWindowInterface> space_;
};

BEGIN_METADATA(SpaceIconButton)
END_METADATA

// The name field draws on the sidebar, which is not opaque, so its text gets
// the grey anti-aliasing of the tab titles.
class SpaceNameField : public views::Textfield {
  METADATA_HEADER(SpaceNameField, views::Textfield)

 public:
  SpaceNameField() {
    SetBackgroundEnabled(false);
    GetRenderText()->set_subpixel_rendering_suppressed(true);
  }
};

BEGIN_METADATA(SpaceNameField)
END_METADATA

// The header shown by `space`, if its tab strip is shown.
// The header of `space`, if it is drawn or `drawn_only` is false.
template <typename ViewClass>
ViewClass* FindView(BrowserWindowInterface* space, bool drawn_only) {
  BrowserView* const browser_view =
      BrowserView::GetBrowserViewForBrowser(space);
  if (!browser_view) {
    return nullptr;
  }
  std::vector<views::View*> views = {browser_view};
  while (!views.empty()) {
    views::View* const view = views.back();
    views.pop_back();
    if (auto* const found = views::AsViewClass<ViewClass>(view)) {
      return !drawn_only || found->IsDrawn() ? found : nullptr;
    }
    for (views::View* child : view->children()) {
      views.push_back(child);
    }
  }
  return nullptr;
}

SpaceHeaderView* FindHeader(BrowserWindowInterface* space,
                            bool drawn_only = true) {
  return FindView<SpaceHeaderView>(space, drawn_only);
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
      gfx::Insets::TLBR(kTopGap, padding + kTabIconInset, 0,
                        padding + kSpacing),
      kSpacing));
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  SetNotifyEnterExitOnChild(true);
  set_context_menu_controller(this);

  icon_button_ = AddChildView(std::make_unique<SpaceIconButton>(
      space, base::BindRepeating(&SpaceHeaderView::OnIconPressed,
                                 base::Unretained(this))));

  name_ = AddChildView(std::make_unique<SpaceNameField>());
  name_->set_controller(this);
  name_->AddObserver(this);
  name_->SetBorder(nullptr);
  name_->SetFontList(views::TypographyProvider::Get()
                         .GetFont(views::style::CONTEXT_LABEL,
                                  views::style::STYLE_PRIMARY)
                         .DeriveWithSizeDelta(1)
                         .DeriveWithWeight(gfx::Font::Weight::SEMIBOLD));
  name_->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_NAME));
  name_->SetProperty(views::kMarginsKey, gfx::Insets::TLBR(0, kNameInset, 0, 0));
  layout->SetFlexForView(name_, 1);

  profile_button_ = AddChildView(std::make_unique<views::LabelButton>(
      base::BindRepeating(&SpaceHeaderView::OnProfilePressed,
                          base::Unretained(this))));
  profile_button_->SetTooltipText(l10n_util::GetStringUTF16(IDS_SPACE_PROFILE));
  profile_button_->SetLabelStyle(views::style::STYLE_SECONDARY);
  // Neutral, so it does not read as a link in a space with a color.
  profile_button_->SetEnabledTextColors(ui::kColorSysOnSurfaceSubtle);
  // The sidebar paints to a layer that is not opaque.
  profile_button_->SetTextSubpixelRenderingEnabled(false);
  profile_button_->SetBorder(views::CreateEmptyBorder(gfx::Insets::VH(2, 6)));

  color_button_ = AddChildView(MakeIconButton(
      base::BindRepeating(&SpaceHeaderView::OnColorPressed,
                          base::Unretained(this)),
      kBrushFilledIcon, IDS_CHANGE_SPACE_COLOR));

  menu_button_ = AddChildView(MakeIconButton(
      base::BindRepeating(&SpaceHeaderView::OnMenuPressed,
                          base::Unretained(this)),
      views::kMoreHorizIcon, IDS_SPACE_OPTIONS));

  // The pickers open below the header, so the header shows what they pick.
  picker_menu_ =
      std::make_unique<SpaceMenu>(space, this, SpaceMenu::Kind::kSpace);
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
  // The space bar marks each space with the first letters of its name.
  if (SpaceSwitcher* const switcher =
          FindView<SpaceSwitcher>(space, /*drawn_only=*/false)) {
    switcher->UpdateNames();
  }
}

// static
bool SpaceHeaderView::ShowColorPicker(BrowserWindowInterface* space) {
  SpaceHeaderView* const header = FindHeader(space);
  if (!header) {
    return false;
  }
  header->UpdateButtonsVisibility();
  header->picker_menu_->ShowThemeBubble();
  return true;
}

// static
bool SpaceHeaderView::ShowIconPicker(BrowserWindowInterface* space) {
  SpaceHeaderView* const header = FindHeader(space);
  if (!header) {
    return false;
  }
  header->picker_menu_->ShowIconBubble();
  return true;
}

void SpaceHeaderView::OnMouseEntered(const ui::MouseEvent& event) {
  Update();
  UpdateButtonsVisibility();
}

void SpaceHeaderView::VisibilityChanged(views::View* starting_from,
                                        bool is_visible) {
  // Spaces of other profiles may have opened or closed while it was hidden.
  if (is_visible) {
    Update();
  }
}

void SpaceHeaderView::OnBoundsChanged(const gfx::Rect& previous_bounds) {
  profile_button_->SetMaxSize(
      gfx::Size(width() / kProfileMaxWidthDivisor, 0));
}

void SpaceHeaderView::OnMouseExited(const ui::MouseEvent& event) {
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnPaint(gfx::Canvas* canvas) {
  views::View::OnPaint(canvas);
  // While the name is edited, its selection and caret show the edit mode.
  if (!IsMouseHovered() || name_->HasFocus()) {
    return;
  }
  const int padding =
      GetLayoutConstant(LayoutConstant::kVerticalTabStripHorizontalPadding);
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setColor(GetColorProvider()->GetColor(
      kColorTabBackgroundInactiveHoverFrameActive));
  gfx::Rect bounds = GetLocalBounds();
  bounds.Inset(gfx::Insets::TLBR(kFillInset + kTopGap, padding, kFillInset,
                                 padding));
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
  // The name is edited whole, not as it shows elided.
  name_->SetText(spaces::GetSpaceName(space_));
  name_->SelectAll(/*reversed=*/false);
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnViewBoundsChanged(views::View* observed_view) {
  // The elided name fits the new width.
  if (!name_->HasFocus()) {
    Update();
  }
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
    // A long name shows its start, elided, as tab titles do.
    const std::u16string name = spaces::GetSpaceName(space_);
    const int width = name_->GetContentsBounds().width();
    name_->SetText(width > 0 ? gfx::ElideText(name, name_->GetFontList(),
                                              width, gfx::ELIDE_TAIL)
                             : name);
    name_->SetSelectedRange(gfx::Range(0));
  }
  ProfileAttributesEntry* const entry =
      g_browser_process->profile_manager()
          ->GetProfileAttributesStorage()
          .GetProfileAttributesWithPath(space_->GetProfile()->GetPath());
  profile_button_->SetText(entry ? entry->GetName() : std::u16string());
  // The profile tells spaces apart only when they do not all share it.
  const std::vector<BrowserWindowInterface*> spaces =
      spaces::GetSpaces(space_);
  profile_button_->SetVisible(std::ranges::any_of(
      spaces, [this](BrowserWindowInterface* other) {
        return other->GetProfile() != space_->GetProfile();
      }));
  SchedulePaint();
}

void SpaceHeaderView::UpdateButtonsVisibility() {
  // The menu button is always shown, so the row ends on the column of the
  // close buttons of the tabs. Only the hover fill changes.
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

void SpaceHeaderView::OnIconPressed() {
  picker_menu_->ShowIconBubble();
}

void SpaceHeaderView::OnColorPressed() {
  picker_menu_->ShowThemeBubble();
}

void SpaceHeaderView::OnMenuPressed() {
  menu_->Run(menu_button_->GetAnchorBoundsInScreen(),
             views::MenuAnchorPosition::kTopRight,
             ui::mojom::MenuSourceType::kNone);
}

BEGIN_METADATA(SpaceHeaderView)
END_METADATA
