// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_theme_dial.h"

#include <memory>
#include <utility>

#include "base/functional/bind.h"
#include "cc/paint/paint_canvas.h"
#include "cc/paint/paint_flags.h"
#include "cc/paint/paint_shader.h"
#include "chrome/browser/ui/spaces/space_color_math.h"
#include "chrome/browser/ui/spaces/space_wash.h"
#include "chrome/browser/ui/views/tabs/vertical/space_knob.h"
#include "chrome/browser/ui/views/tabs/vertical/space_shadow.h"
#include "chrome/browser/ui/views/tabs/vertical/space_swatch.h"
#include "chrome/browser/ui/views/tabs/vertical/space_swatch_row.h"
#include "third_party/skia/include/core/SkRRect.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/events/event.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/skia_conversions.h"
#include "ui/views/widget/widget.h"

namespace {

constexpr int kSwatchCount = static_cast<int>(kSpaceColorThemes.size());
// From the edge of the card to the dots.
constexpr int kCardHorizontalPadding = 14;
constexpr int kCardVerticalPadding = 12;
constexpr gfx::Size kCardSize(
    kCardHorizontalPadding * 2 + kSwatchCount * SpaceSwatch::kSize -
        SpaceSwatch::kDotSpacing,
    kCardVerticalPadding * 2 + SpaceSwatch::kDotSize);
constexpr int kSpacing = 10;
constexpr float kRadius = 16.0f;

constexpr float kHairline = 0.5f;
// Dia's is 92% opaque, which lets the text of the sidebar through.
constexpr SkColor kCardColor = SK_ColorWHITE;
constexpr SkColor kCardHairlineColor = SkColorSetA(SK_ColorBLACK, 0x1F);
constexpr SpaceShadow kCardShadow = {
    .vertical_offset = 12,
    .blur = 32,
    .color = SkColorSetA(SK_ColorBLACK, 0x29)};

// Dia puts the wash on 45% of a light gray, over what is blurred behind. The
// panel has no blur, so white stands for what is behind.
constexpr SkColor kPanelColor = SkColorSetRGB(0xFB, 0xFB, 0xFB);
constexpr SkColor kPanelHairlineColor = SkColorSetA(SK_ColorBLACK, 0x1A);
constexpr SkColor kPanelInnerHairlineColor = SkColorSetA(SK_ColorWHITE, 0x8C);

gfx::Rect GetCardBounds() {
  const gfx::Insets margins = SpaceThemeDial::GetShadowMargins();
  return gfx::Rect(gfx::Point(margins.left(), margins.top()), kCardSize);
}

gfx::Rect GetPanelBounds() {
  const gfx::Rect card = GetCardBounds();
  return gfx::Rect(card.x() + (card.width() - SpaceKnob::kSize) / 2,
                   card.bottom() + kSpacing, SpaceKnob::kSize,
                   SpaceKnob::kSize);
}

SkRRect ToRoundRect(const gfx::Rect& bounds) {
  return SkRRect::MakeRectXY(gfx::RectToSkRect(bounds), kRadius, kRadius);
}

// Paints a hairline just outside `shape`, or just inside it.
void PaintHairline(gfx::Canvas* canvas,
                   SkRRect shape,
                   SkColor color,
                   bool outside) {
  const float outset = outside ? kHairline / 2 : -kHairline / 2;
  shape.outset(outset, outset);
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setStyle(cc::PaintFlags::kStroke_Style);
  flags.setStrokeWidth(kHairline);
  flags.setColor(color);
  canvas->sk_canvas()->drawRRect(shape, flags);
}

void PaintCard(gfx::Canvas* canvas) {
  const SkRRect card = ToRoundRect(GetCardBounds());
  PaintSpaceShadow(canvas, card, kCardShadow);
  PaintHairline(canvas, card, kCardHairlineColor, /*outside=*/true);
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setColor(kCardColor);
  canvas->sk_canvas()->drawRRect(card, flags);
}

void PaintPanel(gfx::Canvas* canvas, const SpaceColor& color) {
  const gfx::Rect bounds = GetPanelBounds();
  const SkRRect panel = ToRoundRect(bounds);
  const SpacePanelGlow glow = GetSpacePanelGlow(color);
  PaintSpaceShadow(canvas, panel,
                   {.vertical_offset = static_cast<float>(glow.vertical_offset),
                    .blur = static_cast<float>(glow.blur),
                    .color = glow.color});
  PaintHairline(canvas, panel, kPanelHairlineColor, /*outside=*/true);

  const SpaceWash wash = GetSpaceWash(color, kPanelColor);
  const SkPoint gradient_ends[] = {{0, static_cast<float>(bounds.y())},
                                   {0, static_cast<float>(bounds.bottom())}};
  const SkColor4f gradient_colors[] = {SkColor4f::FromColor(wash.top),
                                       SkColor4f::FromColor(wash.bottom)};
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setDither(true);
  flags.setShader(cc::PaintShader::MakeLinearGradient(
      gradient_ends, gradient_colors, /*pos=*/nullptr,
      std::size(gradient_colors), SkTileMode::kClamp));
  canvas->sk_canvas()->drawRRect(panel, flags);
  PaintHairline(canvas, panel, kPanelInnerHairlineColor, /*outside=*/false);
}

}  // namespace

