// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_icon_bubble.h"

#include <algorithm>
#include <array>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "base/functional/bind.h"
#include "base/i18n/case_conversion.h"
#include "base/strings/string_util.h"
#include "base/strings/utf_string_conversions.h"
#include "cc/paint/paint_flags.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "chrome/browser/ui/views/frame/space_config.h"
#include "chrome/browser/ui/views/tabs/vertical/space_icons.h"
#include "chrome/grit/generated_resources.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/base/mojom/dialog_button.mojom.h"
#include "ui/color/color_id.h"
#include "ui/events/event.h"
#include "ui/events/keycodes/keyboard_codes.h"
#include "ui/color/color_provider.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/insets.h"
#include "ui/gfx/geometry/point_f.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/background.h"
#include "ui/views/controls/button/button.h"
#include "ui/views/controls/button/button_controller.h"
#include "ui/views/controls/button/image_button.h"
#include "ui/views/controls/button/image_button_factory.h"
#include "ui/views/controls/button/label_button.h"
#include "ui/views/controls/focus_ring.h"
#include "ui/views/controls/highlight_path_generator.h"
#include "ui/views/controls/label.h"
#include "ui/views/controls/scroll_view.h"
#include "ui/views/controls/separator.h"
#include "ui/views/border.h"
#include "ui/views/controls/scrollbar/overlay_scroll_bar.h"
#include "ui/views/controls/textfield/textfield.h"
#include "ui/views/layout/box_layout_view.h"
#include "ui/views/layout/layout_provider.h"
#include "ui/views/style/platform_style.h"

namespace {

// The bubble keeps the same room on every side. Corners nest: the radius of
// what sits inside is the bubble's radius less the padding.
constexpr int kBubbleRadius = 16;
constexpr int kPadding = 8;
constexpr int kInnerRadius = kBubbleRadius - kPadding;
// The controls of the bubble sit apart by one step; the cells of a grid sit
// closer, as they belong together.
constexpr int kSectionSpacing = 8;
constexpr int kColumns = 8;
constexpr int kCellSize = 32;
constexpr int kCellSpacing = 4;
constexpr int kCellRadius = kInnerRadius;
constexpr int kEmojiSize = 20;
constexpr int kIconSize = 16;
// Six rows of emoji show at once; the grid keeps that height while a search
// narrows it, so the bubble never jumps.
constexpr int kVisibleRows = 6;
constexpr int kGridHeight =
    kVisibleRows * kCellSize + (kVisibleRows - 1) * kCellSpacing;
constexpr int kCategoryCellSize = 28;
constexpr int kCategoryEmojiSize = 16;
constexpr int kGridWidth = kColumns * kCellSize + (kColumns - 1) * kCellSpacing;

// An emoji typed from a keyboard may lack the variation selector U+FE0F that
// the list carries.
std::string WithoutVariationSelector(std::string_view text) {
  std::string result(text);
  base::ReplaceSubstringsAfterOffset(&result, 0, "\xEF\xB8\x8F", "");
  return result;
}
constexpr int kCategorySpacing =
    (kGridWidth - kSpaceEmojiGroupCount * kCategoryCellSize) /
    (kSpaceEmojiGroupCount - 1);
constexpr int kSegmentRadius = kInnerRadius;
constexpr int kTrashIconSize = 16;

// The emoji that stands for each group in the category bar.
constexpr std::array<const char*, kSpaceEmojiGroupCount> kGroupEmoji = {
    "\xf0\x9f\x98\x80",          // grinning face
    "\xf0\x9f\x90\xbb",          // bear
    "\xf0\x9f\x8d\x94",          // hamburger
    "\xe2\x9a\xbd",              // soccer ball
    "\xe2\x9c\x88\xef\xb8\x8f",  // airplane
    "\xf0\x9f\x92\xa1",          // light bulb
    "\xe2\x9d\xa4\xef\xb8\x8f",  // red heart
    "\xf0\x9f\x8f\x81",          // chequered flag
};

constexpr std::array<int, kSpaceEmojiGroupCount> kGroupNames = {
    IDS_SPACE_EMOJI_GROUP_SMILEYS,    IDS_SPACE_EMOJI_GROUP_NATURE,
    IDS_SPACE_EMOJI_GROUP_FOOD,       IDS_SPACE_EMOJI_GROUP_ACTIVITIES,
    IDS_SPACE_EMOJI_GROUP_TRAVEL,     IDS_SPACE_EMOJI_GROUP_OBJECTS,
    IDS_SPACE_EMOJI_GROUP_SYMBOLS,    IDS_SPACE_EMOJI_GROUP_FLAGS,
};

// A grid is one stop for Tab: only one of its cells takes the focus, and the
// arrow keys pass that on. Returns that cell, or null for a grid without cells.
views::View* FindTabStop(views::View* grid) {
  for (views::View* row : grid->children()) {
    for (views::View* cell : row->children()) {
      if (cell->GetFocusBehavior() != views::View::FocusBehavior::NEVER) {
        return cell;
      }
    }
  }
  return nullptr;
}

// Makes `cell` the tab stop of `grid`. The focus moves along if the old tab
// stop holds it.
void SetTabStop(views::View* grid, views::View* cell) {
  views::View* const previous = FindTabStop(grid);
  if (previous == cell) {
    return;
  }
  cell->SetFocusBehavior(views::PlatformStyle::kDefaultFocusBehavior);
  if (!previous) {
    return;
  }
  // The focus goes first: a focused view that stops taking the focus hands it
  // to whatever comes next.
  if (previous->HasFocus()) {
    cell->RequestFocus();
  }
  previous->SetFocusBehavior(views::View::FocusBehavior::NEVER);
}

// A cell of a grid: an icon or an emoji. The one the space has now sits on a
// fill.
class SpaceIconCell : public views::Button {
  METADATA_HEADER(SpaceIconCell, views::Button)

