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
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/layout_constants.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/frame/browser_spaces.h"
#include "chrome/browser/ui/views/frame/space_config.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/tabs/vertical/space_icons.h"
#include "chrome/browser/ui/views/tabs/vertical/space_menu.h"
#include "chrome/browser/ui/views/tabs/vertical/space_switcher.h"
#include "chrome/browser/ui/window_metadata/window_metadata_controller.h"
#include "chrome/grit/generated_resources.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/menu_source_utils.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/menu_source_type.mojom.h"
#include "ui/color/color_provider.h"
#include "ui/color/color_id.h"
#include "ui/compositor/layer.h"
#include "ui/events/event.h"
#include "ui/events/event_handler.h"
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
#include "ui/views/widget/widget.h"

namespace {

// The icon takes the room of a favicon, so it lines up with the icons of the
// tabs below it.
constexpr int kIconSize = 16;
constexpr int kButtonIconSize = 16;
constexpr int kSpacing = 4;
// The icon, or the name without one, starts on the icons of the tabs, which
// start this far into a tab.
constexpr int kTabIconInset = 7;
// The name starts on the titles of the tabs.
constexpr int kNameInset = 4;
// The ink of a 16 dip glyph starts this far into it. Without an icon, the
// name starts on that ink, as the "+" of the new tab row does.
constexpr int kGlyphInkInset = 3;
// The header sits closer to its tabs below than to the toolbar above.
constexpr int kTopGap = 6;

// The icon of the space, shown only when the space has one. Pressing it opens
// the icon picker.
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

  // The icon is as quiet as the name, and comes up with it.
  void SetActive(bool active) {
    if (active_ == active) {
      return;
    }
    active_ = active;
    SchedulePaint();
  }

  void PaintButtonContents(gfx::Canvas* canvas) override {
    if (!space_) {
      return;
    }
    PaintSpaceIcon(canvas, GetLocalBounds(),
                   SpaceTheme::From(space_.get())->icon(), kIconSize,
                   GetColorProvider()->GetColor(
                       active_ ? kColorTabForegroundActiveFrameActive
                               : kColorTabForegroundInactiveFrameActive));
  }

 private:
  const base::WeakPtr<BrowserWindowInterface> space_;
  bool active_ = false;
};

BEGIN_METADATA(SpaceIconButton)
END_METADATA

// Tells of every mouse press in the window it watches, in screen coordinates.
class PressWatcher : public ui::EventHandler {
 public:
  explicit PressWatcher(
      base::RepeatingCallback<void(const gfx::Point&)> on_press)
      : on_press_(std::move(on_press)) {}

  void OnMouseEvent(ui::MouseEvent* event) override {
    if (event->type() != ui::EventType::kMousePressed || !event->target()) {
      return;
    }
    gfx::Point point = event->location();
    views::View::ConvertPointToScreen(
        static_cast<views::View*>(event->target()), &point);
    on_press_.Run(point);
  }

 private:
  const base::RepeatingCallback<void(const gfx::Point&)> on_press_;
};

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
  // The header fades the button out at rest through its layer.
  button->SetPaintToLayer();
  button->layer()->SetFillsBoundsOpaquely(false);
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
  name_->SetCanProcessEventsWithinSubtree(false);
  // At rest the name takes no focus, so the window never gives the focus back
  // to it after a menu or a bubble: only a rename focuses it.
  name_->SetFocusBehavior(FocusBehavior::NEVER);
  layout->SetFlexForView(name_, 1);

  color_button_ = AddChildView(MakeIconButton(
      base::BindRepeating(&SpaceHeaderView::OnColorPressed,
                          base::Unretained(this)),
      kBrushFilledIcon, IDS_CHANGE_SPACE_COLOR));

  menu_button_ = AddChildView(MakeIconButton(
      base::BindRepeating(&SpaceHeaderView::OnMenuPressed,
                          base::Unretained(this)),
      views::kMoreHorizIcon, IDS_SPACE_OPTIONS));
  // The menu key goes to the focused view only, not to its parents.
  for (views::Button* const button :
       {icon_button_.get(), color_button_.get(), menu_button_.get()}) {
    button->set_context_menu_controller(this);
  }
  // "..." is centered on the close buttons of the tabs, which sit this far in
  // from the right edge of a tab.
  constexpr int kTabCloseCenterInset = 15;
  layout->set_inside_border_insets(gfx::Insets::TLBR(
      kTopGap, padding + kTabIconInset, 0,
      padding + kTabCloseCenterInset -
          menu_button_->GetPreferredSize().width() / 2));

  // The pickers open below the header, so the header shows what they pick.
  picker_menu_ =
      std::make_unique<SpaceMenu>(space, this, SpaceMenu::Kind::kSpace);
  menu_ = std::make_unique<SpaceMenu>(space, menu_button_,
                                      SpaceMenu::Kind::kSpace);
  sidebar_menu_ =
      std::make_unique<SpaceMenu>(space, this, SpaceMenu::Kind::kSidebar);
  // The menu of the sidebar is not the header's: it leaves the header at rest.
  for (SpaceMenu* const menu : {picker_menu_.get(), menu_.get()}) {
    menu->set_closed_callback(base::BindRepeating(
        &SpaceHeaderView::UpdateButtonsVisibility, base::Unretained(this)));
  }
  // The icon may come or go.
  theme_subscription_ = SpaceTheme::From(space)->RegisterChangedCallback(
      base::BindRepeating(&SpaceHeaderView::Update, base::Unretained(this)));

  Update();
  UpdateButtonsVisibility();
}