SpaceThemeDial::SpaceThemeDial(std::optional<SpaceColor> color,
                               PickedCallback picked_callback)
    : picked_callback_(std::move(picked_callback)),
      color_(color.value_or(SpaceColor())) {
  swatches_ = AddChildView(std::make_unique<SpaceSwatchRow>(base::BindRepeating(
      &SpaceThemeDial::OnThemePicked, base::Unretained(this))));
  knob_ = AddChildView(std::make_unique<SpaceKnob>(base::BindRepeating(
      &SpaceThemeDial::OnLevelPicked, base::Unretained(this))));
  swatches_->SetTheme(color_.theme, /*animate=*/false);
  knob_->SetColor(color_);
}

SpaceThemeDial::~SpaceThemeDial() = default;

// static
gfx::Insets SpaceThemeDial::GetShadowMargins() {
  // The shadow of the card reaches as far as its blur, 12 lower; the glow of
  // the panel up to 66, at the last level.
  return gfx::Insets::TLBR(20, 32, 66, 32);
}

gfx::Size SpaceThemeDial::CalculatePreferredSize(
    const views::SizeBounds& available_size) const {
  const gfx::Insets margins = GetShadowMargins();
  return gfx::Size(GetCardBounds().right() + margins.right(),
                   GetPanelBounds().bottom() + margins.bottom());
}

void SpaceThemeDial::Layout(PassKey) {
  // The views of the swatches are larger than the dots.
  constexpr int kSwatchMargin = SpaceSwatch::kDotSpacing / 2;
  gfx::Rect swatch_bounds = GetCardBounds();
  swatch_bounds.Inset(
      gfx::Insets::VH(kCardVerticalPadding - kSwatchMargin,
                      kCardHorizontalPadding - kSwatchMargin));
  swatches_->SetBoundsRect(swatch_bounds);
  knob_->SetBoundsRect(GetPanelBounds());
}

void SpaceThemeDial::OnPaint(gfx::Canvas* canvas) {
  views::View::OnPaint(canvas);
  PaintCard(canvas);
  // Its shadow falls on the card.
  PaintPanel(canvas, color_);
}

bool SpaceThemeDial::OnMousePressed(const ui::MouseEvent& event) {
  // The knob covers the panel.
  if (!GetCardBounds().Contains(event.location())) {
    GetWidget()->Close();
  }
  return true;
}

void SpaceThemeDial::OnThemePicked(SpaceColorTheme theme) {
  Pick({theme, color_.level});
}

void SpaceThemeDial::OnLevelPicked(int level) {
  Pick({color_.theme, level});
}

void SpaceThemeDial::Pick(const SpaceColor& color) {
  if (color == color_) {
    return;
  }
  color_ = color;
  swatches_->SetTheme(color.theme, /*animate=*/true);
  knob_->SetColor(color);
  SchedulePaint();
  picked_callback_.Run(color.theme == SpaceColorTheme::kNeutral
                           ? std::nullopt
                           : std::optional<SpaceColor>(color));
}

BEGIN_METADATA(SpaceThemeDial)
END_METADATA