 public:
  SpaceIconCell(std::string name,
                int cell_size,
                int icon_size,
                bool selected,
                PressedCallback callback)
      : views::Button(std::move(callback)),
        name_(std::move(name)),
        icon_size_(icon_size),
        selected_(selected) {
    SetPreferredSize(gfx::Size(cell_size, cell_size));
    SetFocusBehavior(FocusBehavior::NEVER);
    GetViewAccessibility().SetIsSelected(selected);
    views::FocusRing::Install(this);
    // The ring is drawn on its path, inside the cell, and not pushed out past
    // it: the scroll view cuts anything outside an edge cell. The path sits
    // inside by the ring's width and one pixel more; the radius stays
    // concentric with the cell.
    views::FocusRing::Get(this)->SetOutsetFocusRingDisabled(true);
    constexpr int kRingRoom = views::FocusRing::kDefaultHaloThickness + 1;
    views::InstallRoundRectHighlightPathGenerator(
        this, gfx::Insets(kRingRoom), kCellRadius - kRingRoom);
  }

  // The arrow keys move the focus over the grid: a cell sits in a row, and
  // the rows in the grid.
  bool OnKeyPressed(const ui::KeyEvent& event) override {
    views::View* const row = parent();
    views::View* const grid = row ? row->parent() : nullptr;
    if (!grid) {
      return views::Button::OnKeyPressed(event);
    }
    // The row at `index`, or null. The divider over the categories holds no
    // cells, so it is no row.
    const auto row_at = [grid](size_t index) -> views::View* {
      if (index >= grid->children().size() ||
          grid->children()[index]->children().empty()) {
        return nullptr;
      }
      return grid->children()[index];
    };
    const size_t column = row->GetIndexOf(this).value();
    const size_t row_index = grid->GetIndexOf(row).value();
    views::View* const previous_row =
        row_index > 0 ? row_at(row_index - 1) : nullptr;
    views::View* const next_row = row_at(row_index + 1);
    views::View* target = nullptr;
    switch (event.key_code()) {
      case ui::VKEY_LEFT:
        if (column > 0) {
          target = row->children()[column - 1];
        } else if (previous_row) {
          target = previous_row->children().back();
        }
        break;
      case ui::VKEY_RIGHT:
        if (column + 1 < row->children().size()) {
          target = row->children()[column + 1];
        } else if (next_row) {
          target = next_row->children().front();
        }
        break;
      case ui::VKEY_UP:
        if (previous_row) {
          target = previous_row->children()[std::min(
              column, previous_row->children().size() - 1)];
        } else if (leave_up_callback_) {
          leave_up_callback_.Run();
        }
        break;
      case ui::VKEY_DOWN:
        if (next_row) {
          target = next_row->children()[std::min(
              column, next_row->children().size() - 1)];
        }
        break;
      default:
        return views::Button::OnKeyPressed(event);
    }
    if (target) {
      SetTabStop(grid, target);
      target->RequestFocus();
      target->ScrollViewToVisible();
    }
    return true;
  }

