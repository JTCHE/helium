// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_HUE_SLIDER_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_HUE_SLIDER_H_

#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/controls/slider.h"

// A slider over every hue, from red round to red. Its value is the hue as a
// fraction of the color wheel.
class HueSlider : public views::Slider {
  METADATA_HEADER(HueSlider, views::Slider)

 public:
  explicit HueSlider(views::SliderListener* listener);
  HueSlider(const HueSlider&) = delete;
  HueSlider& operator=(const HueSlider&) = delete;
  ~HueSlider() override;

  float GetHue() const;
  void SetHue(float hue);

  // Whether the thumb is filled with the hue. Without a hue, the thumb is an
  // empty ring.
  void SetShowsHue(bool shows_hue);

 private:
  // views::View:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;
  void OnPaint(gfx::Canvas* canvas) override;

  bool shows_hue_ = true;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_HUE_SLIDER_H_
