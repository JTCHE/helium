// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_theme_bubble.h"

#include <algorithm>
#include <memory>
#include <optional>
#include <utility>

#include "base/functional/bind.h"
#include "base/time/time.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/tabs/vertical/space_color_grid.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/events/event.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/layout/box_layout_view.h"
#include "ui/views/style/typography.h"
#include "ui/views/view_class_properties.h"
#include "ui/views/widget/widget.h"

namespace {

// The bubble keeps the same room on every side.
constexpr int kPadding = 16;
// The title heads the grid, so it sits closer to it than the grid sits to the
// button below, which is another way to pick.
constexpr int kTitleSpacing = 4;
constexpr int kSpacing = 8;

constexpr base::TimeDelta kApplyDelay = base::Milliseconds(60);

}  // namespace

// Picks no color. A disc crossed by a line stands for it, next to its name. A
// ring around the disc shows that the space has no color, as a ring in the
// grid shows its color.
class DefaultSpaceColorButton : public views::Button {
  METADATA_HEADER(DefaultSpaceColorButton, views::Button)

 public:
  // The hover fills this much room on every side of the disc and the name,
  // which hangs out of the column of the bubble.
  static constexpr int kPadding = 8;

  explicit DefaultSpaceColorButton(PressedCallback callback)
      : views::Button(std::move(callback)) {
    // Focus rings the hover, inside it, so that it stays clear of the edge of
    // the bubble.
    views::FocusRing::Install(this);
    views::FocusRing* const focus_ring = views::FocusRing::Get(this);
    focus_ring->SetOutsetFocusRingDisabled(true);
    focus_ring->SetHaloInset(views::FocusRing::kDefaultHaloThickness / 2);
    views::InstallRoundRectHighlightPathGenerator(this, gfx::Insets(),
                                                  kCornerRadius);
    auto* const layout = SetLayoutManager(std::make_unique<views::BoxLayout>(
        views::BoxLayout::Orientation::kHorizontal,
        gfx::Insets::TLBR(kPadding, kPadding + kDiscRoom, kPadding,
                          kPadding)));
    layout->set_cross_axis_alignment(
        views::BoxLayout::CrossAxisAlignment::kCenter);
    const std::u16string name =
        l10n_util::GetStringUTF16(IDS_SPACE_COLOR_DEFAULT);
    auto* const label = AddChildView(std::make_unique<views::Label>(
        name, views::style::CONTEXT_DIALOG_BODY_TEXT));
    label->SetCanProcessEventsWithinSubtree(false);
    GetViewAccessibility().SetName(name);
  }

  void SetSelected(bool selected) {
    if (selected_ != selected) {
      selected_ = selected;
      SchedulePaint();
    }
  }

 private:
  // views::Button:
  void PaintButtonContents(gfx::Canvas* canvas) override {
    const ui::ColorProvider* const color_provider = GetColorProvider();
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    if (GetState() == STATE_HOVERED || GetState() == STATE_PRESSED) {
      flags.setColor(
          color_provider->GetColor(ui::kColorSysStateHoverOnSubtle));
      canvas->DrawRoundRect(GetLocalBounds(), kCornerRadius, flags);
    }

    // The disc sits where the first column of dots sits in the grid above.
    const gfx::PointF center(
        GetMirroredXInView(kPadding + kDiscDiameter / 2),
        GetLocalBounds().CenterPoint().y());
    const SkColor line_color =
        color_provider->GetColor(ui::kColorSysOnSurfaceSubtle);
    flags.setStyle(cc::PaintFlags::kStroke_Style);
    flags.setStrokeCap(cc::PaintFlags::kRound_Cap);
    flags.setStrokeWidth(kLineWidth);
    flags.setColor(line_color);
    canvas->DrawCircle(center, (kDiscDiameter - kLineWidth) / 2, flags);
    const float reach = kDiscDiameter / 2 * 0.7f;
    canvas->DrawLine(center + gfx::Vector2dF(-reach, reach),
                     center + gfx::Vector2dF(reach, -reach), flags);
    if (selected_) {
      flags.setStrokeWidth(kRingWidth);
      flags.setColor(color_provider->GetColor(ui::kColorSysOnSurface));
      canvas->DrawCircle(center, kDiscDiameter / 2 + kRingGap + kRingWidth / 2,
                         flags);
    }
  }

  // The disc, its ring and the dots of the grid share their sizes.
  static constexpr int kDiscDiameter = 10;
  static constexpr float kRingGap = 2.0f;
  static constexpr float kRingWidth = 2.0f;
  static constexpr float kLineWidth = 1.5f;
  // The room the disc takes before the name.
  static constexpr int kDiscRoom = kDiscDiameter + 8;
  // The corners of the hover curve around the disc, at the padding from it.
  static constexpr int kCornerRadius = kDiscDiameter / 2 + kPadding;

  bool selected_ = false;
};

BEGIN_METADATA(DefaultSpaceColorButton)
END_METADATA

