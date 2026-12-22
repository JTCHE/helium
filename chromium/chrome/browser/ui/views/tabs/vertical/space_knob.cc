// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_knob.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "base/functional/bind.h"
#include "base/i18n/number_formatting.h"
#include "base/location.h"
#include "base/numerics/angle_conversions.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/tabs/vertical/space_level_display.h"
#include "chrome/grit/generated_resources.h"
#include "ui/accessibility/ax_action_data.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/cursor/cursor.h"
#include "ui/base/cursor/mojom/cursor_type.mojom.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_id.h"
#include "ui/events/event.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/animation/animation.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/cubic_bezier.h"
#include "ui/gfx/geometry/vector2d.h"
#include "ui/gfx/scoped_canvas.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/metrics.h"
#include "ui/views/style/platform_style.h"
#include "ui/views/widget/widget.h"

namespace {

// The circle that takes a drag, in the middle of the view.
constexpr float kDragRadius = 66.0f;
constexpr int kFocusRingGap = 3;
constexpr int kDisplayTop = 150;
constexpr float kDisplayLeft = 72.5f;

constexpr SkColor kNeutralColor = SkColorSetRGB(0x8A, 0x8F, 0x98);
constexpr double kDisabledOpacity = 0.45;
constexpr double kPressedScale = 0.97;

// The wheel goes this many pixels for a level. A notch is 100 pixels, as in a
// page.
constexpr double kWheelPixelsPerLevel = 28;
// A notch is one level. Dia takes the 100 pixels of a web page, which skips 3.
constexpr double kPixelsPerWheelNotch = kWheelPixelsPerLevel;

// Two presses this near to each other may be a double click.
constexpr float kDoubleClickDistance = 4.0f;

// The flicker of the lit ticks: from full to low opacity and back, each tick a
// bit ahead of the one before.
constexpr double kFlickerLowOpacity = 0.55;
constexpr base::TimeDelta kFlickerHalfPeriod = base::Milliseconds(450);
constexpr base::TimeDelta kFlickerTickLead = base::Milliseconds(70);
constexpr base::TimeDelta kFlickerFrame = base::Hertz(60);

SpaceTransitionTiming GetTurnTiming(bool dragging) {
  return {base::Milliseconds(dragging ? 120 : 320),
          gfx::CubicBezier(0.3, 1.45, 0.5, 1)};
}

SpaceTransitionTiming GetPressTiming() {
  return {base::Milliseconds(150), gfx::CubicBezier(0.16, 1, 0.3, 1)};
}

// The "ease" of CSS.
SpaceTransitionTiming GetFadeTiming(int milliseconds) {
  return {base::Milliseconds(milliseconds),
          gfx::CubicBezier(0.25, 0.1, 0.25, 1)};
}

double GetTurnOfLevel(int level) {
  return (level - SpaceColor::kDefaultLevel) * kSpaceKnobDegreesPerLevel;
}

gfx::PointF GetCenter() {
  return gfx::PointF(SpaceKnob::kSize / 2.0f, SpaceKnob::kSize / 2.0f);
}

// The angle of `point` around the center, in degrees clockwise from the top.
double GetAngle(const gfx::PointF& point) {
  const gfx::Vector2dF from_center = point - GetCenter();
  return base::RadToDeg(std::atan2(from_center.x(), -from_center.y()));
}

bool IsOnKnob(const gfx::PointF& point) {
  return (point - GetCenter()).Length() <= kDragRadius;
}

bool IsAtEleven(const SpaceColor& color) {
  return color.theme != SpaceColorTheme::kNeutral &&
         color.level == SpaceColor::kMaximumLevel;
}

}  // namespace

