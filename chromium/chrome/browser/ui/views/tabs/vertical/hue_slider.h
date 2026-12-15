// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_HUE_SLIDER_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_HUE_SLIDER_H_

#include <optional>
#include <vector>

#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/views/controls/slider.h"

// A slider over a row of stops, spread evenly along it: the hues of the
// swatches above it, in order, and no hue for a swatch without one. Between two
// hues, the slider picks the hues between them. Near a stop without a hue, it
// picks none.
class HueSlider : public views::Slider {
  METADATA_HEADER(HueSlider, views::Slider)

 public:
  HueSlider(views::SliderListener* listener,
            std::vector<std::optional<float>> stops);
  HueSlider(const HueSlider&) = delete;
  HueSlider& operator=(const HueSlider&) = delete;
  ~HueSlider() override;

  std::optional<float> GetHue() const;
  void SetHue(std::optional<float> hue);

 private:
  // views::View:
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;
  void OnPaint(gfx::Canvas* canvas) override;

  float GetStopValue(size_t index) const;

  const std::vector<std::optional<float>> stops_;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_HUE_SLIDER_H_
