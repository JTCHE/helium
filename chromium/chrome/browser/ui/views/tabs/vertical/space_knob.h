// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_KNOB_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_KNOB_H_

#include <array>
#include <memory>
#include <optional>

#include "base/functional/callback.h"
#include "base/time/time.h"
#include "base/timer/timer.h"
#include "chrome/browser/ui/spaces/space_color.h"
#include "chrome/browser/ui/views/tabs/vertical/space_knob_painter.h"
#include "chrome/browser/ui/views/tabs/vertical/space_transition.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/geometry/point_f.h"
#include "ui/views/view.h"

// The knob that sets how strong the color of a space shows, and the small
// screen under it that tells the level. It turns by a drag around it, also by
// touch, the wheel, the arrow keys, Home and End; a double click goes back to the default
// level, and Enter closes. It is disabled for the neutral theme. The panel
// behind it belongs to the parent.
class SpaceKnob : public views::View {
  METADATA_HEADER(SpaceKnob, views::View)

 public:
  static constexpr int kSize = 180;

  // Runs with the level the user picks.
  using LevelCallback = base::RepeatingCallback<void(int)>;

  explicit SpaceKnob(LevelCallback level_callback);
  SpaceKnob(const SpaceKnob&) = delete;
  SpaceKnob& operator=(const SpaceKnob&) = delete;
  ~SpaceKnob() override;

  // Turns the knob to `color`, without telling the callback. The first color
  // shows at once.
  void SetColor(const SpaceColor& color);

  int GetLevel() const;

  // views::View:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;
  void OnPaint(gfx::Canvas* canvas) override;
  ui::Cursor GetCursor(const ui::MouseEvent& event) override;
  bool OnMousePressed(const ui::MouseEvent& event) override;
  bool OnMouseDragged(const ui::MouseEvent& event) override;
  void OnMouseReleased(const ui::MouseEvent& event) override;
  void OnMouseCaptureLost() override;
  bool OnMouseWheel(const ui::MouseWheelEvent& event) override;
  void OnGestureEvent(ui::GestureEvent* event) override;
  bool OnKeyPressed(const ui::KeyEvent& event) override;
  bool HandleAccessibleAction(const ui::AXActionData& action_data) override;

 private:
  struct Drag {
    // In degrees clockwise from the top.
    double angle = 0;
    // How far the pointer went around the knob since the press.
    double turned = 0;
    int start_level = 0;
  };

  struct Press {
    base::TimeTicks time;
    gfx::PointF location;
  };

  // Whether `event` is the second press of a double click.
  bool IsSecondPress(const ui::MouseEvent& event);
  void StartDrag(const gfx::PointF& location);
  void ContinueDrag(const gfx::PointF& location);
  void EndDrag();
  // Clamps `level` and tells the callback if it is new.
  void PickLevel(int level);
  void UpdateFlicker();
  double GetFlickerOpacity(int tick) const;
  SpaceKnobLook GetLook() const;

  const LevelCallback level_callback_;

  std::optional<SpaceColor> color_;
  std::optional<Drag> drag_;
  std::optional<Press> last_press_;
  // The part of the wheel's way that did not make a level yet.
  double wheel_rest_ = 0;

  SpaceTransition turn_;
  SpaceTransition body_scale_;
  SpaceTransition opacity_;
  SpaceTransition glow_;
  std::array<std::unique_ptr<SpaceTransition>, kSpaceKnobTickCount> lit_;

  // Runs while the lit ticks flicker, at the last level.
  base::RepeatingTimer flicker_timer_;
  base::TimeTicks flicker_start_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_KNOB_H_