  // Runs on Up in the first row.
  void SetLeaveUpCallback(base::RepeatingClosure callback) {
    leave_up_callback_ = std::move(callback);
  }

  // Marks the cell Enter picks from the search.
  void SetDefault(bool is_default) {
    default_ = is_default;
    SchedulePaint();
  }

  void PaintButtonContents(gfx::Canvas* canvas) override {
    const ui::ColorProvider* const colors = GetColorProvider();
    // The first match of a search wears the hover plate: Enter picks it. The
    // ring stays for the keyboard focus only.
    const bool hovered = GetState() == STATE_HOVERED ||
                         GetState() == STATE_PRESSED || default_;
    if (selected_ || hovered) {
      cc::PaintFlags flags;
      flags.setAntiAlias(true);
      flags.setColor(colors->GetColor(selected_ ? ui::kColorSysTonalContainer
                                                : ui::kColorSysStateHoverOnSubtle));
      canvas->DrawRoundRect(GetLocalBounds(), kCellRadius, flags);
    }
    PaintSpaceIcon(canvas, GetLocalBounds(), name_, icon_size_,
                   colors->GetColor(selected_ ? ui::kColorSysOnTonalContainer
                                              : ui::kColorSysOnSurface));
  }

 private:
  const std::string name_;
  const int icon_size_;
  const bool selected_;
  base::RepeatingClosure leave_up_callback_;
  bool default_ = false;
};

BEGIN_METADATA(SpaceIconCell)
END_METADATA

// A segment of the Emoji | Icon control: its label, on a fill while it is the
// shown page.
std::unique_ptr<views::LabelButton> MakeSegment(
    int label,
    views::Button::PressedCallback callback) {
  auto segment = std::make_unique<views::LabelButton>(
      std::move(callback), l10n_util::GetStringUTF16(label));
  segment->SetHorizontalAlignment(gfx::ALIGN_CENTER);
  segment->SetBorder(nullptr);
  segment->SetPreferredSize(gfx::Size(64, 28));
  views::InstallRoundRectHighlightPathGenerator(segment.get(), gfx::Insets(),
                                                kSegmentRadius);
  return segment;
}

void SetSegmentSelected(views::Button* segment, bool selected) {
  segment->SetBackground(
      selected ? views::CreateRoundedRectBackground(ui::kColorSysTonalContainer,
                                                    kSegmentRadius)
               : nullptr);
  segment->GetViewAccessibility().SetIsSelected(selected);
}

// Rows of `kColumns` cells, `kCellSpacing` apart.
class CellGrid {
 public:
  explicit CellGrid(views::BoxLayoutView* grid) : grid_(grid) {
    grid_->SetOrientation(views::BoxLayout::Orientation::kVertical);
    grid_->SetBetweenChildSpacing(kCellSpacing);
    grid_->SetCrossAxisAlignment(views::BoxLayout::CrossAxisAlignment::kStart);
  }

  // Adds a cell; returns the row it went into.
  int Add(std::unique_ptr<views::View> cell) {
    if (!row_ || row_->children().size() == kColumns) {
      row_ = grid_->AddChildView(std::make_unique<views::BoxLayoutView>());
      row_->SetBetweenChildSpacing(kCellSpacing);
      ++rows_;
    }
    row_->AddChildView(std::move(cell));
    return rows_ - 1;
  }

 private:
  const raw_ptr<views::BoxLayoutView> grid_;
  raw_ptr<views::BoxLayoutView> row_ = nullptr;
  int rows_ = 0;
};

}  // namespace

