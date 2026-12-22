// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_transition.h"

#include <utility>

#include "ui/gfx/animation/animation.h"

SpaceTransition::SpaceTransition(double value,
                                 base::RepeatingClosure changed_callback)
    : changed_callback_(std::move(changed_callback)),
      start_(value),
      target_(value),
      curve_(0, 0, 1, 1) {}

SpaceTransition::~SpaceTransition() = default;

double SpaceTransition::GetValue() const {
  if (!animation_.is_animating()) {
    return target_;
  }
  return start_ +
         (target_ - start_) * curve_.Solve(animation_.GetCurrentValue());
}

void SpaceTransition::AnimateTo(double target,
                                const SpaceTransitionTiming& timing) {
  if (target == target_) {
    return;
  }
  if (!gfx::Animation::ShouldRenderRichAnimation() ||
      gfx::Animation::PrefersReducedMotion()) {
    JumpTo(target);
    return;
  }
  start_ = GetValue();
  target_ = target;
  curve_ = timing.curve;
  animation_.SetDuration(timing.duration);
  animation_.Start();
}

void SpaceTransition::JumpTo(double target) {
  target_ = target;
  start_ = target;
  animation_.Stop();
  changed_callback_.Run();
}

void SpaceTransition::AnimationProgressed(const gfx::Animation* animation) {
  changed_callback_.Run();
}

void SpaceTransition::AnimationEnded(const gfx::Animation* animation) {
  changed_callback_.Run();
}
