// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_COLOR_GRID_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_COLOR_GRID_H_

#include <optional>
#include <vector>

#include "base/functional/callback.h"
#include "chrome/browser/ui/spaces/space_theme.h"
#include "third_party/skia/include/core/SkColor.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/animation/animation_delegate.h"
#include "ui/gfx/animation/slide_animation.h"
#include "ui/gfx/geometry/point_f.h"
#include "ui/gfx/geometry/rect_f.h"
#include "ui/views/view.h"

// A grid of dots that maps the colors a space can take: hue runs across it and
// intensity down it, from vivid to muted. A handle filled with the picked color
// sits on the grid. Pressing or dragging anywhere on the grid moves the handle
// there and picks the color under it. The arrow keys nudge the handle, and
// Enter closes.
class SpaceColorGrid : public views::View, public gfx::AnimationDelegate {
  METADATA_HEADER(SpaceColorGrid, views::View)

 public:
  // Runs with the picked color, or with no color for the gray row.
  using PickedCallback =
      base::RepeatingCallback<void(std::optional<SpaceColor>)>;

  explicit SpaceColorGrid(PickedCallback picked_callback);
  SpaceColorGrid(const SpaceColorGrid&) = delete;
  SpaceColorGrid& operator=(const SpaceColorGrid&) = delete;
  ~SpaceColorGrid() override;

  // Puts the handle on `color`, or on the gray row for no color.
  void SetColor(std::optional<SpaceColor> color);

  // The space between the edge of the grid and the edge of its outer dots,
  // which a layout may let hang out of a column.
  static int GetDotInset();

  // views::View:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;
  void OnPaint(gfx::Canvas* canvas) override;
  void OnFocus() override;
  void OnBlur() override;
  bool OnMousePressed(const ui::MouseEvent& event) override;
  bool OnMouseDragged(const ui::MouseEvent& event) override;
  bool OnKeyPressed(const ui::KeyEvent& event) override;

  // gfx::AnimationDelegate:
  void AnimationProgressed(const gfx::Animation* animation) override;

 private:
  // Where the center of the handle can go: from the first dot to the last.
  static gfx::RectF GetTrack();
  // The color under `point`, clamped to the track.
  static SpaceColor GetColorAt(const gfx::PointF& point);
  static gfx::PointF GetPointOfColor(const SpaceColor& color);

  // Moves the handle to `color`, sliding there if `slide` is set, and tells
  // the callback if `notify` is set.
  void Pick(const SpaceColor& color, bool slide, bool notify);
  // Where the handle is drawn now, on its way to the picked color.
  gfx::PointF GetHandleCenter() const;

  const PickedCallback picked_callback_;
  // The colors of the dots, row by row, which are slow to work out.
  const std::vector<SkColor> dot_colors_;

  std::optional<SpaceColor> color_;

  // The handle slides from where it was when a press moved it.
  gfx::PointF handle_start_;
  gfx::SlideAnimation handle_animation_{this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_COLOR_GRID_H_
