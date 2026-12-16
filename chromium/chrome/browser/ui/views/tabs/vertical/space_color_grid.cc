// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_color_grid.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "base/i18n/rtl.h"
#include "base/time/time.h"
#include "cc/paint/paint_flags.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/events/event.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/gfx/animation/animation.h"
#include "ui/gfx/animation/tween.h"
#include "ui/gfx/canvas.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/widget/widget.h"

namespace {

constexpr int kColumns = 25;
// The rows of color go from vivid to muted. The last row is gray: it gives
// the space no color.
constexpr int kColorRows = 9;
constexpr int kRows = kColorRows + 1;
// The intensity that stands for no color, on the gray row.
constexpr float kNeutralIntensity = -1.0f;
constexpr int kDotSpacing = 10;
constexpr float kDotDiameter = 4.0f;
// The handle covers the dots next to it, and may sit on the outer dots, so the
// grid leaves room for it.
constexpr float kHandleDiameter = kDotSpacing * 2 + kDotDiameter;
constexpr float kHandleBorderWidth = 2.0f;
// The focus ring keeps this much room around the outer dots.
constexpr int kFocusRingGap = 4;

// The hue of the first column. The hue goes around the circle across, and
// stops one column short of the first hue, so no two columns match.
constexpr float kFirstHue = 10.0f;
constexpr float kHueSpan = 360.0f * (kColumns - 1) / kColumns;

// An arrow key moves the handle by one dot.
constexpr float kHueStep = kHueSpan / (kColumns - 1);
constexpr float kIntensityStep = 1.0f / (kColorRows - 1);

constexpr base::TimeDelta kHandleSlideDuration = base::Milliseconds(140);

bool IsNeutral(const SpaceColor& color) {
  return color.intensity < 0;
}

// The color at `across` and `down`, each from 0 to 1 over the track. The
// lower half of the step to the gray row picks no color.
SpaceColor GetColorAtFraction(float across, float down) {
  const float hue = kFirstHue + across * kHueSpan;
  const float row = down * (kRows - 1);
  if (row > kColorRows - 0.5f) {
    return SpaceColor{hue, kNeutralIntensity};
  }
  return SpaceColor{hue,
                    std::clamp(1.0f - row / (kColorRows - 1), 0.0f, 1.0f)};
}

// The colors of the rows of color; the gray row takes its color from the
// theme when it is drawn.
std::vector<SkColor> GetDotColors() {
  std::vector<SkColor> colors;
  for (int row = 0; row < kColorRows; ++row) {
    for (int column = 0; column < kColumns; ++column) {
      colors.push_back(SpaceTheme::GetSeedColor(
          GetColorAtFraction(static_cast<float>(column) / (kColumns - 1),
                             static_cast<float>(row) / (kRows - 1))));
    }
  }
  return colors;
}

// The color the dots and the handle show for `color`.
SkColor GetShownColor(const SpaceColor& color,
                      const ui::ColorProvider* color_provider) {
  return IsNeutral(color)
             ? color_provider->GetColor(ui::kColorSysOnSurfaceSubtle)
             : SpaceTheme::GetSeedColor(color);
}

}  // namespace

SpaceColorGrid::SpaceColorGrid(PickedCallback picked_callback)
    : picked_callback_(std::move(picked_callback)),
      dot_colors_(GetDotColors()) {
  SetFocusBehavior(FocusBehavior::ALWAYS);
  views::FocusRing::Install(this);
  // The ring follows the theme, which a pick changes.
  views::FocusRing::Get(this)->SetColorId(ui::kColorFocusableBorderFocused);
  views::InstallRoundRectHighlightPathGenerator(
      this, gfx::Insets(GetDotInset() - kFocusRingGap),
      kDotDiameter / 2 + kFocusRingGap);
  GetViewAccessibility().SetRole(ax::mojom::Role::kColorWell);
  handle_animation_.SetSlideDuration(kHandleSlideDuration);
  handle_animation_.SetTweenType(gfx::Tween::EASE_OUT);
}

SpaceColorGrid::~SpaceColorGrid() = default;

void SpaceColorGrid::SetColor(std::optional<SpaceColor> color) {
  // No color sits in the middle of the gray row.
  Pick(color.value_or(GetColorAtFraction(0.5f, 1.0f)), /*slide=*/false,
       /*notify=*/false);
}

// static
int SpaceColorGrid::GetDotInset() {
  return (kHandleDiameter - kDotDiameter) / 2;
}

gfx::Size SpaceColorGrid::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  const gfx::RectF track = GetTrack();
  return gfx::Size(track.width() + kHandleDiameter,
                   track.height() + kHandleDiameter);
}

void SpaceColorGrid::OnPaint(gfx::Canvas* canvas) {
  views::View::OnPaint(canvas);

  const gfx::RectF track = GetTrack();
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  const SkColor gray =
      GetColorProvider()->GetColor(ui::kColorSysOnSurfaceSubtle);
  for (int row = 0; row < kRows; ++row) {
    for (int column = 0; column < kColumns; ++column) {
      const float across = column * kDotSpacing;
      flags.setColor(row < kColorRows ? dot_colors_[row * kColumns + column]
                                      : gray);
      canvas->DrawCircle(
          gfx::PointF(base::i18n::IsRTL() ? track.right() - across
                                          : track.x() + across,
                      track.y() + row * kDotSpacing),
          kDotDiameter / 2, flags);
    }
  }

  // Before the first pick, a hollow handle shows where the arrow keys start.
  if (!color_) {
    if (HasFocus()) {
      flags.setStyle(cc::PaintFlags::kStroke_Style);
      flags.setStrokeWidth(kHandleBorderWidth);
      flags.setColor(
          GetColorProvider()->GetColor(ui::kColorSysOnSurfaceSubtle));
      canvas->DrawCircle(GetPointOfColor(GetColorAtFraction(0.5f, 0.5f)),
                         (kHandleDiameter - kHandleBorderWidth) / 2, flags);
    }
    return;
  }
  const gfx::PointF center = GetHandleCenter();
  flags.setColor(GetShownColor(*color_, GetColorProvider()));
  canvas->DrawCircle(center, kHandleDiameter / 2, flags);
  flags.setStyle(cc::PaintFlags::kStroke_Style);
  flags.setStrokeWidth(kHandleBorderWidth);
  flags.setColor(GetColorProvider()->GetColor(ui::kColorSysOnSurface));
  canvas->DrawCircle(center, (kHandleDiameter - kHandleBorderWidth) / 2,
                     flags);
}