SpaceIconBubble::SpaceIconBubble(views::View* anchor_view,
                                 BrowserWindowInterface* space)
    : views::BubbleDialogDelegate(anchor_view, views::BubbleBorder::TOP_LEFT),
      space_(space->GetWeakPtr()) {
  SetButtons(static_cast<int>(ui::mojom::DialogButton::kNone));
  SetShowCloseButton(false);
  SetAccessibleTitle(l10n_util::GetStringUTF16(IDS_SPACE_ICON_TITLE));
  set_margins(gfx::Insets(kPadding));
  set_corner_radius(kBubbleRadius);

  const std::string current = SpaceTheme::From(space)->icon();
  auto contents = std::make_unique<views::BoxLayoutView>();
  contents->SetOrientation(views::BoxLayout::Orientation::kVertical);
  contents->SetBetweenChildSpacing(kSectionSpacing);
  contents->SetCrossAxisAlignment(views::BoxLayout::CrossAxisAlignment::kStretch);

  // Emoji | Icon on the left, the trash on the right.
  auto* const top_row =
      contents->AddChildView(std::make_unique<views::BoxLayoutView>());
  top_row->SetCrossAxisAlignment(views::BoxLayout::CrossAxisAlignment::kCenter);
  emoji_segment_ = top_row->AddChildView(MakeSegment(
      IDS_SPACE_ICON_EMOJI, base::BindRepeating(&SpaceIconBubble::ShowEmoji,
                                                base::Unretained(this), true)));
  icon_segment_ = top_row->AddChildView(MakeSegment(
      IDS_SPACE_ICON_GLYPHS, base::BindRepeating(&SpaceIconBubble::ShowEmoji,
                                                 base::Unretained(this), false)));
  auto* const spacer = top_row->AddChildView(std::make_unique<views::View>());
  top_row->SetFlexForView(spacer, 1);
  auto trash = views::CreateVectorImageButtonWithNativeTheme(
      base::BindRepeating(&SpaceIconBubble::OnIconPicked,
                          base::Unretained(this), std::string()),
      kDeleteIcon, kTrashIconSize);
  trash->SetTooltipText(l10n_util::GetStringUTF16(IDS_SPACE_ICON_REMOVE));
  trash->SetEnabled(HasSpaceIcon(current));
  // A cell-sized square: its glyph centres on the grid's last column.
  trash->SetBorder(nullptr);
  trash->SetPreferredSize(gfx::Size(kCellSize, kCellSize));
  trash->SetImageHorizontalAlignment(views::ImageButton::ALIGN_CENTER);
  trash->SetImageVerticalAlignment(views::ImageButton::ALIGN_MIDDLE);
  views::InstallRoundRectHighlightPathGenerator(trash.get(), gfx::Insets(),
                                                kCellRadius);
  top_row->AddChildView(std::move(trash));

  // The emoji page: the search, the grid, the category bar.
  auto* const emoji_page =
      contents->AddChildView(std::make_unique<views::BoxLayoutView>());
  emoji_page->SetOrientation(views::BoxLayout::Orientation::kVertical);
  emoji_page->SetBetweenChildSpacing(kSectionSpacing);
  emoji_page->SetCrossAxisAlignment(
      views::BoxLayout::CrossAxisAlignment::kStretch);
  emoji_page_ = emoji_page;
  search_ = emoji_page->AddChildView(std::make_unique<views::Textfield>());
  search_->SetPlaceholderText(l10n_util::GetStringUTF16(IDS_SPACE_ICON_SEARCH));
  search_->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_ICON_SEARCH));
  search_->set_controller(this);
  search_->SetCornerRadius(kInnerRadius);
  // The typed text starts where the emoji glyphs start under it.
  search_->SetExtraInsets(gfx::Insets::TLBR(
      0,
      (kCellSize - kEmojiSize) / 2 -
          views::LayoutProvider::Get()->GetDistanceMetric(
              views::DISTANCE_TEXTFIELD_HORIZONTAL_TEXT_PADDING),
      0, 0));
  emoji_scroll_ =
      emoji_page->AddChildView(std::make_unique<views::ScrollView>());
  emoji_scroll_->SetHorizontalScrollBarMode(
      views::ScrollView::ScrollBarMode::kDisabled);
  // The scrollbar floats over the grid, so all eight columns keep their room.
  emoji_scroll_->SetVerticalScrollBar(std::make_unique<views::OverlayScrollBar>(
      views::ScrollBar::Orientation::kVertical));
  emoji_scroll_->SetBackgroundColor(std::nullopt);
  emoji_scroll_->SetDrawOverflowIndicator(false);
  emoji_scroll_->ClipHeightTo(kGridHeight, kGridHeight);
  emoji_grid_ = emoji_scroll_->SetContents(std::make_unique<views::BoxLayoutView>());
  emoji_grid_->GetViewAccessibility().SetRole(ax::mojom::Role::kGroup);
  emoji_grid_->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_ICON_EMOJI));
  // The categories sit apart from the grid, under an inset divider; both
  // hide during a search.
  auto* const category_section =
      emoji_page->AddChildView(std::make_unique<views::BoxLayoutView>());
  category_section->SetOrientation(views::BoxLayout::Orientation::kVertical);
  category_section->SetBetweenChildSpacing(kSectionSpacing);
  category_section->SetCrossAxisAlignment(
      views::BoxLayout::CrossAxisAlignment::kStretch);
  auto* const divider =
      category_section->AddChildView(std::make_unique<views::Separator>());
  divider->SetBorder(views::CreateEmptyBorder(
      gfx::Insets::VH(0, kCellRadius)));
  auto* const category_bar = category_section->AddChildView(
      std::make_unique<views::BoxLayoutView>());
  // The categories spread over the width of the grid.
  category_bar->SetMainAxisAlignment(
      views::BoxLayout::MainAxisAlignment::kCenter);
  category_bar->SetBetweenChildSpacing(kCategorySpacing);
  category_bar_ = category_section;
  for (int group = 0; group < kSpaceEmojiGroupCount; ++group) {
    auto* const cell = category_bar->AddChildView(
        std::make_unique<SpaceIconCell>(
            kGroupEmoji[group], kCategoryCellSize, kCategoryEmojiSize,
            /*selected=*/false,
            base::BindRepeating(&SpaceIconBubble::ScrollToGroup,
                                base::Unretained(this), group)));
    const std::u16string name = l10n_util::GetStringUTF16(kGroupNames[group]);
    cell->SetTooltipText(name);
    cell->GetViewAccessibility().SetName(name);
  }
  SetTabStop(category_section, category_bar->children().front());

  // The icon page: the grid of monochrome icons.
  auto* const icon_page =
      contents->AddChildView(std::make_unique<views::BoxLayoutView>());
  icon_page_ = icon_page;
  CellGrid icon_grid(icon_page);
  views::View* icon_tab_stop = nullptr;
  for (const SpaceIcon& icon : GetSpaceIcons()) {
    auto cell = std::make_unique<SpaceIconCell>(
        std::string(icon.name), kCellSize, kIconSize, icon.name == current,
        base::BindRepeating(&SpaceIconBubble::OnIconPicked,
                            base::Unretained(this), std::string(icon.name)));
    cell->GetViewAccessibility().SetName(base::ASCIIToUTF16(icon.name));
    if (!icon_tab_stop || icon.name == current) {
      icon_tab_stop = cell.get();
    }
    icon_grid.Add(std::move(cell));
  }
  SetTabStop(icon_page, icon_tab_stop);
  icon_page->GetViewAccessibility().SetRole(ax::mojom::Role::kGroup);
  icon_page->GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_ICON_GLYPHS));

  SetContentsView(std::move(contents));
  FillEmojiGrid(std::u16string());
  // Both pages keep the size of the whole emoji page, so neither a switch of
  // the page nor a search resizes the bubble, which would move the controls
  // under the pointer when the bubble opens upwards.
  const gfx::Size page_size = emoji_page->GetPreferredSize();
  emoji_page->SetPreferredSize(page_size);
  icon_page->SetPreferredSize(page_size);
  // A space with a monochrome icon opens on the icons; any other on the emoji.
  ShowEmoji(!FindSpaceIcon(current));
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
  if (emoji_page_->GetVisible()) {
    search_->RequestFocus();
    // The picker opens on the space's current emoji, marked as selected, with
    // its row in the middle of the grid.
    if (current_row_ >= 0) {
      const int first_row = std::max(0, current_row_ - kVisibleRows / 2 + 1);
      emoji_grid_->ScrollRectToVisible(gfx::Rect(
          0, first_row * (kCellSize + kCellSpacing), 1, kGridHeight));
    }
  }
  return widget;
}

