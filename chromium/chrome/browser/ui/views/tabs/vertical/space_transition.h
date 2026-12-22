// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_TRANSITION_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_TRANSITION_H_

#include "base/functional/callback.h"
#include "base/time/time.h"
#include "ui/gfx/animation/animation_delegate.h"
#include "ui/gfx/animation/linear_animation.h"
#include "ui/gfx/geometry/cubic_bezier.h"

// The timing of a transition, as in CSS.
struct SpaceTransitionTiming {
  base::TimeDelta duration;
  gfx::CubicBezier curve;
};

// A number that goes to its target as a CSS transition does: from where it is
// now, along a curve that may overshoot. It jumps there when the user asks for
// less motion.
class SpaceTransition : public gfx::AnimationDelegate {
 public:
  // Runs `changed_callback` whenever the value changes.
  SpaceTransition(double value, base::RepeatingClosure changed_callback);
  SpaceTransition(const SpaceTransition&) = delete;
  SpaceTransition& operator=(const SpaceTransition&) = delete;
  ~SpaceTransition() override;

  double GetValue() const;

  void AnimateTo(double target, const SpaceTransitionTiming& timing);
  void JumpTo(double target);

 private:
  // gfx::AnimationDelegate:
  void AnimationProgressed(const gfx::Animation* animation) override;
  void AnimationEnded(const gfx::Animation* animation) override;

  const base::RepeatingClosure changed_callback_;
  double start_;
  double target_;
  gfx::CubicBezier curve_;
  gfx::LinearAnimation animation_{this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_TRANSITION_H_
