// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_SPACES_SPACE_COLOR_MIXER_H_
#define CHROME_BROWSER_UI_SPACES_SPACE_COLOR_MIXER_H_

#include "chrome/browser/ui/spaces/space_color.h"
#include "ui/color/color_provider_key.h"

// Makes the rows and the text of the sidebar stand out from the wash of a space
// at every level: the other mixers do not know the wash.
class SpaceColorMixer : public ui::ColorProviderKey::InitializerSupplier {
 public:
  explicit SpaceColorMixer(const SpaceColor& color);
  SpaceColorMixer(const SpaceColorMixer&) = delete;
  SpaceColorMixer& operator=(const SpaceColorMixer&) = delete;
  ~SpaceColorMixer() override;

  // The mixer for `color`, which is always the same object, as color providers
  // are found by its address. It lives forever.
  static SpaceColorMixer* GetFor(const SpaceColor& color);

  // ui::ColorProviderKey::InitializerSupplier:
  void AddColorMixers(ui::ColorProvider* provider,
                      const ui::ColorProviderKey& key) const override;

 private:
  const SpaceColor color_;
};

#endif  // CHROME_BROWSER_UI_SPACES_SPACE_COLOR_MIXER_H_
