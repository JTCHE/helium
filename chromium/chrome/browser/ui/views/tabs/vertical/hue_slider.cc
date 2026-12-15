// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/hue_slider.h"

#include <array>

#include "cc/paint/paint_flags.h"
#include "cc/paint/paint_shader.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "third_party/skia/include/core/SkColor.h"
#include "third_party/skia/include/core/SkPoint.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/gfx/shadow_value.h"
#include "ui/gfx/skia_paint_util.h"
#include "ui/views/border.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"

namespace {

constexpr float kHueRange = 360;
constexpr int kPreferredWidth = 200;
constexpr int kTrackHeight = 12;
// The thumb is a disc of the picked hue in a white ring.
constexpr int kThumbDiameter = 20;
constexpr float kThumbRingWidth = 3;

// The track runs through the hues at even steps.
constexpr int kStopCount = 7;

}  // namespace

HueSlider::HueSlider(views::SliderListener* listener)
    : views::Slider(listener) {
  // The base slider keeps the center of its small thumb inside its contents,
  // so the contents are inset until the edge of this thumb meets the edge of
  // the track.
  SetBorder(views::CreateEmptyBorder(
      gfx::Insets::VH(0, kThumbDiameter / 2 - kThumbRadius)));
  SetFlipCanvasOnPaintForRTLUI(true);
  views::FocusRing::Install(this);
  views::InstallPillHighlightPathGenerator(this);
}

HueSlider::~HueSlider() = default;

float HueSlider::GetHue() const {
  return GetValue() * kHueRange;
}

void HueSlider::SetHue(float hue) {
  SetValue(hue / kHueRange);
}

void HueSlider::SetShowsHue(bool shows_hue) {
  if (shows_hue_ != shows_hue) {
    shows_hue_ = shows_hue;
    SchedulePaint();
  }
}

gfx::Size HueSlider::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  return gfx::Size(kPreferredWidth, kThumbDiameter);
}

void HueSlider::OnPaint(gfx::Canvas* canvas) {
  const gfx::RectF bounds(GetLocalBounds());
  const float center_y = bounds.CenterPoint().y();

  std::array<SkColor4f, kStopCount> colors;
  std::array<SkScalar, kStopCount> positions;
  for (int i = 0; i < kStopCount; ++i) {
    positions[i] = static_cast<float>(i) / (kStopCount - 1);
    colors[i] =
        SkColor4f::FromColor(SpaceTheme::GetColor(positions[i] * kHueRange));
  }
  const SkPoint points[] = {SkPoint::Make(bounds.x(), 0),
                            SkPoint::Make(bounds.right(), 0)};
  cc::PaintFlags track_flags;
  track_flags.setAntiAlias(true);
  track_flags.setShader(cc::PaintShader::MakeLinearGradient(
      points, colors.data(), positions.data(), kStopCount, SkTileMode::kClamp));
  canvas->DrawRoundRect(gfx::RectF(bounds.x(), center_y - kTrackHeight / 2.f,
                                   bounds.width(), kTrackHeight),
                        kTrackHeight / 2.f, track_flags);

  // The thumb moves as the base slider maps the pointer to its value.
  const gfx::Rect content = GetContentsBounds();
  const gfx::PointF thumb_center(
      content.x() + kThumbRadius +
          GetAnimatingValue() * (content.width() - kThumbRadius * 2),
      center_y);
  const gfx::ShadowValues shadows = {
      gfx::ShadowValue(gfx::Vector2d(0, 1), 3, SkColorSetA(SK_ColorBLACK, 64))};
  // The ring is the color of the ring around a picked swatch.
  cc::PaintFlags ring_flags;
  ring_flags.setAntiAlias(true);
  ring_flags.setColor(GetColorProvider()->GetColor(ui::kColorSysOnSurface));
  ring_flags.setLooper(gfx::CreateShadowDrawLooper(shadows));
  if (!shows_hue_) {
    ring_flags.setStyle(cc::PaintFlags::kStroke_Style);
    ring_flags.setStrokeWidth(kThumbRingWidth);
    canvas->DrawCircle(thumb_center, kThumbDiameter / 2.f - kThumbRingWidth / 2,
                       ring_flags);
    return;
  }
  canvas->DrawCircle(thumb_center, kThumbDiameter / 2.f, ring_flags);

  cc::PaintFlags hue_flags;
  hue_flags.setAntiAlias(true);
  hue_flags.setColor(SpaceTheme::GetColor(GetHue()));
  canvas->DrawCircle(thumb_center, kThumbDiameter / 2.f - kThumbRingWidth,
                     hue_flags);
}

BEGIN_METADATA(HueSlider)
END_METADATA
