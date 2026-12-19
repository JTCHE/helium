// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/tabs/vertical/space_icons.h"

#include <algorithm>
#include <array>
#include <string>
#include <vector>

#include "base/strings/utf_string_conversions.h"
#include "chrome/app/vector_icons/vector_icons.h"
#include "components/vector_icons/vector_icons.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/font_list.h"
#include "ui/gfx/geometry/outsets.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/gfx/paint_vector_icon.h"
#include "ui/gfx/vector_icon_types.h"

namespace {

// Places and kinds of work first, then pastimes, then the rest.
const auto kSpaceIcons = std::to_array<SpaceIcon>({
    {"home", vector_icons::kHomeIcon},
    {"work", vector_icons::kWorkIcon},
    {"book", kMenuBookIcon},
    {"code", vector_icons::kCodeIcon},
    {"science", vector_icons::kScienceIcon},
    {"idea", vector_icons::kLightbulbIcon},
    {"photo", vector_icons::kPhotoIcon},
    {"music", kQueueMusicIcon},
    {"game", vector_icons::kVideogameAssetIcon},
    {"travel", kExploreIcon},
    {"shopping", vector_icons::kShoppingBagIcon},
    {"place", vector_icons::kLocationOnIcon},
    {"chat", vector_icons::kChatIcon},
    {"mail", vector_icons::kMailIcon},
    {"calendar", vector_icons::kCalendarTodayIcon},
    {"globe", vector_icons::kGlobeIcon},
    {"star", kStarIcon},
    {"bolt", kBoltIcon},
    {"rocket", kRocketLaunchIcon},
});

}  // namespace

std::span<const SpaceIcon> GetSpaceIcons() {
  return kSpaceIcons;
}

const gfx::VectorIcon* FindSpaceIcon(std::string_view name) {
  const auto found = std::ranges::find(kSpaceIcons, name, &SpaceIcon::name);
  return found == kSpaceIcons.end() ? nullptr : &found->icon;
}

bool IsSpaceEmoji(std::string_view name) {
  // The names of the icons are ASCII; an emoji starts with a byte past it.
  return !name.empty() && static_cast<unsigned char>(name.front()) >= 0x80;
}

bool HasSpaceIcon(std::string_view name) {
  return FindSpaceIcon(name) || IsSpaceEmoji(name);
}

void PaintSpaceIcon(gfx::Canvas* canvas,
                    const gfx::Rect& bounds,
                    std::string_view name,
                    int size,
                    SkColor color) {
  if (const gfx::VectorIcon* const icon = FindSpaceIcon(name)) {
    const gfx::ImageSkia image = gfx::CreateVectorIcon(*icon, size, color);
    canvas->DrawImageInt(image,
                         bounds.x() + (bounds.width() - image.width()) / 2,
                         bounds.y() + (bounds.height() - image.height()) / 2);
    return;
  }
  if (!IsSpaceEmoji(name)) {
    return;
  }
  // The color emoji font of each platform; the first one found draws.
  const gfx::FontList font_list(
      std::vector<std::string>{"Segoe UI Emoji", "Apple Color Emoji",
                               "Noto Color Emoji"},
      gfx::Font::NORMAL, size, gfx::Font::Weight::NORMAL);
  // An emoji's glyph runs wider than its font size: it draws in a box twice
  // as wide around the center, and never elides.
  gfx::Rect text_bounds = bounds;
  text_bounds.Outset(gfx::Outsets::VH(0, size));
  canvas->SaveLayerAlpha(SkColorGetA(color));
  canvas->DrawStringRectWithFlags(base::UTF8ToUTF16(name), font_list,
                                  SK_ColorBLACK, text_bounds,
                                  gfx::Canvas::TEXT_ALIGN_CENTER |
                                      gfx::Canvas::NO_ELLIPSIS |
                                      gfx::Canvas::NO_SUBPIXEL_RENDERING);
  canvas->Restore();
}