bool SpaceIconBubble::HandleKeyEvent(views::Textfield* sender,
                                     const ui::KeyEvent& key_event) {
  if (key_event.type() != ui::EventType::kKeyPressed) {
    return false;
  }
  views::View* const tab_stop = FindTabStop(emoji_grid_);
  if (!tab_stop) {
    return false;
  }
  // Down goes into the grid, as Tab does; Enter picks the first match.
  if (key_event.key_code() == ui::VKEY_DOWN) {
    tab_stop->RequestFocus();
    tab_stop->ScrollViewToVisible();
    return true;
  }
  if (key_event.key_code() == ui::VKEY_RETURN &&
      !search_->GetText().empty()) {
    views::View* const first =
        emoji_grid_->children().front()->children().front();
    static_cast<views::Button*>(first)->button_controller()->NotifyClick();
    return true;
  }
  return false;
}

void SpaceIconBubble::ContentsChanged(views::Textfield* sender,
                                      const std::u16string& new_contents) {
  FillEmojiGrid(new_contents);
}

void SpaceIconBubble::OnBubbleCloseRequested(
    views::Widget::ClosedReason reason) {
  std::move(close_callback_).Run();
}

void SpaceIconBubble::OnIconPicked(std::string icon) {
  if (space_) {
    SpaceTheme::From(space_.get())->SetIcon(std::move(icon));
    spaces::SaveSpace(space_.get());
  }
  GetWidget()->Close();
}

