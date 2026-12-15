// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_theme_bubble.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "base/functional/bind.h"
#include "base/time/time.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/profiles/profile.h"
#include "chrome/browser/sessions/session_service.h"
#include "chrome/browser/sessions/session_service_factory.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/tabs/vertical/hue_slider.h"
#include "chrome/grit/generated_resources.h"
#include "components/strings/grit/components_strings.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/animation/ink_drop.h"
#include "ui/views/animation/ink_drop_host.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/layout/box_layout_view.h"
#include "ui/views/view_class_properties.h"
#include "ui/views/widget/widget.h"

namespace {

// The swatches and the slider are one choice, so they sit close.
constexpr int kSpacing = 6;

constexpr base::TimeDelta kApplyDelay = base::Milliseconds(60);

struct Swatch {
  std::optional<float> hue;
  int name_id;
};

// The swatches run in the order of the hue slider, after the swatch without a
// color.
constexpr Swatch kSwatches[] = {
    {std::nullopt, IDS_SPACE_COLOR_DEFAULT}, {0, IDS_TAB_GROUP_COLOR_RED},
    {25, IDS_TAB_GROUP_COLOR_ORANGE},        {50, IDS_TAB_GROUP_COLOR_YELLOW},
    {135, IDS_TAB_GROUP_COLOR_GREEN},        {185, IDS_TAB_GROUP_COLOR_CYAN},
    {215, IDS_TAB_GROUP_COLOR_BLUE},         {270, IDS_TAB_GROUP_COLOR_PURPLE},
    {320, IDS_TAB_GROUP_COLOR_PINK},
};

}  // namespace

// A disc of one hue, or, for no hue, an empty disc crossed by a line. A ring
// outside it marks the hue of the space, and shows faintly on hover.
class SpaceColorSwatch : public views::Button {
  METADATA_HEADER(SpaceColorSwatch, views::Button)

 public:
  static constexpr int kSwatchDiameter = 24;
  static constexpr int kRingGap = 2;
  static constexpr int kRingWidth = 2;
  // The ring hangs into the space around the row.
  static constexpr int kRingOutset = kRingGap + kRingWidth;
  static constexpr int kDiameter = kSwatchDiameter + 2 * kRingOutset;

  SpaceColorSwatch(PressedCallback callback, const Swatch& swatch)
      : views::Button(std::move(callback)), hue_(swatch.hue) {
    views::FocusRing::Install(this);
    // The ring shows the hover, which a tint would hide.
    views::InkDrop::Get(this)->SetMode(views::InkDropHost::InkDropMode::OFF);
    SetPreferredSize(gfx::Size(kDiameter, kDiameter));
    views::InstallCircleHighlightPathGenerator(this);
    // The row is one stop for Tab, and the arrow keys move along it.
    SetGroup(kGroup);
    const std::u16string name = l10n_util::GetStringUTF16(swatch.name_id);
    SetTooltipText(name);
    GetViewAccessibility().SetName(name);
  }

  std::optional<float> hue() const { return hue_; }

  // views::View:
  bool IsGroupFocusTraversable() const override { return false; }
  // Tab lands on the picked swatch.
  views::View* GetSelectedViewForGroup(int group) override {
    for (views::View* const sibling : parent()->children()) {
      if (static_cast<SpaceColorSwatch*>(sibling)->selected_) {
        return sibling;
      }
    }
    return views::Button::GetSelectedViewForGroup(group);
  }

  void SetSelected(bool selected) {
    if (selected_ != selected) {
      selected_ = selected;
      SchedulePaint();
    }
  }

 private:
  // views::Button:
  void PaintButtonContents(gfx::Canvas* canvas) override {
    const ui::ColorProvider* const color_provider = GetColorProvider();
    const SkColor ring_color = color_provider->GetColor(ui::kColorSysOnSurface);
    const gfx::PointF center = gfx::RectF(GetLocalBounds()).CenterPoint();
    const bool hovered =
        GetState() == STATE_HOVERED || GetState() == STATE_PRESSED;
    if (selected_ || hovered) {
      cc::PaintFlags ring_flags;
      ring_flags.setAntiAlias(true);
      ring_flags.setStyle(cc::PaintFlags::kStroke_Style);
      ring_flags.setStrokeWidth(kRingWidth);
      ring_flags.setColor(selected_ ? ring_color
                                    : SkColorSetA(ring_color, kHoverAlpha));
      canvas->DrawCircle(center, kDiameter / 2.f - kRingWidth / 2.f,
                         ring_flags);
    }

    const float radius = kSwatchDiameter / 2.f;
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    if (hue_) {
      flags.setColor(SpaceTheme::GetColor(*hue_));
      canvas->DrawCircle(center, radius, flags);
      return;
    }
    // An empty disc: an outline crossed by a line. Once picked, the ring
    // around it takes the place of the outline.
    flags.setStyle(cc::PaintFlags::kStroke_Style);
    flags.setStrokeWidth(kOutlineWidth);
    flags.setStrokeCap(cc::PaintFlags::kRound_Cap);
    const SkColor line_color =
        color_provider->GetColor(ui::kColorSysOnSurfaceSubtle);
    if (!selected_) {
      // The outline is fainter than the ring of a picked swatch.
      flags.setColor(SkColorSetA(line_color, kOutlineAlpha));
      canvas->DrawCircle(center, radius - kOutlineWidth / 2, flags);
    }
    flags.setColor(line_color);
    // The line runs across the disc at 45 degrees, short of its edge, or of
    // the ring that takes its place.
    const float reach =
        (selected_ ? kDiameter / 2.f - kRingWidth : radius) * 0.5f;
    canvas->DrawLine(center + gfx::Vector2dF(-reach, reach),
                     center + gfx::Vector2dF(reach, -reach), flags);
  }

