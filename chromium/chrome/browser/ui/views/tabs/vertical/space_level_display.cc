// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_level_display.h"

#include <array>
#include <cstdint>

#include "base/numerics/safe_conversions.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/ui/views/tabs/vertical/space_shadow.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/color_utils.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/gfx/geometry/transform.h"
#include "ui/gfx/scoped_canvas.h"

namespace {

constexpr SkColor kScreenColor = SkColorSetRGB(0xD9, 0xDB, 0xCC);
constexpr SkColor kLitScreenColor = SkColorSetRGB(0xB8, 0xE3, 0xFF);
constexpr SkColor kScreenBorderColor = SkColorSetA(SK_ColorBLACK, 0x1F);
constexpr SkColor kSegmentOffColor = SkColorSetA(SK_ColorBLACK, 0x12);
constexpr SkColor kSegmentOnColor = SkColorSetRGB(0x14, 0x14, 0x10);

constexpr gfx::RectF kScreenBounds(0.25f, 0.25f, 34.5f, 19.5f);
constexpr float kScreenRadius = 5.75f;
constexpr float kScreenBorderWidth = 0.5f;
constexpr float kGlowDeviation = 5.0f;
constexpr double kGlowOpacity = 0.9;

constexpr float kDigitsLeft = 11.2f;
constexpr float kDigitsTop = 4.0f;
constexpr double kDigitsSkew = -6.8;
constexpr float kDigitSpacing = 8.0f;
constexpr float kSegmentRadius = 0.5f;

// The top, the two on the right, the bottom, the two on the left from the
// bottom up, the middle.
constexpr std::array<gfx::RectF, 7> kSegments = {{
    {0.9f, 0, 4.2f, 1.6f},
    {4.4f, 0.9f, 1.6f, 4.2f},
    {4.4f, 6.9f, 1.6f, 4.2f},
    {0.9f, 10.4f, 4.2f, 1.6f},
    {0, 6.9f, 1.6f, 4.2f},
    {0, 0.9f, 1.6f, 4.2f},
    {0.9f, 5.2f, 4.2f, 1.6f},
}};

// The segments of each digit: the lowest bit is the first segment.
constexpr std::array<uint8_t, 10> kDigitSegments = {
    0b0111111, 0b0000110, 0b1011011, 0b1001111, 0b1100110,
    0b1101101, 0b1111101, 0b0000111, 0b1111111, 0b1101111};
constexpr uint8_t kBlankSegments = 0;

void PaintDigit(gfx::Canvas* canvas, uint8_t segments_on) {
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  for (size_t i = 0; i < kSegments.size(); ++i) {
    const bool is_on = (segments_on >> i) & 1;
    flags.setColor(is_on ? kSegmentOnColor : kSegmentOffColor);
    canvas->DrawRoundRect(kSegments[i], kSegmentRadius, flags);
  }
}

void PaintScreen(gfx::Canvas* canvas, double lit) {
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setColor(color_utils::AlphaBlend(kLitScreenColor, kScreenColor,
                                         static_cast<float>(lit)));
  if (lit > 0) {
    AddSpaceGlow(flags, kGlowDeviation,
                 SkColorSetA(kLitScreenColor,
                             base::ClampRound<uint8_t>(255 * kGlowOpacity *
                                                       lit)));
  }
  canvas->DrawRoundRect(kScreenBounds, kScreenRadius, flags);

  cc::PaintFlags border_flags;
  border_flags.setAntiAlias(true);
  border_flags.setStyle(cc::PaintFlags::kStroke_Style);
  border_flags.setStrokeWidth(kScreenBorderWidth);
  border_flags.setColor(kScreenBorderColor);
  canvas->DrawRoundRect(kScreenBounds, kScreenRadius, border_flags);
}

}  // namespace

void PaintSpaceLevelDisplay(gfx::Canvas* canvas, int level, double lit) {
  PaintScreen(canvas, lit);

  gfx::ScopedCanvas scoped_canvas(canvas);
  gfx::Transform digits;
  digits.Translate(kDigitsLeft, kDigitsTop);
  digits.SkewX(kDigitsSkew);
  canvas->Transform(digits);
  PaintDigit(canvas,
             level >= 10 ? kDigitSegments[level / 10] : kBlankSegments);
  gfx::Transform next_digit;
  next_digit.Translate(kDigitSpacing, 0);
  canvas->Transform(next_digit);
  PaintDigit(canvas, kDigitSegments[level % 10]);
}
