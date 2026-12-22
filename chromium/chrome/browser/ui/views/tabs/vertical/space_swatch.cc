// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_swatch.h"

#include <utility>

#include "base/functional/bind.h"
#include "base/i18n/rtl.h"
#include "base/numerics/safe_conversions.h"
#include "cc/paint/paint_flags.h"
#include "cc/paint/paint_shader.h"
#include "chrome/grit/generated_resources.h"
#include "components/strings/grit/components_strings.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_id.h"
#include "ui/events/event.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/cubic_bezier.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/point_f.h"
#include "ui/gfx/geometry/transform.h"
#include "ui/gfx/scoped_canvas.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/widget/widget.h"

namespace {

constexpr float kDotRadius = SpaceSwatch::kDotSize / 2.0f;
constexpr float kRingWidth = 1.5f;
constexpr float kRingOutset = 3.5f;
constexpr float kFocusRingThickness = 1.5f;
constexpr double kHiddenRingScale = 0.4;
constexpr double kPressedScale = 0.9;

constexpr SkColor kNeutralRingColor = SkColorSetRGB(0xB4, 0xB8, 0xC1);
constexpr SkColor kNeutralDotStartColor = SkColorSetRGB(0xF4, 0xF5, 0xF7);
constexpr SkColor kNeutralDotBorderColor = SkColorSetA(SK_ColorBLACK, 0x24);
constexpr float kNeutralDotBorderWidth = 0.5f;

SpaceTransitionTiming GetPressTiming() {
  return {base::Milliseconds(150), gfx::CubicBezier(0.16, 1, 0.3, 1)};
}

SpaceTransitionTiming GetRingOpacityTiming() {
  return {base::Milliseconds(200), gfx::CubicBezier(0.25, 0.1, 0.25, 1)};
}

SpaceTransitionTiming GetRingScaleTiming() {
  return {base::Milliseconds(350), gfx::CubicBezier(0.3, 1.5, 0.5, 1)};
}

int GetThemeNameId(SpaceColorTheme theme) {
  switch (theme) {
    case SpaceColorTheme::kNeutral:
      return IDS_SPACE_COLOR_DEFAULT;
    case SpaceColorTheme::kGreen:
      return IDS_TAB_GROUP_COLOR_GREEN;
    case SpaceColorTheme::kBlue:
      return IDS_TAB_GROUP_COLOR_BLUE;
    case SpaceColorTheme::kPurple:
      return IDS_TAB_GROUP_COLOR_PURPLE;
    case SpaceColorTheme::kYellow:
      return IDS_TAB_GROUP_COLOR_YELLOW;
    case SpaceColorTheme::kPink:
      return IDS_TAB_GROUP_COLOR_PINK;
    case SpaceColorTheme::kRed:
      return IDS_TAB_GROUP_COLOR_RED;
    case SpaceColorTheme::kOrange:
      return IDS_TAB_GROUP_COLOR_ORANGE;
  }
}

}  // namespace

SpaceSwatch::SpaceSwatch(const SpaceColorThemeInfo& info,
                         PressedCallback pressed_callback,
                         StepCallback step_callback)
    : views::Button(std::move(pressed_callback)),
      info_(info),
      step_callback_(std::move(step_callback)),
      press_scale_(1,
                   base::BindRepeating(&views::View::SchedulePaint,
                                       base::Unretained(this))),
      ring_opacity_(0,
                    base::BindRepeating(&views::View::SchedulePaint,
                                        base::Unretained(this))),
      ring_scale_(kHiddenRingScale,
                  base::BindRepeating(&views::View::SchedulePaint,
                                      base::Unretained(this))) {
  // The row gives the focus to one swatch.
  SetFocusBehavior(FocusBehavior::NEVER);
  views::FocusRing::Install(this);
  // The dial is light in a dark window too, so the ring is dark in both modes.
  views::FocusRing::Get(this)->SetColorId(ui::kColorRefPrimary20);
  views::FocusRing::Get(this)->SetHaloThickness(kFocusRingThickness);
  // Close to the ring of the selected swatch, and clear of the next dots.
  views::InstallCircleHighlightPathGenerator(this, gfx::Insets(1));
  GetViewAccessibility().SetRole(ax::mojom::Role::kRadioButton);
  GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(GetThemeNameId(info.theme)));
  UpdateAccessibleCheckedState();
}

SpaceSwatch::~SpaceSwatch() = default;

bool SpaceSwatch::GetSelected() const {
  return selected_;
}

