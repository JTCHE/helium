// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/hue_slider.h"

#include <algorithm>
#include <cmath>
#include <utility>

#include "base/check_op.h"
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

constexpr int kPreferredWidth = 200;
constexpr int kTrackHeight = 8;
// The thumb travels between the centers of the first and the last swatch
// above it, so that on a stop it sits right under the swatch of the stop.
constexpr int kSwatchDiameter = 24;
// The thumb is a disc of the picked hue in a ring, smaller than a swatch so
// that it reads as a handle rather than a choice.
constexpr int kThumbDiameter = 18;
// As thick as the ring around a picked swatch.
constexpr float kThumbRingWidth = 2;
// Near a stop, the slider picks the hue of the stop, so that a drag can land
// on a swatch.
constexpr float kSnapFraction = 0.2f;

}  // namespace

HueSlider::HueSlider(views::SliderListener* listener,
                     std::vector<std::optional<float>> stops)
    : views::Slider(listener), stops_(std::move(stops)) {
  CHECK_GE(stops_.size(), 2u);
  // The base slider keeps the center of its small thumb inside its contents,
  // so the contents are inset until the edge of this thumb meets the edge of
  // the track.
  SetBorder(views::CreateEmptyBorder(
      gfx::Insets::VH(0, kSwatchDiameter / 2 - kThumbRadius)));
  SetFlipCanvasOnPaintForRTLUI(true);
  views::FocusRing::Install(this);
  views::InstallPillHighlightPathGenerator(this);
}

HueSlider::~HueSlider() = default;

std::optional<float> HueSlider::GetHue() const {
  const float position = GetValue() * (stops_.size() - 1);
  const size_t index =
      std::min(static_cast<size_t>(position), stops_.size() - 2);
  const float fraction = position - index;
  const std::optional<float>& start = stops_[index];
  const std::optional<float>& end = stops_[index + 1];
  if (!start || !end) {
    // Each half of the way belongs to the nearer stop.
    return fraction < 0.5f ? start : end;
  }
  if (fraction < kSnapFraction) {
    return start;
  }
  if (fraction > 1 - kSnapFraction) {
    return end;
  }
  return *start + fraction * (*end - *start);
}

void HueSlider::SetHue(std::optional<float> hue) {
  size_t nearest = 0;
  for (size_t i = 0; i < stops_.size(); ++i) {
    const std::optional<float>& stop = stops_[i];
    if (stop == hue) {
      SetValue(GetStopValue(i));
      return;
    }
    if (!hue || !stop) {
      continue;
    }
    if (i + 1 < stops_.size() && stops_[i + 1] && *stop < *hue &&
        *hue < *stops_[i + 1]) {
      const float fraction = (*hue - *stop) / (*stops_[i + 1] - *stop);
      SetValue(GetStopValue(i) + fraction * GetStopValue(1));
      return;
    }
    if (!stops_[nearest] ||
        std::abs(*stop - *hue) < std::abs(*stops_[nearest] - *hue)) {
      nearest = i;
    }
  }
  SetValue(GetStopValue(nearest));
}

float HueSlider::GetStopValue(size_t index) const {
  return static_cast<float>(index) / (stops_.size() - 1);
}

gfx::Size HueSlider::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  return gfx::Size(kPreferredWidth, kThumbDiameter);
}

void HueSlider::OnPaint(gfx::Canvas* canvas) {
  const ui::ColorProvider* const color_provider = GetColorProvider();
  const gfx::RectF bounds(GetLocalBounds());
  const float center_y = bounds.CenterPoint().y();

  // The thumb moves as the base slider maps the pointer to its value, and the
  // stops of the track sit where the thumb picks them.
  const gfx::Rect content = GetContentsBounds();
  const float travel_left = content.x() + kThumbRadius;
  const float travel_width = content.width() - kThumbRadius * 2;

  // A stop without a hue is a band of grey, which ends sharply halfway to
  // its neighbors, where the slider starts to pick their hues.
  const SkColor no_hue_color =
      color_provider->GetColor(ui::kColorSysOnSurfaceSubtle);
  const float half_step = GetStopValue(1) / 2;
  std::vector<SkColor4f> colors;
  std::vector<SkScalar> positions;
  for (size_t i = 0; i < stops_.size(); ++i) {
    const std::optional<float>& stop = stops_[i];
    const float value = GetStopValue(i);
    if (stop) {
      colors.push_back(SkColor4f::FromColor(SpaceTheme::GetColor(*stop)));
      positions.push_back(value);
      continue;
    }
    if (i > 0 && stops_[i - 1]) {
      colors.push_back(
          SkColor4f::FromColor(SpaceTheme::GetColor(*stops_[i - 1])));
      positions.push_back(value - half_step);
    }
    colors.push_back(SkColor4f::FromColor(no_hue_color));
    positions.push_back(std::max(value - half_step, 0.f));
    colors.push_back(SkColor4f::FromColor(no_hue_color));
    positions.push_back(std::min(value + half_step, 1.f));
    if (i + 1 < stops_.size() && stops_[i + 1]) {
      colors.push_back(
          SkColor4f::FromColor(SpaceTheme::GetColor(*stops_[i + 1])));
      positions.push_back(value + half_step);
    }
  }
  const SkPoint points[] = {SkPoint::Make(travel_left, 0),
                            SkPoint::Make(travel_left + travel_width, 0)};
  cc::PaintFlags track_flags;
  track_flags.setAntiAlias(true);
  track_flags.setShader(cc::PaintShader::MakeLinearGradient(
      points, colors.data(), positions.data(), colors.size(),
      SkTileMode::kClamp));
  // The track ends under the edge of the thumb at either end, so that the
  // thumb covers its ends.
  canvas->DrawRoundRect(gfx::RectF(travel_left - kThumbDiameter / 2.f,
                                   center_y - kTrackHeight / 2.f,
                                   travel_width + kThumbDiameter, kTrackHeight),
                        kTrackHeight / 2.f, track_flags);

  const gfx::PointF thumb_center(
      travel_left + GetAnimatingValue() * travel_width, center_y);
  // The ring is the color of the ring around a picked swatch.
  const gfx::ShadowValues shadows = {
      gfx::ShadowValue(gfx::Vector2d(0, 1), 3, SkColorSetA(SK_ColorBLACK, 64))};
  cc::PaintFlags ring_flags;
  ring_flags.setAntiAlias(true);
  ring_flags.setColor(color_provider->GetColor(ui::kColorSysOnSurface));
  ring_flags.setLooper(gfx::CreateShadowDrawLooper(shadows));
  canvas->DrawCircle(thumb_center, kThumbDiameter / 2.f, ring_flags);

  // The thumb is filled with the color under it.
  const std::optional<float> hue = GetHue();
  cc::PaintFlags hue_flags;
  hue_flags.setAntiAlias(true);
  hue_flags.setColor(hue ? SpaceTheme::GetColor(*hue) : no_hue_color);
  canvas->DrawCircle(thumb_center, kThumbDiameter / 2.f - kThumbRingWidth,
                     hue_flags);
}

BEGIN_METADATA(HueSlider)
END_METADATA
