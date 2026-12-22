// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_theme_bubble.h"

#include <memory>
#include <optional>
#include <utility>

#include "base/functional/bind.h"
#include "base/time/time.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/frame/space_config.h"
#include "chrome/browser/ui/views/tabs/vertical/space_theme_dial.h"
#include "chrome/grit/generated_resources.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/views/bubble/bubble_border.h"
#include "ui/views/view.h"
#include "ui/views/widget/widget.h"

namespace {

// The room between the anchor and the card.
constexpr int kAnchorGap = 8;

// The card reaches this far over the sidebar, as in Dia, so the list and its
// new color stay in view.
constexpr int kSidebarOverlap = 10;

constexpr base::TimeDelta kApplyDelay = base::Milliseconds(60);

}  // namespace

SpaceThemeBubble::SpaceThemeBubble(views::View* anchor_view,
                                   BrowserWindowInterface* space)
    : views::BubbleDialogDelegate(anchor_view, views::BubbleBorder::LEFT_TOP),
      space_(space->GetWeakPtr()),
      color_(SpaceTheme::From(space)->color()),
      original_color_(color_) {
  SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
  SetShowCloseButton(false);
  SetAccessibleTitle(l10n_util::GetStringUTF16(IDS_SPACE_COLOR_TITLE));

  // Only the dial shows, and it paints its own shadows.
  set_shadow(views::BubbleBorder::NO_SHADOW);
  SetBackgroundColor(SK_ColorTRANSPARENT);
  set_corner_radius(0);
  set_margins(gfx::Insets());
  SetContentsView(std::make_unique<SpaceThemeDial>(
      color_, base::BindRepeating(&SpaceThemeBubble::OnColorPicked,
                                  base::Unretained(this))));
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
  // The last change reaches the window even if the bubble closes before the
  // change was due.
  if (apply_timer_.IsRunning()) {
    apply_timer_.Stop();
    Apply();
  }
}

void SpaceThemeBubble::OnBeforeBubbleWidgetInit(
    views::Widget::InitParams* params,
    views::Widget* widget) const {
  // Without a shadow of its own, a bubble gets one around its window.
  params->shadow_type = views::Widget::InitParams::ShadowType::kNone;
}

gfx::Rect SpaceThemeBubble::GetAnchorRect() const {
  // The anchor is a row of the sidebar or a button in one, and the picker hangs
  // at the edge of the sidebar in both cases.
  gfx::Rect anchor = views::BubbleDialogDelegate::GetAnchorRect();
  const views::View* const view = GetAnchorView();
  if (view && view->parent()) {
    const gfx::Rect row = view->parent()->GetBoundsInScreen();
    anchor.set_x(row.x());
    anchor.set_width(row.width());
  }
  return anchor;
}

gfx::Rect SpaceThemeBubble::GetBubbleBounds() {
  // The card and the panel line up with the anchor, not the room for their
  // shadows.
  gfx::Rect bounds = views::BubbleDialogDelegate::GetBubbleBounds();
  const gfx::Rect anchor = GetAnchorRect();
  const gfx::Insets margins = SpaceThemeDial::GetShadowMargins();
  int across = 0;
  if (bounds.x() >= anchor.right()) {
    across = -margins.left() - kSidebarOverlap;
  } else if (bounds.right() <= anchor.x()) {
    across = margins.right() + kSidebarOverlap;
  }
  int down = 0;
  if (bounds.y() == anchor.y()) {
    down = anchor.height() + kAnchorGap - margins.top();
  } else if (bounds.bottom() == anchor.bottom()) {
    down = margins.bottom() - kAnchorGap - anchor.height();
  }
  bounds.Offset(across, down);
  return bounds;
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
