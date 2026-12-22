// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/space_page_still.h"

#include <utility>

#include "base/functional/bind.h"
#include "base/task/bind_post_task.h"
#include "base/time/time.h"
#include "chrome/browser/ui/color/chrome_color_id.h"
#include "chrome/browser/ui/views/frame/contents_web_view.h"
#include "components/viz/common/frame_sinks/copy_output_result.h"
#include "content/public/browser/web_contents.h"
#include "third_party/skia/include/core/SkBitmap.h"
#include "ui/base/metadata/metadata_impl_macros.h"
#include "ui/color/color_id.h"
#include "ui/color/color_provider.h"
#include "ui/compositor/layer.h"
#include "ui/events/event.h"
#include "ui/gfx/canvas.h"
#include "ui/gfx/geometry/rect.h"
#include "ui/gfx/geometry/size.h"
#include "ui/views/controls/button/md_text_button.h"
#include "ui/views/controls/native/native_view_host.h"
#include "ui/views/controls/webview/webview.h"
#include "ui/views/layout/box_layout.h"
#include "ui/views/view_utils.h"

namespace spaces {

SpacePageStill::SpacePageStill(content::WebContents* page,
                               BelongsOverCallback belongs_over,
                               base::RepeatingClosure show_here)
    : belongs_over_(std::move(belongs_over)), show_here_(std::move(show_here)) {
  // The web view has a layer of one color, which draws no child.
  SetPaintToLayer();
  views::BoxLayout* const layout =
      SetLayoutManager(std::make_unique<views::BoxLayout>(
          views::BoxLayout::Orientation::kVertical));
  layout->set_main_axis_alignment(views::BoxLayout::MainAxisAlignment::kCenter);
  layout->set_cross_axis_alignment(
      views::BoxLayout::CrossAxisAlignment::kCenter);
  // ponytail: English only; a message in generated_resources.grd translates it.
  AddChildView(std::make_unique<views::MdTextButton>(show_here_, u"Show here"));

  content::RenderWidgetHostView* const page_view =
      page->GetRenderWidgetHostView();
  if (page_view) {
    page_view->CopyFromSurface(
        gfx::Rect(), gfx::Size(), base::TimeDelta(),
        base::BindPostTaskToCurrentDefault(base::BindOnce(
            &SpacePageStill::SetImage, weak_factory_.GetWeakPtr())));
  }
}

SpacePageStill::~SpacePageStill() = default;

// static
void SpacePageStill::Show(std::unique_ptr<SpacePageStill> still,
                          ContentsWebView* web_view) {
  if (!still->belongs_over_.Run(web_view->web_contents())) {
    return;
  }
  Remove(web_view);
  SpacePageStill* const shown = web_view->AddChildView(std::move(still));
  // The native view of the stand-in would cover the still and take its clicks.
  web_view->holder()->SetVisible(false);
  shown->Cover(web_view);
  shown->web_view_observation_.Observe(web_view);
  shown->attached_subscription_ =
      web_view->AddWebContentsAttachedCallback(base::BindRepeating(
          &SpacePageStill::OnContentsAttached, base::Unretained(shown)));
}

// static
void SpacePageStill::Remove(ContentsWebView* web_view) {
  for (views::View* const child : web_view->children()) {
    if (SpacePageStill* const still =
            views::AsViewClass<SpacePageStill>(child)) {
      web_view->RemoveChildViewT(still);
      web_view->holder()->SetVisible(true);
      return;
    }
  }
}

void SpacePageStill::SetImage(const content::CopyFromSurfaceResult& result) {
  if (!result.has_value() || result->bitmap.drawsNothing()) {
    return;
  }
  image_ = gfx::ImageSkia::CreateFrom1xBitmap(result->bitmap);
  SchedulePaint();
}

void SpacePageStill::OnContentsAttached(views::WebView* web_view) {
  // A stand-in gets replaced by a fresh one when the page navigates: the still
  // stays over that one.
  if (!belongs_over_.Run(web_view->web_contents())) {
    // Deletes this.
    Remove(views::AsViewClass<ContentsWebView>(web_view));
  }
}

void SpacePageStill::Cover(views::View* web_view) {
  SetBoundsRect(web_view->GetLocalBounds());
  layer()->SetRoundedCornerRadius(
      views::AsViewClass<ContentsWebView>(web_view)->GetBackgroundRadii());
  layer()->SetIsFastRoundedCorner(true);
}

void SpacePageStill::OnPaintBackground(gfx::Canvas* canvas) {
  const ui::ColorProvider* const colors = GetColorProvider();
  canvas->DrawColor(colors->GetColor(kColorWebContentsBackground));
  if (!image_.isNull()) {
    // As wide as the view, from the top: the image has the pixels of its
    // screen, and the window may resize under it.
    const int image_height = image_.height() * width() / image_.width();
    canvas->DrawImageInt(image_, 0, 0, image_.width(), image_.height(), 0, 0,
                         width(), image_height, /*filter=*/true);
  }
  canvas->DrawColor(colors->GetColor(ui::kColorSysStateScrim));
}

bool SpacePageStill::OnMousePressed(const ui::MouseEvent& event) {
  if (event.IsOnlyLeftMouseButton()) {
    show_here_.Run();
  }
  return true;
}

void SpacePageStill::OnViewBoundsChanged(views::View* observed_view) {
  Cover(observed_view);
}

BEGIN_METADATA(SpacePageStill)
END_METADATA

}  // namespace spaces