SpaceKnob::SpaceKnob(LevelCallback level_callback)
    : level_callback_(std::move(level_callback)),
      turn_(0,
            base::BindRepeating(&views::View::SchedulePaint,
                                base::Unretained(this))),
      body_scale_(1,
                  base::BindRepeating(&views::View::SchedulePaint,
                                      base::Unretained(this))),
      opacity_(1,
               base::BindRepeating(&views::View::SchedulePaint,
                                   base::Unretained(this))),
      glow_(0,
            base::BindRepeating(&views::View::SchedulePaint,
                                base::Unretained(this))) {
  for (std::unique_ptr<SpaceTransition>& lit : lit_) {
    lit = std::make_unique<SpaceTransition>(
        0, base::BindRepeating(&views::View::SchedulePaint,
                               base::Unretained(this)));
  }
  SetFocusBehavior(views::PlatformStyle::kDefaultFocusBehavior);
  views::FocusRing::Install(this);
  // The dial is light in a dark window too, so the ring is dark in both modes.
  views::FocusRing::Get(this)->SetColorId(ui::kColorRefPrimary20);
  constexpr int kRingInset =
      kSize / 2 - static_cast<int>(kSpaceKnobBodyRadius) - kFocusRingGap;
  views::InstallCircleHighlightPathGenerator(this, gfx::Insets(kRingInset));
  GetViewAccessibility().SetRole(ax::mojom::Role::kSlider);
  GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_COLOR_LEVEL));
  GetViewAccessibility().AddAction(ax::mojom::Action::kIncrement);
  GetViewAccessibility().AddAction(ax::mojom::Action::kDecrement);
}

SpaceKnob::~SpaceKnob() = default;

void SpaceKnob::SetColor(const SpaceColor& color) {
  if (color_ == color) {
    return;
  }
  const bool is_first = !color_;
  color_ = color;

  const auto move = [is_first](SpaceTransition& transition, double target,
                               const SpaceTransitionTiming& timing) {
    if (is_first) {
      transition.JumpTo(target);
    } else {
      transition.AnimateTo(target, timing);
    }
  };
  const bool is_neutral = color.theme == SpaceColorTheme::kNeutral;
  move(turn_, GetTurnOfLevel(color.level), GetTurnTiming(drag_.has_value()));
  move(opacity_, is_neutral ? kDisabledOpacity : 1, GetFadeTiming(200));
  move(glow_, IsAtEleven(color) ? 1 : 0, GetFadeTiming(250));
  for (int i = 0; i < kSpaceKnobTickCount; ++i) {
    move(*lit_[i], i <= color.level ? 1 : 0, GetFadeTiming(180));
  }

  if (is_neutral) {
    EndDrag();
  }
  SetEnabled(!is_neutral);
  // This also sends the value change event.
  GetViewAccessibility().SetValue(l10n_util::GetStringFUTF16(
      IDS_SPACE_COLOR_LEVEL_VALUE, base::FormatNumber(color.level),
      base::FormatNumber(SpaceColor::kMaximumLevel)));
  UpdateFlicker();
  SchedulePaint();
}

int SpaceKnob::GetLevel() const {
  return color_.value_or(SpaceColor()).level;
}

gfx::Size SpaceKnob::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  return gfx::Size(kSize, kSize);
}

void SpaceKnob::OnPaint(gfx::Canvas* canvas) {
  views::View::OnPaint(canvas);
  if (!color_) {
    return;
  }

  gfx::ScopedCanvas scoped_canvas(canvas);
  const float opacity = static_cast<float>(opacity_.GetValue());
  if (opacity < 1) {
    cc::PaintFlags layer_flags;
    layer_flags.setAlphaf(opacity);
    canvas->SaveLayerWithFlags(layer_flags);
  }
  PaintSpaceKnob(canvas, GetCenter(), GetLook());
  canvas->sk_canvas()->translate(kDisplayLeft, kDisplayTop);
  PaintSpaceLevelDisplay(canvas, color_->level, glow_.GetValue());
  if (opacity < 1) {
    canvas->Restore();
  }
}