SpaceHeaderView::~SpaceHeaderView() {
  SetWatchingClicks(false);
  name_->RemoveObserver(this);
}

// static
bool SpaceHeaderView::StartNaming(BrowserWindowInterface* space) {
  if (!StartRenaming(space)) {
    return false;
  }
  FindHeader(space)->pick_icon_after_naming_ = true;
  return true;
}

// static
bool SpaceHeaderView::StartRenaming(BrowserWindowInterface* space) {
  SpaceHeaderView* const header = FindHeader(space);
  if (!header) {
    return false;
  }
  header->Update();
  header->name_->SetCanProcessEventsWithinSubtree(true);
  header->name_->SetFocusBehavior(FocusBehavior::ALWAYS);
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
void SpaceHeaderView::UpdateSpaceBar(BrowserWindowInterface* space) {
  if (SpaceSwitcher* const switcher =
          FindView<SpaceSwitcher>(space, /*drawn_only=*/false)) {
    switcher->ScheduleUpdateButtons();
  }
}

// static
bool SpaceHeaderView::ShowColorPicker(BrowserWindowInterface* space) {
  SpaceHeaderView* const header = FindHeader(space);
  if (!header) {
    return false;
  }
  header->OnColorPressed();
  return true;
}

// static
bool SpaceHeaderView::ShowIconPicker(BrowserWindowInterface* space) {
  SpaceHeaderView* const header = FindHeader(space);
  if (!header) {
    return false;
  }
  header->OnIconPressed();
  return true;
}

bool SpaceHeaderView::GetActive() const {
  const views::FocusManager* const focus_manager = GetFocusManager();
  return hovered_ ||
         (focus_manager && Contains(focus_manager->GetFocusedView())) ||
         picker_menu_->IsShowing() || menu_->IsShowing();
}

void SpaceHeaderView::AddedToWidget() {
  views::View::AddedToWidget();
  if (views::FocusManager* const focus_manager = GetFocusManager()) {
    focus_manager->AddFocusChangeListener(this);
  }
}

void SpaceHeaderView::RemovedFromWidget() {
  if (views::FocusManager* const focus_manager = GetFocusManager()) {
    focus_manager->RemoveFocusChangeListener(this);
  }
  views::View::RemovedFromWidget();
}

void SpaceHeaderView::OnMouseEntered(const ui::MouseEvent& event) {
  hovered_ = true;
  Update();
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnMouseExited(const ui::MouseEvent& event) {
  hovered_ = false;
  UpdateButtonsVisibility();
}

bool SpaceHeaderView::OnMousePressed(const ui::MouseEvent& event) {
  // A double click on the header renames the space, as the menu does.
  if (event.IsOnlyLeftMouseButton() && event.GetClickCount() == 2) {
    StartRenaming(space_);
  }
  return event.IsOnlyLeftMouseButton();
}

void SpaceHeaderView::SetWatchingClicks(bool watching) {
  views::Widget* const widget = GetWidget();
  if (watching == !!click_watcher_ || !widget) {
    return;
  }
  if (watching) {
    click_watcher_ = std::make_unique<PressWatcher>(base::BindRepeating(
        &SpaceHeaderView::OnPressInWindow, base::Unretained(this)));
    widget->GetRootView()->AddPreTargetHandler(click_watcher_.get());
  } else {
    widget->GetRootView()->RemovePreTargetHandler(click_watcher_.get());
    click_watcher_.reset();
  }
}

void SpaceHeaderView::OnPressInWindow(const gfx::Point& point_in_screen) {
  // A press on the page leaves edit mode by taking the focus; the sidebar
  // takes no focus, so its presses leave it here.
  if (!name_->GetBoundsInScreen().Contains(point_in_screen)) {
    FocusPage();
  }
}

void SpaceHeaderView::OnPaint(gfx::Canvas* canvas) {
  views::View::OnPaint(canvas);
  // The row fill shows while the header is active. While the name is edited, it
  // shows where the field ends.
  if (!GetActive()) {
    return;
  }
  const int padding =
      GetLayoutConstant(LayoutConstant::kVerticalTabStripHorizontalPadding);
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setColor(GetColorProvider()->GetColor(
      kColorTabBackgroundInactiveHoverFrameActive));
  gfx::Rect bounds = GetLocalBounds();
  bounds.Inset(gfx::Insets::TLBR(kTopGap, padding, 0, padding));
  canvas->DrawRoundRect(
      bounds, GetLayoutConstant(LayoutConstant::kVerticalTabCornerRadius),
      flags);
}

gfx::Size SpaceHeaderView::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  // Below the gap, the header row is as tall as a tab row, so its hover fill
  // matches theirs. The name field centers in it.
  gfx::Size size = views::View::CalculatePreferredSize(available_size);
  size.set_height(kTopGap +
                  GetLayoutConstant(LayoutConstant::kVerticalTabHeight));
  return size;
}

void SpaceHeaderView::OnThemeChanged() {
  views::View::OnThemeChanged();
  UpdateButtonsVisibility();
}

bool SpaceHeaderView::HandleKeyEvent(views::Textfield* sender,
                                     const ui::KeyEvent& key_event) {
  if (key_event.type() != ui::EventType::kKeyPressed) {
    return false;
  }
  if (key_event.key_code() == ui::VKEY_RETURN) {
    // The name is kept now, also when the name field never had the focus.
    CommitName();
    const bool pick_icon = pick_icon_after_naming_ &&
                           !HasSpaceIcon(SpaceTheme::From(space_)->icon());
    pick_icon_after_naming_ = false;
    FocusPage();
    if (pick_icon) {
      OnIconPressed();
    }
    return true;
  }
  if (key_event.key_code() == ui::VKEY_ESCAPE) {
    pick_icon_after_naming_ = false;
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
  name_->SetCanProcessEventsWithinSubtree(true);
  SetWatchingClicks(true);
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnViewBoundsChanged(views::View* observed_view) {
  // The elided name fits the new width.
  if (!name_->HasFocus()) {
    Update();
  }
}

void SpaceHeaderView::OnViewBlurred(views::View* observed_view) {
  // Only Enter goes on from naming to the icon picker.
  pick_icon_after_naming_ = false;
  if (!reverting_) {
    CommitName();
  }
  SetWatchingClicks(false);
  // At rest the name reads as a title, not as a field: the header takes the
  // pointer, with no text cursor.
  name_->SetCanProcessEventsWithinSubtree(false);
  name_->SetFocusBehavior(FocusBehavior::NEVER);
  Update();
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnDidChangeFocus(views::View* focused_before,
                                       views::View* focused_now) {
  UpdateButtonsVisibility();
}

void SpaceHeaderView::ShowContextMenuForViewImpl(
    views::View* source,
    const gfx::Point& point,
    ui::mojom::MenuSourceType source_type) {
  // The header has the menu of its space; the rest of the sidebar has the
  // menu of the sidebar.
  SpaceMenu* const menu = Contains(source) ? menu_.get() : sidebar_menu_.get();
  menu->Run(gfx::Rect(point, gfx::Size()), views::MenuAnchorPosition::kTopLeft,
            source_type);
  UpdateButtonsVisibility();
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
  // Without an icon, the name starts where the icon would.
  const bool has_icon = HasSpaceIcon(SpaceTheme::From(space_)->icon());
  icon_button_->SetVisible(has_icon);
  const int name_inset = has_icon ? kNameInset : kGlyphInkInset;
  // A textfield draws its text 1 dip lower than a label in the same row; the
  // bottom margin lifts it onto the line of the tab titles.
  name_->SetProperty(views::kMarginsKey,
                     gfx::Insets::TLBR(0, name_inset, 2, 0));
  SchedulePaint();
}

void SpaceHeaderView::UpdateButtonsVisibility() {
  // At rest the header is the icon and the name, both quiet. While the user is
  // busy with it, it comes up and shows its buttons.
  const bool active = GetActive();
  static_cast<SpaceIconButton*>(icon_button_.get())->SetActive(active);
  for (views::Button* const button :
       {color_button_.get(), menu_button_.get()}) {
    button->layer()->SetOpacity(active ? 1.0f : 0.0f);
    // A touch, which has no hover before it, must not press an unseen button.
    button->SetCanProcessEventsWithinSubtree(active);
  }
  name_->SetTextColorId(active ? kColorTabForegroundActiveFrameActive
                               : kColorTabForegroundInactiveFrameActive);
  icon_button_->SchedulePaint();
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
  spaces::SaveSpace(space_);
}

void SpaceHeaderView::FocusPage() {
  if (BrowserView* const browser_view =
          BrowserView::GetBrowserViewForBrowser(space_)) {
    browser_view->GetContentsView()->RequestFocus();
  }
}

void SpaceHeaderView::OnIconPressed() {
  picker_menu_->ShowIconBubble();
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnColorPressed() {
  picker_menu_->ShowThemeBubble();
  UpdateButtonsVisibility();
}

void SpaceHeaderView::OnMenuPressed(const ui::Event& event) {
  menu_->Run(menu_button_->GetAnchorBoundsInScreen(),
             views::MenuAnchorPosition::kTopRight,
             ui::GetMenuSourceTypeForEvent(event));
  UpdateButtonsVisibility();
}

BEGIN_METADATA(SpaceHeaderView)
ADD_READONLY_PROPERTY_METADATA(bool, Active)
END_METADATA