void SpaceColorGrid::OnFocus() {
  views::View::OnFocus();
  SchedulePaint();
}

void SpaceColorGrid::OnBlur() {
  views::View::OnBlur();
  SchedulePaint();
}

bool SpaceColorGrid::OnMousePressed(const ui::MouseEvent& event) {
  if (!event.IsOnlyLeftMouseButton()) {
    return false;
  }
  Pick(GetColorAt(event.location_f()), /*slide=*/true, /*notify=*/true);
  return true;
}

bool SpaceColorGrid::OnMouseDragged(const ui::MouseEvent& event) {
  Pick(GetColorAt(event.location_f()), /*slide=*/false, /*notify=*/true);
  return true;
}

bool SpaceColorGrid::OnKeyPressed(const ui::KeyEvent& event) {
  // Enter keeps the pick and closes, as a click away does.
  if (event.key_code() == ui::VKEY_RETURN) {
    GetWidget()->Close();
    return true;
  }

  int hue_steps = 0;
  int intensity_steps = 0;
  switch (event.key_code()) {
    case ui::VKEY_LEFT:
      hue_steps = base::i18n::IsRTL() ? 1 : -1;
      break;
    case ui::VKEY_RIGHT:
      hue_steps = base::i18n::IsRTL() ? -1 : 1;
      break;
    case ui::VKEY_UP:
      intensity_steps = 1;
      break;
    case ui::VKEY_DOWN:
      intensity_steps = -1;
      break;
    default:
      return false;
  }
  // Without a pick, the keys move from the middle of the grid.
  const SpaceColor from = color_.value_or(GetColorAtFraction(0.5f, 0.5f));
  SpaceColor to{from.hue + hue_steps * kHueStep, from.intensity};
  if (IsNeutral(from)) {
    // Up from the gray row reaches the most muted color.
    to.intensity = intensity_steps > 0 ? 0.0f : kNeutralIntensity;
  } else if (intensity_steps < 0 && from.intensity <= 0.0f) {
    // Down from the most muted color reaches the gray row.
    to.intensity = kNeutralIntensity;
  } else {
    to.intensity = std::clamp(from.intensity + intensity_steps * kIntensityStep,
                              0.0f, 1.0f);
  }
  Pick(to, /*slide=*/true, /*notify=*/true);
  return true;
}

void SpaceColorGrid::AnimationProgressed(const gfx::Animation* animation) {
  SchedulePaint();
}

// static
gfx::RectF SpaceColorGrid::GetTrack() {
  return gfx::RectF(kHandleDiameter / 2, kHandleDiameter / 2,
                    (kColumns - 1) * kDotSpacing, (kRows - 1) * kDotSpacing);
}

// static
SpaceColor SpaceColorGrid::GetColorAt(const gfx::PointF& point) {
  const gfx::RectF track = GetTrack();
  float across =
      std::clamp((point.x() - track.x()) / track.width(), 0.0f, 1.0f);
  if (base::i18n::IsRTL()) {
    across = 1.0f - across;
  }
  const float down =
      std::clamp((point.y() - track.y()) / track.height(), 0.0f, 1.0f);
  return GetColorAtFraction(across, down);
}

// static
gfx::PointF SpaceColorGrid::GetPointOfColor(const SpaceColor& color) {
  const gfx::RectF track = GetTrack();
  float hue = std::fmod(color.hue - kFirstHue, 360.0f);
  if (hue < 0) {
    hue += 360.0f;
  }
  float across = std::min(hue / kHueSpan, 1.0f);
  if (base::i18n::IsRTL()) {
    across = 1.0f - across;
  }
  const float row =
      IsNeutral(color)
          ? kRows - 1
          : (1.0f - std::clamp(color.intensity, 0.0f, 1.0f)) * (kColorRows - 1);
  return gfx::PointF(track.x() + across * track.width(),
                     track.y() + row / (kRows - 1) * track.height());
}

void SpaceColorGrid::Pick(const SpaceColor& color, bool slide, bool notify) {
  // The handle appears in place the first time.
  handle_start_ = color_ ? GetHandleCenter() : GetPointOfColor(color);
  color_ = color;
  if (slide && gfx::Animation::ShouldRenderRichAnimation()) {
    handle_animation_.Reset(0);
    handle_animation_.Show();
  } else {
    handle_animation_.Reset(1);
  }
  SchedulePaint();
  if (notify) {
    picked_callback_.Run(IsNeutral(color) ? std::nullopt
                                          : std::optional<SpaceColor>(color));
  }
}

gfx::PointF SpaceColorGrid::GetHandleCenter() const {
  const gfx::PointF target = GetPointOfColor(*color_);
  const double progress = handle_animation_.GetCurrentValue();
  return gfx::PointF(
      gfx::Tween::FloatValueBetween(progress, handle_start_.x(), target.x()),
      gfx::Tween::FloatValueBetween(progress, handle_start_.y(), target.y()));
}

BEGIN_METADATA(SpaceColorGrid)
END_METADATA