ui::Cursor SpaceKnob::GetCursor(const ui::MouseEvent& event) {
  if (drag_) {
    return ui::mojom::CursorType::kGrabbing;
  }
  if (GetEnabled() && IsOnKnob(event.location_f())) {
    return ui::mojom::CursorType::kGrab;
  }
  return views::View::GetCursor(event);
}

bool SpaceKnob::OnMousePressed(const ui::MouseEvent& event) {
  if (!GetEnabled() || !event.IsOnlyLeftMouseButton() ||
      !IsOnKnob(event.location_f())) {
    // The panel around the knob takes the press, so that it does not reach the
    // parent, which closes.
    return true;
  }
  if (IsSecondPress(event)) {
    PickLevel(SpaceColor::kDefaultLevel);
  }
  StartDrag(event.location_f());
  return true;
}

bool SpaceKnob::OnMouseDragged(const ui::MouseEvent& event) {
  ContinueDrag(event.location_f());
  return true;
}

void SpaceKnob::OnMouseReleased(const ui::MouseEvent& event) {
  EndDrag();
}

void SpaceKnob::OnMouseCaptureLost() {
  EndDrag();
}

bool SpaceKnob::OnMouseWheel(const ui::MouseWheelEvent& event) {
  if (!GetEnabled() ||
      std::abs(event.y_offset()) < std::abs(event.x_offset())) {
    return true;
  }
  wheel_rest_ += event.y_offset() * kPixelsPerWheelNotch /
                 ui::MouseWheelEvent::kWheelDelta;
  const int levels = static_cast<int>(wheel_rest_ / kWheelPixelsPerLevel);
  if (levels != 0) {
    wheel_rest_ -= levels * kWheelPixelsPerLevel;
    PickLevel(color_->level + levels);
  }
  return true;
}

void SpaceKnob::OnGestureEvent(ui::GestureEvent* event) {
  switch (event->type()) {
    case ui::EventType::kGestureTapDown:
      if (GetEnabled() && IsOnKnob(event->location_f())) {
        StartDrag(event->location_f());
      }
      break;
    case ui::EventType::kGestureScrollBegin:
    case ui::EventType::kGestureScrollUpdate:
      ContinueDrag(event->location_f());
      break;
    case ui::EventType::kGestureTap:
      if (drag_ && event->details().tap_count() == 2) {
        PickLevel(SpaceColor::kDefaultLevel);
      }
      break;
    case ui::EventType::kGestureEnd:
      EndDrag();
      break;
    default:
      break;
  }
  // The panel around the knob takes the touch, as it takes a press.
  event->SetHandled();
}

bool SpaceKnob::OnKeyPressed(const ui::KeyEvent& event) {
  // Enter keeps the color and closes, as a click away does.
  if (event.key_code() == ui::VKEY_RETURN) {
    GetWidget()->Close();
    return true;
  }
  if (!GetEnabled()) {
    return false;
  }
  switch (event.key_code()) {
    case ui::VKEY_UP:
    case ui::VKEY_RIGHT:
      PickLevel(color_->level + 1);
      return true;
    case ui::VKEY_DOWN:
    case ui::VKEY_LEFT:
      PickLevel(color_->level - 1);
      return true;
    case ui::VKEY_HOME:
      PickLevel(0);
      return true;
    case ui::VKEY_END:
      PickLevel(SpaceColor::kMaximumLevel);
      return true;
    default:
      return false;
  }
}

bool SpaceKnob::HandleAccessibleAction(const ui::AXActionData& action_data) {
  if (GetEnabled() && action_data.action == ax::mojom::Action::kIncrement) {
    PickLevel(color_->level + 1);
    return true;
  }
  if (GetEnabled() && action_data.action == ax::mojom::Action::kDecrement) {
    PickLevel(color_->level - 1);
    return true;
  }
  return views::View::HandleAccessibleAction(action_data);
}