void SpaceIconBubble::ShowEmoji(bool emoji) {
  emoji_page_->SetVisible(emoji);
  icon_page_->SetVisible(!emoji);
  SetSegmentSelected(emoji_segment_, emoji);
  SetSegmentSelected(icon_segment_, !emoji);
  if (GetWidget() && emoji) {
    search_->RequestFocus();
  }
}

void SpaceIconBubble::FillEmojiGrid(const std::u16string& query) {
  emoji_grid_->RemoveAllChildViews();
  group_rows_.fill(-1);
  current_row_ = -1;
  const std::string current =
      space_ ? SpaceTheme::From(space_.get())->icon() : std::string();
  // Spaces around the query do not count, and a typed emoji finds itself.
  const std::u16string folded_query =
      base::i18n::FoldCase(base::TrimWhitespace(query, base::TRIM_ALL));
  const std::string typed_emoji = WithoutVariationSelector(
      base::UTF16ToUTF8(base::TrimWhitespace(query, base::TRIM_ALL)));
  CellGrid cells(emoji_grid_);
  views::View* tab_stop = nullptr;
  for (const SpaceEmoji& emoji : GetSpaceEmoji()) {
    if (!folded_query.empty() &&
        base::i18n::FoldCase(base::ASCIIToUTF16(emoji.name))
                .find(folded_query) == std::u16string::npos &&
        WithoutVariationSelector(emoji.text) != typed_emoji) {
      continue;
    }
    auto cell = std::make_unique<SpaceIconCell>(
        emoji.text, kCellSize, kEmojiSize, emoji.text == current,
        base::BindRepeating(&SpaceIconBubble::OnIconPicked,
                            base::Unretained(this), std::string(emoji.text)));
    cell->SetTooltipText(base::ASCIIToUTF16(emoji.name));
    cell->GetViewAccessibility().SetName(base::ASCIIToUTF16(emoji.name));
    cell->SetLeaveUpCallback(base::BindRepeating(
        &views::View::RequestFocus, base::Unretained(search_.get())));
    if (!tab_stop && !folded_query.empty()) {
      cell->SetDefault(true);
    }
    // The grid is entered on its first match, or on the current emoji.
    if (!tab_stop || (folded_query.empty() && emoji.text == current)) {
      tab_stop = cell.get();
    }
    const int row = cells.Add(std::move(cell));
    if (emoji.text == current) {
      current_row_ = row;
    }
    if (group_rows_[emoji.group] < 0) {
      group_rows_[emoji.group] = row;
    }
  }
  if (tab_stop) {
    SetTabStop(emoji_grid_, tab_stop);
  } else {
    auto* const empty = emoji_grid_->AddChildView(std::make_unique<views::Label>(
        l10n_util::GetStringUTF16(IDS_SPACE_ICON_NO_RESULTS),
        views::style::CONTEXT_LABEL, views::style::STYLE_SECONDARY));
    empty->SetPreferredSize(gfx::Size(kGridWidth, kGridHeight));
  }
  // A search shows its matches from the top; the categories jump within the
  // whole list only.
  category_bar_->SetVisible(folded_query.empty());
  emoji_grid_->SizeToPreferredSize();
  emoji_scroll_->ScrollToOffset(gfx::PointF());
  emoji_scroll_->InvalidateLayout();
}

void SpaceIconBubble::ScrollToGroup(int group) {
  if (group_rows_[group] < 0) {
    return;
  }
  // The keyboard enters the grid where the category starts.
  SetTabStop(emoji_grid_, emoji_grid_->children()[group_rows_[group]]
                              ->children()
                              .front());
  // A rect as tall as the view, from the group's row: the row lands on top.
  emoji_grid_->ScrollRectToVisible(
      gfx::Rect(0, group_rows_[group] * (kCellSize + kCellSpacing), 1,
                kGridHeight));
}
