// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_shadow.h"

#include "cc/paint/draw_looper.h"
#include "cc/paint/paint_canvas.h"
#include "third_party/skia/include/core/SkRRect.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/scoped_canvas.h"

void PaintSpaceShadow(gfx::Canvas* canvas,
                      const SkRRect& shape,
                      const SpaceShadow& shadow) {
  gfx::ScopedCanvas scoped_canvas(canvas);
  canvas->sk_canvas()->clipRRect(shape, SkClipOp::kDifference,
                                 /*do_anti_alias=*/true);
  cc::DrawLooperBuilder looper;
  looper.AddShadow({0, shadow.vertical_offset}, shadow.blur / 2,
                   SkColor4f::FromColor(shadow.color),
                   cc::DrawLooper::kOverrideAlphaFlag);
  cc::PaintFlags flags;
  flags.setAntiAlias(true);
  flags.setLooper(looper.Detach());
  SkRRect caster = shape;
  caster.outset(shadow.spread, shadow.spread);
  canvas->sk_canvas()->drawRRect(caster, flags);
}

void AddSpaceGlow(cc::PaintFlags& flags,
                  float standard_deviation,
                  SkColor color) {
  cc::DrawLooperBuilder looper;
  looper.AddUnmodifiedContent();
  looper.AddShadow({0, 0}, standard_deviation, SkColor4f::FromColor(color),
                   cc::DrawLooper::kOverrideAlphaFlag);
  flags.setLooper(looper.Detach());
}
