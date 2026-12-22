// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_PAGE_STILL_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_PAGE_STILL_H_

#include <memory>

#include "base/callback_list.h"
#include "base/functional/callback.h"
#include "base/memory/weak_ptr.h"
#include "base/scoped_observation.h"
#include "content/public/browser/render_widget_host_view.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/gfx/image/image_skia.h"
#include "ui/views/view.h"
#include "ui/views/view_observer.h"

class ContentsWebView;

namespace content {
class WebContents;
}  // namespace content

namespace gfx {
class Canvas;
}  // namespace gfx

namespace ui {
class MouseEvent;
}  // namespace ui

namespace views {
class WebView;
}  // namespace views

namespace spaces {

// A dimmed still of a page that moved to another window, over its stand-in in
// the window it left. A click on it, or on its "Show here" button, asks for the
// page back.
class SpacePageStill : public views::View, public views::ViewObserver {
  METADATA_HEADER(SpacePageStill, views::View)

 public:
  // Whether the still belongs over these contents.
  using BelongsOverCallback =
      base::RepeatingCallback<bool(content::WebContents*)>;

  // Copies the image of `page`: create the still before the page moves.
  SpacePageStill(content::WebContents* page,
                 BelongsOverCallback belongs_over,
                 base::RepeatingClosure show_here);
  SpacePageStill(const SpacePageStill&) = delete;
  SpacePageStill& operator=(const SpacePageStill&) = delete;
  ~SpacePageStill() override;

  // Shows `still` over `web_view` until that view shows contents the still does
  // not belong over. Call after the page moved.
  static void Show(std::unique_ptr<SpacePageStill> still,
                   ContentsWebView* web_view);

  // Removes the still over `web_view`, if it has one.
  static void Remove(ContentsWebView* web_view);

 private:
  void SetImage(const content::CopyFromSurfaceResult& result);
  void OnContentsAttached(views::WebView* web_view);
  void Cover(views::View* web_view);

  // views::View:
  void OnPaintBackground(gfx::Canvas* canvas) override;
  bool OnMousePressed(const ui::MouseEvent& event) override;

  // views::ViewObserver:
  void OnViewBoundsChanged(views::View* observed_view) override;

  const BelongsOverCallback belongs_over_;
  const base::RepeatingClosure show_here_;
  // Empty until the copy of the page arrives, or when it fails.
  gfx::ImageSkia image_;
  base::CallbackListSubscription attached_subscription_;
  base::ScopedObservation<views::View, views::ViewObserver>
      web_view_observation_{this};
  base::WeakPtrFactory<SpacePageStill> weak_factory_{this};
};

}  // namespace spaces

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_SPACE_PAGE_STILL_H_