  static constexpr int kGroup = 1;
  static constexpr SkAlpha kHoverAlpha = 0x60;
  static constexpr float kOutlineWidth = 1.5f;
  static constexpr SkAlpha kOutlineAlpha = 0x66;

  const std::optional<float> hue_;
  bool selected_ = false;
};

BEGIN_METADATA(SpaceColorSwatch)
END_METADATA

SpaceThemeBubble::SpaceThemeBubble(views::View* anchor_view,
                                   BrowserWindowInterface* space)
    : views::BubbleDialogDelegate(anchor_view, views::BubbleBorder::LEFT_TOP),
      space_(space->GetWeakPtr()),
      hue_(SpaceTheme::From(space)->hue()),
      original_hue_(hue_) {
  SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
  SetShowCloseButton(false);
  SetTitle(IDS_SPACE_COLOR_TITLE);

  // The swatches, not their rings, line up with the title and the slider, so
  // the contents give the rings room inside the margins of the bubble.
  constexpr int kRingOutset = SpaceColorSwatch::kRingOutset;
  set_margins(margins() - gfx::Insets::VH(0, kRingOutset));
  auto contents = std::make_unique<views::BoxLayoutView>();
  contents->SetOrientation(views::BoxLayout::Orientation::kVertical);
  contents->SetInsideBorderInsets(gfx::Insets::VH(0, kRingOutset));
  contents->SetBetweenChildSpacing(kSpacing);

  auto* const swatches =
      contents->AddChildView(std::make_unique<views::BoxLayoutView>());
  swatches->SetProperty(views::kMarginsKey,
                        gfx::Insets::TLBR(-kRingOutset, -kRingOutset,
                                          -kRingOutset, -kRingOutset));
  // The slider runs through the swatches, each under its own.
  std::vector<std::optional<float>> stops;
  for (const Swatch& swatch : kSwatches) {
    stops.push_back(swatch.hue);
    swatches_.push_back(
        swatches->AddChildView(std::make_unique<SpaceColorSwatch>(
            base::BindRepeating(&SpaceThemeBubble::OnSwatchPressed,
                                base::Unretained(this), swatch.hue),
            swatch)));
  }
  UpdateSwatches();

  hue_slider_ = contents->AddChildView(
      std::make_unique<HueSlider>(this, std::move(stops)));
  hue_slider_->SetHue(hue_);
  hue_slider_->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_COLOR_CUSTOM));

  SetContentsView(std::move(contents));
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
    hue_ = original_hue_;
    Apply();
  }
  std::move(close_callback_).Run();
}

void SpaceThemeBubble::WindowClosing() {
  hue_slider_ = nullptr;
  swatches_.clear();
  // The last change reaches the window even if the bubble closes before the
  // change was due.
  if (apply_timer_.IsRunning()) {
    apply_timer_.Stop();
    Apply();
  }
}

void SpaceThemeBubble::SliderValueChanged(views::Slider* sender,
                                          float value,
                                          float old_value,
                                          views::SliderChangeReason reason) {
  if (reason != views::SliderChangeReason::kByUser) {
    return;
  }
  hue_ = hue_slider_->GetHue();
  UpdateSwatches();
  ScheduleApply();
}

void SpaceThemeBubble::OnSwatchPressed(std::optional<float> hue) {
  hue_ = hue;
  if (hue_slider_) {
    hue_slider_->SetHue(hue_);
  }
  UpdateSwatches();
  ScheduleApply();
}

void SpaceThemeBubble::UpdateSwatches() {
  for (SpaceColorSwatch* swatch : swatches_) {
    swatch->SetSelected(swatch->hue() == hue_);
  }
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

  SpaceTheme::From(space_.get())->SetHue(hue_);
  SaveToSession();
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
