// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_FRAME_BROWSER_VIEW_HOST_H_
#define CHROME_BROWSER_UI_VIEWS_FRAME_BROWSER_VIEW_HOST_H_

#include <memory>
#include <string>
#include <vector>

#include "base/memory/raw_ref.h"
#include "base/memory/weak_ptr.h"
#include "ui/views/widget/widget_delegate.h"
#include "ui/views/window/client_view.h"

class BrowserView;
class BrowserWidget;
class BrowserWindowInterface;

// The client view and widget delegate of a browser window. It holds the
// BrowserView of every browser that shares the window, one per space, and
// shows only the active one. Every widget delegate and client view call goes
// to the active BrowserView, so the window looks and behaves like a window
// of the browser in the active space.
class BrowserViewHost : public views::WidgetDelegate, public views::ClientView {
 public:
  BrowserViewHost(BrowserWidget& browser_widget,
                  std::unique_ptr<BrowserView> browser_view);
  BrowserViewHost(const BrowserViewHost&) = delete;
  BrowserViewHost& operator=(const BrowserViewHost&) = delete;
  ~BrowserViewHost() override;

  // Every hosted BrowserView, in the order they were added.
  std::vector<BrowserView*> GetBrowserViews() const;

  // Adds a hidden BrowserView.
  void AddBrowserView(std::unique_ptr<BrowserView> browser_view);
  std::unique_ptr<BrowserView> RemoveBrowserView(BrowserView* browser_view);

  // Shows `browser_view` and hides the others.
  void ShowBrowserView(BrowserView* browser_view);

  // views::WidgetDelegate:
  void OnWidgetMove() override;
  views::View* GetInitiallyFocusedView() override;
  bool CanResize() const override;
  bool CanFullscreen() const override;
  bool CanMaximize() const override;
  bool CanMinimize() const override;
  bool CanActivate() const override;
  std::u16string GetAccessibleWindowTitle() const override;
  std::u16string GetWindowTitle() const override;
  bool ShouldShowWindowTitle() const override;
  bool ShouldShowCloseButton() const override;
  ui::ImageModel GetWindowAppIcon() override;
  ui::ImageModel GetWindowIcon() override;
  bool ShouldShowWindowIcon() const override;
  bool ExecuteWindowsCommand(int command_id) override;
  std::string GetWindowName() const override;
  bool ShouldSaveWindowPlacement() const override;
  void SaveWindowPlacement(const gfx::Rect& bounds,
                           ui::mojom::WindowShowState show_state) override;
  bool GetSavedWindowPlacement(
      const views::Widget* widget,
      gfx::Rect* bounds,
      ui::mojom::WindowShowState* show_state) const override;
  void OnWindowBeginUserBoundsChange() override;
  void OnWindowEndUserBoundsChange() override;
  views::Widget* GetWidget() override;
  const views::Widget* GetWidget() const override;
  views::View* GetContentsView() override;
  views::ClientView* CreateClientView(views::Widget* widget) override;
  std::unique_ptr<views::View> CreateOverlayView() override;
  void GetAccessiblePanes(std::vector<views::View*>* panes) override;
  bool ShouldDescendIntoChildForEventHandling(
      gfx::NativeView child,
      const gfx::Point& location) override;
  bool RotatePaneFocusFromView(views::View* focused_view,
                               bool forward,
                               bool enable_wrapping) override;

  // views::ClientView:
  views::CloseRequestResult OnWindowCloseRequested() override;
  int NonClientHitTest(const gfx::Point& point) override;
  gfx::Size GetMinimumSize() const override;
  void Layout(PassKey) override;
  void ViewHierarchyChanged(
      const views::ViewHierarchyChangedDetails& details) override;

 private:
  // The active BrowserView, seen through the interface that is being
  // forwarded, so that calls dispatch to BrowserView's overrides.
  views::WidgetDelegate* active_delegate() const;
  // The BrowserView that gives the window its icon, see
  // BrowserWidget::window_browser_view().
  views::WidgetDelegate* window_delegate() const;
  views::ClientView* active_client_view() const;

  // Asks the spaces with a page that may want to stay, one after the other,
  // before any space closes. Returns whether an answer is still to come; the
  // window closes again once it is there.
  bool AskBeforeClose();
  // The answer of the space that was asked: a cancel keeps every space.
  void OnSpaceAnswered(bool proceed);
  void CloseSoon();

  const raw_ref<BrowserWidget> browser_widget_;
  // The space whose answer is awaited.
  base::WeakPtr<BrowserWindowInterface> asked_space_;
  base::WeakPtrFactory<BrowserViewHost> weak_factory_{this};
};

#endif  // CHROME_BROWSER_UI_VIEWS_FRAME_BROWSER_VIEW_HOST_H_
