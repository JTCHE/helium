// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_swatch_row.h"

#include <algorithm>
#include <memory>
#include <utility>

#include "base/functional/bind.h"
#include "chrome/browser/ui/views/tabs/vertical/space_swatch.h"
#include "chrome/grit/generated_resources.h"
#include "ui/accessibility/ax_enums.mojom.h"
#include "ui/base/l10n/l10n_util.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/views/accessibility/view_accessibility.h"
#include "ui/views/style/platform_style.h"

SpaceSwatchRow::SpaceSwatchRow(ThemeCallback theme_callback)
    : theme_callback_(std::move(theme_callback)) {
  GetViewAccessibility().SetRole(ax::mojom::Role::kRadioGroup);
  GetViewAccessibility().SetName(
      l10n_util::GetStringUTF16(IDS_SPACE_COLOR_TITLE));
  for (const SpaceColorThemeInfo& info : kSpaceColorThemes) {
    swatches_.push_back(AddChildView(std::make_unique<SpaceSwatch>(
        info, base::BindRepeating(theme_callback_, info.theme),
        base::BindRepeating(&SpaceSwatchRow::Step, base::Unretained(this)))));
  }
}

SpaceSwatchRow::~SpaceSwatchRow() = default;

void SpaceSwatchRow::SetTheme(SpaceColorTheme theme, bool animate) {
  const bool had_focus = std::ranges::any_of(
      swatches_, [](const SpaceSwatch* swatch) { return swatch->HasFocus(); });
  SpaceSwatch* const selected =
      *std::ranges::find(swatches_, theme, &SpaceSwatch::theme);
  selected->SetFocusBehavior(views::PlatformStyle::kDefaultFocusBehavior);
  // The focus goes first: a focused view that stops taking the focus hands it
  // to whatever comes next.
  if (had_focus) {
    selected->RequestFocus();
  }
  for (SpaceSwatch* const swatch : swatches_) {
    swatch->SetSelected(swatch == selected, animate);
    if (swatch != selected) {
      swatch->SetFocusBehavior(FocusBehavior::NEVER);
    }
  }
}

void SpaceSwatchRow::Step(int step) {
  const int count = static_cast<int>(swatches_.size());
  const auto selected =
      std::ranges::find_if(swatches_, &SpaceSwatch::GetSelected);
  const int index = static_cast<int>(selected - swatches_.begin());
  theme_callback_.Run(swatches_[(index + step + count) % count]->theme());
}

BEGIN_METADATA(SpaceSwatchRow)
END_METADATA