bool SpaceKnob::IsSecondPress(const ui::MouseEvent& event) {
  const std::optional<Press> previous = std::exchange(
      last_press_, Press{event.time_stamp(), event.location_f()});
  if (!previous ||
      event.time_stamp() - previous->time > views::GetDoubleClickInterval() ||
      (event.location_f() - previous->location).Length() >
          kDoubleClickDistance) {
    return false;
  }
  // A third press starts over.
  last_press_.reset();
  return true;
}

void SpaceKnob::StartDrag(const gfx::PointF& location) {
  drag_ = Drag{.angle = GetAngle(location), .start_level = color_->level};
  body_scale_.AnimateTo(kPressedScale, GetPressTiming());
}

void SpaceKnob::ContinueDrag(const gfx::PointF& location) {
  if (!drag_) {
    return;
  }
  const double angle = GetAngle(location);
  // The short way around, also over the bottom.
  drag_->turned += std::fmod(angle - drag_->angle + 540, 360) - 180;
  // Past an end the turn does not add up, so that the way back starts at once.
  drag_->turned = std::clamp(
      drag_->turned, -drag_->start_level * kSpaceKnobDegreesPerLevel,
      (SpaceColor::kMaximumLevel - drag_->start_level) *
          kSpaceKnobDegreesPerLevel);
  drag_->angle = angle;
  PickLevel(static_cast<int>(
      std::floor(drag_->start_level +
                 drag_->turned / kSpaceKnobDegreesPerLevel + 0.5)));
}

void SpaceKnob::EndDrag() {
  drag_.reset();
  body_scale_.AnimateTo(1, GetPressTiming());
}

void SpaceKnob::PickLevel(int level) {
  level = std::clamp(level, 0, SpaceColor::kMaximumLevel);
  if (level != color_->level) {
    level_callback_.Run(level);
  }
}

void SpaceKnob::UpdateFlicker() {
  if (!IsAtEleven(*color_) || gfx::Animation::PrefersReducedMotion() ||
      !gfx::Animation::ShouldRenderRichAnimation()) {
    flicker_timer_.Stop();
    return;
  }
  if (!flicker_timer_.IsRunning()) {
    flicker_start_ = base::TimeTicks::Now();
    flicker_timer_.Start(FROM_HERE, kFlickerFrame,
                         base::BindRepeating(&views::View::SchedulePaint,
                                             base::Unretained(this)));
  }
}

double SpaceKnob::GetFlickerOpacity(int tick) const {
  if (!flicker_timer_.IsRunning()) {
    return 1;
  }
  // The star flickers with the first tick.
  const int lead = tick == SpaceColor::kMaximumLevel ? 0 : tick;
  const double half_periods =
      (base::TimeTicks::Now() - flicker_start_ + lead * kFlickerTickLead) /
      kFlickerHalfPeriod;
  // Goes from 0 to 1 and back to 0.
  const double progress = 1 - std::abs(std::fmod(half_periods, 2) - 1);
  const double eased = gfx::CubicBezier(0.42, 0, 0.58, 1).Solve(progress);
  return std::lerp(1.0, kFlickerLowOpacity, eased);
}

SpaceKnobLook SpaceKnob::GetLook() const {
  SpaceKnobLook look;
  const bool is_neutral = color_->theme == SpaceColorTheme::kNeutral;
  look.theme_color = is_neutral ? kNeutralColor
                                : GetSpaceColorThemeInfo(color_->theme).primary;
  look.indicator_color =
      is_neutral ? kNeutralColor : SpaceTheme::GetSeedColor(*color_);
  look.turn = turn_.GetValue();
  look.body_scale = body_scale_.GetValue();
  look.glow = glow_.GetValue();
  for (int i = 0; i < kSpaceKnobTickCount; ++i) {
    look.ticks[i] = {.lit = lit_[i]->GetValue(),
                     .opacity = GetFlickerOpacity(i)};
  }
  return look;
}

BEGIN_METADATA(SpaceKnob)
ADD_READONLY_PROPERTY_METADATA(int, Level)
END_METADATA
