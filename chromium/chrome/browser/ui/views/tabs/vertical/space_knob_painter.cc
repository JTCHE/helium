// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_knob_painter.h"

#include <cmath>
#include <utility>

#include "base/numerics/angle_conversions.h"
#include "base/numerics/safe_conversions.h"
#include "cc/paint/paint_canvas.h"
#include "cc/paint/paint_flags.h"
#include "cc/paint/paint_shader.h"
#include "cc/paint/path_effect.h"
#include "chrome/browser/ui/views/tabs/vertical/space_shadow.h"
#include "third_party/skia/include/core/SkPath.h"
#include "third_party/skia/include/core/SkPathBuilder.h"
#include "third_party/skia/include/core/SkRRect.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/color_utils.h"
#include "ui/gfx/geometry/point_f.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/gfx/geometry/skia_conversions.h"
#include "ui/gfx/geometry/transform.h"
#include "ui/gfx/scoped_canvas.h"

namespace {

constexpr SkColor kTickColor = SkColorSetRGB(0xDB, 0xDB, 0xDB);
constexpr float kTickRadius = 58.0f;
constexpr float kTickHalfLength = 2.5f;
// The tick of the default level, at the top.
constexpr float kDefaultTickHalfLength = 4.5f;
constexpr float kTickWidth = 2.0f;
constexpr float kLitTickWidth = 2.5f;
constexpr float kTickGlowDeviation = 2.0f;
constexpr double kTickGlowOpacity = 0.55;

// The last tick is a star.
constexpr float kStarCenterRadius = 61.0f;
constexpr float kStarOuterRadius = 4.5f;
constexpr float kStarInnerRadius = 1.9f;
constexpr int kStarCorners = 10;
constexpr double kStarCornerDegrees = 36.0;

constexpr SkColor kBodyTopColor = SK_ColorWHITE;
constexpr SkColor kBodyBottomColor = SkColorSetRGB(0xE6, 0xE6, 0xE6);
constexpr double kDeepShadowOpacity = 0.22;
constexpr double kBodyGlowOpacity = 0.9;

constexpr float kRidgeRadius = 38.5f;
constexpr float kRidgeWidth = 4.0f;
constexpr float kRidgeDashes[] = {1.0f, 2.36f};
constexpr double kLightRidgeTurn = 1.6;
constexpr SkColor kRidgeColor = SkColorSetA(SK_ColorBLACK, 0x14);
constexpr SkColor kLightRidgeColor = SkColorSetA(SK_ColorWHITE, 0xCC);

constexpr float kIndicatorDistance = 24.5f;
constexpr float kIndicatorRadius = 4.5f;

SkColor WithOpacity(SkColor color, double opacity) {
  return SkColorSetA(color, base::ClampRound<uint8_t>(255 * opacity));
}

// The point at `radius` from the center, `degrees` clockwise from the top.
gfx::PointF GetPointAt(double radius, double degrees) {
  const double radians = base::DegToRad(degrees);
  return gfx::PointF(radius * std::sin(radians), -radius * std::cos(radians));
}

double GetTickDegrees(int level) {
  return (level - SpaceColor::kDefaultLevel) * kSpaceKnobDegreesPerLevel;
}

cc::PaintFlags GetTickFlags(const SpaceKnobLook& look,
                            const SpaceKnobLook::Tick& tick) {
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setColor(WithOpacity(
      color_utils::AlphaBlend(look.theme_color, kTickColor,
                              static_cast<float>(tick.lit)),
      tick.opacity));
  if (tick.lit > 0) {
    AddSpaceGlow(flags, kTickGlowDeviation,
                 WithOpacity(look.theme_color,
                             kTickGlowOpacity * tick.lit * tick.opacity));
  }
  return flags;
}

void PaintLineTick(gfx::Canvas* canvas,
                   int level,
                   const SpaceKnobLook& look) {
  const SpaceKnobLook::Tick& tick = look.ticks[level];
  const float half_length = level == SpaceColor::kDefaultLevel
                                ? kDefaultTickHalfLength
                                : kTickHalfLength;
  const double degrees = GetTickDegrees(level);
  cc::PaintFlags flags = GetTickFlags(look, tick);
  flags.setStyle(cc::PaintFlags::kStroke_Style);
  flags.setStrokeCap(cc::PaintFlags::kRound_Cap);
  flags.setStrokeWidth(std::lerp(kTickWidth, kLitTickWidth, tick.lit));
  canvas->DrawLine(GetPointAt(kTickRadius - half_length, degrees),
                   GetPointAt(kTickRadius + half_length, degrees), flags);
}

void PaintStarTick(gfx::Canvas* canvas, const SpaceKnobLook& look) {
  const SpaceKnobLook::Tick& tick = look.ticks[SpaceColor::kMaximumLevel];
  const gfx::PointF center = GetPointAt(
      kStarCenterRadius, GetTickDegrees(SpaceColor::kMaximumLevel));
  SkPathBuilder star;
  for (int i = 0; i < kStarCorners; ++i) {
    const float radius = i % 2 ? kStarInnerRadius : kStarOuterRadius;
    const gfx::PointF corner =
        center + GetPointAt(radius, i * kStarCornerDegrees).OffsetFromOrigin();
    if (i == 0) {
      star.moveTo(gfx::PointFToSkPoint(corner));
    } else {
      star.lineTo(gfx::PointFToSkPoint(corner));
    }
  }
  star.close();
  const SkPath path = star.detach();
  cc::PaintFlags flags = GetTickFlags(look, tick);
  canvas->DrawPath(path, flags);
  if (tick.lit > 0) {
    // As the other lit ticks, a lit star has a stroke.
    flags.setStyle(cc::PaintFlags::kStroke_Style);
    flags.setStrokeWidth(kLitTickWidth * tick.lit);
    canvas->DrawPath(path, flags);
  }
}

void PaintBodyShadows(gfx::Canvas* canvas,
                      const SkRRect& body,
                      const SpaceKnobLook& look) {
  // The top one comes last.
  if (look.glow > 0) {
    PaintSpaceShadow(
        canvas, body,
        {.vertical_offset = 6,
         .blur = 20,
         .spread = 2,
         .color = WithOpacity(look.theme_color, kBodyGlowOpacity * look.glow)});
  }
  if (look.glow < 1) {
    PaintSpaceShadow(
        canvas, body,
        {.vertical_offset = 10,
         .blur = 16,
         .color = WithOpacity(SK_ColorBLACK,
                              kDeepShadowOpacity * (1 - look.glow))});
  }
  PaintSpaceShadow(canvas, body,
                   {.vertical_offset = 2,
                    .blur = 8,
                    .color = WithOpacity(SK_ColorBLACK, 0.14)});
  PaintSpaceShadow(
      canvas, body,
      {.spread = 1, .color = WithOpacity(SK_ColorBLACK, 0.08)});
}

void PaintRidges(gfx::Canvas* canvas, SkColor color) {
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setStyle(cc::PaintFlags::kStroke_Style);
  flags.setStrokeWidth(kRidgeWidth);
  flags.setColor(color);
  flags.setPathEffect(cc::PathEffect::MakeDash(
      kRidgeDashes, std::size(kRidgeDashes), /*phase=*/0));
  canvas->DrawPath(SkPath::Circle(0, 0, kRidgeRadius), flags);
}

// The part of the body that turns.
void PaintGrip(gfx::Canvas* canvas, const SpaceKnobLook& look) {
  gfx::ScopedCanvas scoped_canvas(canvas);
  canvas->sk_canvas()->rotate(look.turn);
  {
    gfx::ScopedCanvas scoped_ridges(canvas);
    canvas->sk_canvas()->rotate(kLightRidgeTurn);
    PaintRidges(canvas, kLightRidgeColor);
  }
  PaintRidges(canvas, kRidgeColor);

  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setColor(look.indicator_color);
  canvas->DrawCircle(gfx::PointF(0, -kIndicatorDistance), kIndicatorRadius,
                     flags);
}

void PaintBody(gfx::Canvas* canvas, const SpaceKnobLook& look) {
  gfx::ScopedCanvas scoped_canvas(canvas);
  gfx::Transform press;
  press.Scale(look.body_scale);
  canvas->Transform(press);

  const SkRect bounds =
      SkRect::MakeLTRB(-kSpaceKnobBodyRadius, -kSpaceKnobBodyRadius,
                       kSpaceKnobBodyRadius, kSpaceKnobBodyRadius);
  PaintBodyShadows(canvas, SkRRect::MakeOval(bounds), look);

  const SkPoint gradient_ends[] = {{0, -kSpaceKnobBodyRadius},
                                   {0, kSpaceKnobBodyRadius}};
  const SkColor4f gradient_colors[] = {SkColor4f::FromColor(kBodyTopColor),
                                       SkColor4f::FromColor(kBodyBottomColor)};
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setShader(cc::PaintShader::MakeLinearGradient(
      gradient_ends, gradient_colors, /*pos=*/nullptr,
      std::size(gradient_colors), SkTileMode::kClamp));
  canvas->DrawCircle(gfx::PointF(), kSpaceKnobBodyRadius, flags);

  PaintGrip(canvas, look);
}

}  // namespace

void PaintSpaceKnob(gfx::Canvas* canvas,
                    const gfx::PointF& center,
                    const SpaceKnobLook& look) {
  gfx::ScopedCanvas scoped_canvas(canvas);
  gfx::Transform to_center;
  to_center.Translate(center.OffsetFromOrigin());
  canvas->Transform(to_center);

  for (int level = 0; level < SpaceColor::kMaximumLevel; ++level) {
    PaintLineTick(canvas, level, look);
  }
  PaintStarTick(canvas, look);
  PaintBody(canvas, look);
}
