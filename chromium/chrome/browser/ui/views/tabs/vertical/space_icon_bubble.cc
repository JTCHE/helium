// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_icon_bubble.h"

#include <memory>
#include <optional>
#include <string>
#include <utility>

#include "base/functional/bind.h"
#include "base/strings/utf_string_conversions.h"
#include "cc/paint/paint_flags.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/tabs/vertical/space_icons.h"
#include "chrome/grit/generated_resources.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/gfx/paint_vector_icon.h"
#include "ui/gfx/vector_icon_types.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/bubble/bubble_frame_view.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/label.h"
#include "ui/views/layout/box_layout_view.h"
#include "ui/views/style/typography.h"
#include "ui/views/style/typography_provider.h"

namespace {

// The bubble keeps the same room on every side.
constexpr int kPadding = 16;
// The title heads the grid, so it sits close to it.
constexpr int kTitleSpacing = 4;
constexpr int kColumns = 5;
constexpr int kCellSize = 32;
constexpr int kCellSpacing = 4;
constexpr int kCellRadius = 8;
constexpr int kIconSize = 16;
constexpr int kDotDiameter = 8;
// The ink of the glyphs of the first column lines up with the title, so the
// cells hang into the padding of the bubble. The ink of a 16 dip glyph starts
// this far into it.
constexpr int kGlyphInkInset = 3;
constexpr int kCellInset = (kCellSize - kIconSize) / 2 + kGlyphInkInset;

// A cell of the grid: an icon, or the dot of a space without one. The icon
// the space has now sits on a fill.
class SpaceIconCell : public views::Button {
  METADATA_HEADER(SpaceIconCell, views::Button)

 public:
  SpaceIconCell(const gfx::VectorIcon* icon,
                std::optional<SpaceColor> color,
                bool selected,
                PressedCallback callback)
      : views::Button(std::move(callback)),
        icon_(icon),
        color_(color),
        selected_(selected) {
    SetPreferredSize(gfx::Size(kCellSize, kCellSize));
    views::FocusRing::Install(this);
    views::InstallRoundRectHighlightPathGenerator(this, gfx::Insets(),
                                                  kCellRadius);
  }

  void PaintButtonContents(gfx::Canvas* canvas) override {
    const ui::ColorProvider* const colors = GetColorProvider();
    cc::PaintFlags flags;
    flags.setAntiAlias(true);
    const bool hovered =
        GetState() == STATE_HOVERED || GetState() == STATE_PRESSED;
    if (selected_ || hovered) {
      flags.setColor(colors->GetColor(selected_ ? ui::kColorSysTonalContainer
                                                : ui::kColorSysStateHoverOnSubtle));
      canvas->DrawRoundRect(GetLocalBounds(), kCellRadius, flags);
    }
    const SkColor foreground = colors->GetColor(
        selected_ ? ui::kColorSysOnTonalContainer : ui::kColorSysOnSurface);
    if (!icon_) {
      // The dot takes the color of the space, as in the header.
      flags.setColor(color_ ? SpaceTheme::GetSeedColor(*color_) : foreground);
      canvas->DrawCircle(gfx::PointF(GetLocalBounds().CenterPoint()),
                         kDotDiameter / 2.0f, flags);
      return;
    }
    const gfx::ImageSkia image =
        gfx::CreateVectorIcon(*icon_, kIconSize, foreground);
    canvas->DrawImageInt(image, (width() - image.width()) / 2,
                         (height() - image.height()) / 2);
  }

 private:
  const raw_ptr<const gfx::VectorIcon> icon_;
  const std::optional<SpaceColor> color_;
  const bool selected_;
};

BEGIN_METADATA(SpaceIconCell)
END_METADATA

}  // namespace

SpaceIconBubble::SpaceIconBubble(views::View* anchor_view,
                                 BrowserWindowInterface* space)
    : views::BubbleDialogDelegate(anchor_view, views::BubbleBorder::TOP_LEFT),
      space_(space->GetWeakPtr()) {
  SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
  SetShowCloseButton(false);
  SetTitle(IDS_SPACE_ICON_TITLE);
  set_title_margins(gfx::Insets::TLBR(kPadding, kPadding, 0, kPadding));
  // Only the left edge follows the ink: the right and bottom edges keep the
  // cell's own padding, so the grid stays centered in its chips.
  constexpr int kCellPadding = (kCellSize - kIconSize) / 2;
  set_margins(gfx::Insets::TLBR(kTitleSpacing, kPadding - kCellInset,
                                kPadding - kCellPadding,
                                kPadding - kCellPadding));

  const SpaceTheme* const theme = SpaceTheme::From(space);
  auto grid = std::make_unique<views::BoxLayoutView>();
  grid->SetOrientation(views::BoxLayout::Orientation::kVertical);
  grid->SetBetweenChildSpacing(kCellSpacing);
  views::BoxLayoutView* row = nullptr;
  auto add_cell = [&](const gfx::VectorIcon* icon, std::string name,
                      std::u16string accessible_name) {
    if (!row || row->children().size() == kColumns) {
      row = grid->AddChildView(std::make_unique<views::BoxLayoutView>());
      row->SetBetweenChildSpacing(kCellSpacing);
    }
    auto* const cell = row->AddChildView(std::make_unique<SpaceIconCell>(
        icon, theme->color(), name == theme->icon(),
        base::BindRepeating(&SpaceIconBubble::OnIconPicked,
                            base::Unretained(this), name)));
    cell->GetViewAccessibility().SetName(accessible_name);
  };
  add_cell(nullptr, std::string(),
           l10n_util::GetStringUTF16(IDS_SPACE_ICON_NONE));
  for (const SpaceIcon& icon : GetSpaceIcons()) {
    add_cell(&icon.icon, std::string(icon.name),
             base::ASCIIToUTF16(icon.name));
  }
  grid->GetViewAccessibility().SetRole(ax::mojom::Role::kGroup);
  grid->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_ICON_TITLE));
  SetContentsView(std::move(grid));
}

SpaceIconBubble::~SpaceIconBubble() = default;

std::unique_ptr<views::Widget> SpaceIconBubble::Show(
    base::OnceClosure close_callback) {
  close_callback_ = std::move(close_callback);
  std::unique_ptr<views::Widget> widget =
      views::BubbleDialogDelegate::CreateBubble(this);
  widget->MakeCloseSynchronous(base::BindOnce(
      &SpaceIconBubble::OnBubbleCloseRequested, base::Unretained(this)));
  widget->Show();
  return widget;
}

void SpaceIconBubble::OnWidgetInitialized() {
  // The title matches the name in the header: its size and its gray
  // anti-aliasing.
  views::Label* const title = GetBubbleFrameView()->default_title();
  if (title) {
    title->SetSubpixelRenderingEnabled(false);
    title->SetFontList(views::TypographyProvider::Get()
                           .GetFont(views::style::CONTEXT_LABEL,
                                    views::style::STYLE_PRIMARY)
                           .DeriveWithSizeDelta(1)
                           .DeriveWithWeight(gfx::Font::Weight::SEMIBOLD));
  }
}

void SpaceIconBubble::OnBubbleCloseRequested(
    views::Widget::ClosedReason reason) {
  std::move(close_callback_).Run();
}

void SpaceIconBubble::OnIconPicked(std::string icon) {
  if (space_) {
    SpaceTheme::From(space_.get())->SetIcon(std::move(icon));
  }
  GetWidget()->Close();
}