SpaceThemeBubble::SpaceThemeBubble(views::View* anchor_view,
                                   BrowserWindowInterface* space)
    : views::BubbleDialogDelegate(anchor_view, views::BubbleBorder::LEFT_TOP),
      space_(space->GetWeakPtr()),
      color_(SpaceTheme::From(space)->color()),
      original_color_(color_) {
  SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
  SetShowCloseButton(false);
  SetTitle(IDS_SPACE_COLOR_TITLE);

  // The dots and the disc line up with the title. The hover of the button
  // hangs out of that column, into the padding of the bubble. A view draws
  // only inside its parent, so the contents hold the hang.
  constexpr int kButtonPadding = DefaultSpaceColorButton::kPadding;
  const int dot_inset = SpaceColorGrid::GetDotInset();
  const int hang = std::max(kButtonPadding, dot_inset);
  set_title_margins(gfx::Insets::TLBR(kPadding, kPadding, 0, kPadding));
  set_margins(
      gfx::Insets::TLBR(kTitleSpacing, 0, kPadding - kButtonPadding, 0));
  auto contents = std::make_unique<views::BoxLayoutView>();
  contents->SetOrientation(views::BoxLayout::Orientation::kVertical);
  contents->SetInsideBorderInsets(gfx::Insets::VH(0, kPadding - hang));
  contents->SetCrossAxisAlignment(views::BoxLayout::CrossAxisAlignment::kStart);
  contents->SetBetweenChildSpacing(kSpacing);

  grid_ = contents->AddChildView(std::make_unique<SpaceColorGrid>(
      base::BindRepeating(&SpaceThemeBubble::OnColorPicked,
                          base::Unretained(this))));
  grid_->SetProperty(views::kMarginsKey,
                     gfx::Insets::VH(0, hang - dot_inset));
  grid_->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_COLOR_TITLE));
  grid_->SetColor(color_);

  default_button_ =
      contents->AddChildView(std::make_unique<DefaultSpaceColorButton>(
          base::BindRepeating(&SpaceThemeBubble::OnDefaultPressed,
                              base::Unretained(this))));
  default_button_->SetProperty(
      views::kMarginsKey,
      gfx::Insets::TLBR(-kButtonPadding, hang - kButtonPadding, 0, 0));
  default_button_->SetSelected(!color_);

  SetContentsView(std::move(contents));
}

SpaceThemeBubble::~SpaceThemeBubble() = default;

std::unique_ptr<views::Widget> SpaceThemeBubble::Show(
    base::OnceClosure close_callback) {
  close_callback_ = std::move(close_callback);
  std::unique_ptr<views::Widget> widget =
      views::BubbleDialogDelegate::CreateBubble(this);
  widget->MakeCloseSynchronous(base::BindOnce(
      &SpaceThemeBubble::OnBubbleCloseRequested, base::Unretained(this)));
  widget->Show();
  return widget;
}

void SpaceThemeBubble::OnBubbleCloseRequested(
    views::Widget::ClosedReason reason) {
  if (reason == views::Widget::ClosedReason::kEscKeyPressed) {
    apply_timer_.Stop();
    color_ = original_color_;
    Apply();
  }
  std::move(close_callback_).Run();
}

void SpaceThemeBubble::WindowClosing() {
  grid_ = nullptr;
  default_button_ = nullptr;
  // The last change reaches the window even if the bubble closes before the
  // change was due.
  if (apply_timer_.IsRunning()) {
    apply_timer_.Stop();
    Apply();
  }
}

void SpaceThemeBubble::OnColorPicked(const SpaceColor& color) {
  color_ = color;
  default_button_->SetSelected(false);
  ScheduleApply();
}

void SpaceThemeBubble::OnDefaultPressed(const ui::Event& event) {
  color_.reset();
  grid_->SetColor(std::nullopt);
  default_button_->SetSelected(true);
  ScheduleApply();
  // Enter keeps the pick and closes, as it does in the grid.
  if (event.IsKeyEvent() && event.AsKeyEvent()->key_code() == ui::VKEY_RETURN) {
    GetWidget()->Close();
  }
}

void SpaceThemeBubble::ScheduleApply() {
  if (!apply_timer_.IsRunning()) {
    apply_timer_.Start(
        FROM_HERE, kApplyDelay,
        base::BindOnce(&SpaceThemeBubble::Apply, base::Unretained(this)));
  }
}

void SpaceThemeBubble::Apply() {
  // The space may have closed while the bubble was open.
  if (!space_) {
    return;
  }

  SpaceTheme::From(space_.get())->SetColor(color_);
  SaveToSession();
}

void SpaceThemeBubble::SaveToSession() {
  SessionService* const session_service =
      SessionServiceFactory::GetForProfileIfExisting(space_->GetProfile());
  if (session_service) {
    session_service->AddWindowExtraData(
        space_->GetSessionID(), SpaceTheme::kSessionKey,
        SpaceTheme::From(space_.get())->ToSessionValue());
  }
}