void SpaceSwatch::SetSelected(bool selected, bool animate) {
  if (selected_ == selected) {
    return;
  }
  selected_ = selected;
  UpdateAccessibleCheckedState();
  const double opacity = selected ? 1 : 0;
  const double scale = selected ? 1 : kHiddenRingScale;
  if (animate) {
    ring_opacity_.AnimateTo(opacity, GetRingOpacityTiming());
    ring_scale_.AnimateTo(scale, GetRingScaleTiming());
  } else {
    ring_opacity_.JumpTo(opacity);
    ring_scale_.JumpTo(scale);
  }
}

gfx::Size SpaceSwatch::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  return gfx::Size(kSize, kSize);
}

bool SpaceSwatch::OnKeyPressed(const ui::KeyEvent& event) {
  const int forward = base::i18n::IsRTL() ? -1 : 1;
  switch (event.key_code()) {
    case ui::VKEY_LEFT:
      step_callback_.Run(-forward);
      return true;
    case ui::VKEY_RIGHT:
      step_callback_.Run(forward);
      return true;
    case ui::VKEY_UP:
      step_callback_.Run(-1);
      return true;
    case ui::VKEY_DOWN:
      step_callback_.Run(1);
      return true;
    case ui::VKEY_RETURN:
      // Enter keeps the color and closes, as a click away does.
      GetWidget()->Close();
      return true;
    default:
      return views::Button::OnKeyPressed(event);
  }
}

void SpaceSwatch::StateChanged(ButtonState old_state) {
  views::Button::StateChanged(old_state);
  press_scale_.AnimateTo(GetState() == STATE_PRESSED ? kPressedScale : 1,
                         GetPressTiming());
}

void SpaceSwatch::PaintButtonContents(gfx::Canvas* canvas) {
  gfx::ScopedCanvas scoped_canvas(canvas);
  gfx::Transform to_center;
  to_center.Translate(width() / 2.0f, height() / 2.0f);
  to_center.Scale(press_scale_.GetValue());
  canvas->Transform(to_center);
  PaintDot(canvas);
  PaintRing(canvas);
}

void SpaceSwatch::UpdateAccessibleCheckedState() {
  GetViewAccessibility().SetCheckedState(
      selected_ ? ax::mojom::CheckedState::kTrue
                : ax::mojom::CheckedState::kFalse);
}

void SpaceSwatch::PaintDot(gfx::Canvas* canvas) {
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  if (info_.theme != SpaceColorTheme::kNeutral) {
    flags.setColor(info_.primary);
    canvas->DrawCircle(gfx::PointF(), kDotRadius, flags);
    return;
  }

  const SkPoint gradient_ends[] = {{-kDotRadius, -kDotRadius},
                                   {kDotRadius, kDotRadius}};
  const SkColor4f gradient_colors[] = {
      SkColor4f::FromColor(kNeutralDotStartColor),
      SkColor4f::FromColor(info_.secondary)};
  flags.setShader(cc::PaintShader::MakeLinearGradient(
      gradient_ends, gradient_colors, /*pos=*/nullptr,
      std::size(gradient_colors), SkTileMode::kClamp));
  canvas->DrawCircle(gfx::PointF(), kDotRadius, flags);

  cc::PaintFlags border_flags;
  border_flags.setAntiAlias(true);
  border_flags.setStyle(cc::PaintFlags::kStroke_Style);
  border_flags.setStrokeWidth(kNeutralDotBorderWidth);
  border_flags.setColor(kNeutralDotBorderColor);
  canvas->DrawCircle(gfx::PointF(), kDotRadius - kNeutralDotBorderWidth / 2,
                     border_flags);
}

void SpaceSwatch::PaintRing(gfx::Canvas* canvas) {
  const double opacity = ring_opacity_.GetValue();
  if (opacity <= 0) {
    return;
  }
  const float scale = static_cast<float>(ring_scale_.GetValue());
  const SkColor color = info_.theme == SpaceColorTheme::kNeutral
                            ? kNeutralRingColor
                            : info_.primary;
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setStyle(cc::PaintFlags::kStroke_Style);
  flags.setStrokeWidth(kRingWidth * scale);
  flags.setColor(SkColorSetA(color, base::ClampRound<uint8_t>(255 * opacity)));
  canvas->DrawCircle(gfx::PointF(),
                     (kDotRadius + kRingOutset - kRingWidth / 2) * scale,
                     flags);
}

BEGIN_METADATA(SpaceSwatch)
ADD_READONLY_PROPERTY_METADATA(bool, Selected)
END_METADATA
