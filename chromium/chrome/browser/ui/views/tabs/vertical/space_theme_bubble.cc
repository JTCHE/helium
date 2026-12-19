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
#include "chrome/browser/ui/views/frame/space_config.h"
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
#include "ui/views/bubble/bubble_frame_view.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/layout/box_layout_view.h"
#include "ui/views/style/typography.h"
#include "ui/views/style/typography_provider.h"
#include "ui/views/view_class_properties.h"
#include "ui/views/widget/widget.h"

namespace {

// The bubble keeps the same room on every side.
constexpr int kPadding = 16;
// The title heads the grid, so it sits close to it.
constexpr int kTitleSpacing = 4;

constexpr base::TimeDelta kApplyDelay = base::Milliseconds(60);

}  // namespace

SpaceThemeBubble::SpaceThemeBubble(views::View* anchor_view,
                                   BrowserWindowInterface* space)
    : views::BubbleDialogDelegate(anchor_view, views::BubbleBorder::TOP_LEFT),
      space_(space->GetWeakPtr()),
      color_(SpaceTheme::From(space)->color()),
      original_color_(color_) {
  SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
  SetShowCloseButton(false);
  SetTitle(IDS_SPACE_COLOR_TITLE);

  // The dots line up with the title. The room the handle needs around the
  // outer dots hangs into the padding of the bubble.
  const int dot_inset = SpaceColorGrid::GetDotInset();
  set_title_margins(gfx::Insets::TLBR(kPadding, kPadding, 0, kPadding));
  set_margins(gfx::Insets::TLBR(kTitleSpacing, kPadding - dot_inset,
                                kPadding - dot_inset, kPadding - dot_inset));
  auto grid = std::make_unique<SpaceColorGrid>(base::BindRepeating(
      &SpaceThemeBubble::OnColorPicked, base::Unretained(this)));
  grid->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_COLOR_TITLE));
  grid->SetColor(color_);
  grid_ = SetContentsView(std::move(grid));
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

void SpaceThemeBubble::OnWidgetInitialized() {
  // The title matches the name in the header: its size and its gray
  // anti-aliasing.
  views::Label* const title = GetBubbleFrameView()->default_title();
  if (title) {
    title->SetSubpixelRenderingEnabled(false);
    title->SetFontList(views::TypographyProvider::Get()
                           .GetFont(views::style::CONTEXT_LABEL,
                                    views::style::STYLE_PRIMARY)
                           .DeriveWithSizeDelta(1)
                           .DeriveWithWeight(gfx::Font::Weight::SEMIBOLD));
  }
}

void SpaceThemeBubble::WindowClosing() {
  grid_ = nullptr;
  // The last change reaches the window even if the bubble closes before the
  // change was due.
  if (apply_timer_.IsRunning()) {
    apply_timer_.Stop();
    Apply();
  }
}

void SpaceThemeBubble::OnColorPicked(std::optional<SpaceColor> color) {
  color_ = color;
  ScheduleApply();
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
  spaces::SaveSpace(space_.get());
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
