// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#include "chrome/browser/ui/views/frame/browser_view_host.h"

#include <algorithm>
#include <utility>
#include <vector>

#include "base/check.h"
#include "base/functional/bind.h"
#include "base/task/sequenced_task_runner.h"
#include "chrome/browser/lifetime/browser_shutdown.h"
#include "chrome/browser/ui/browser_window/public/browser_window_interface.h"
#include "chrome/browser/ui/tabs/tab_strip_model.h"
#include "chrome/browser/ui/unload_controller.h"
#include "chrome/browser/ui/views/frame/browser_view.h"
#include "chrome/browser/ui/views/frame/browser_widget.h"

BrowserViewHost::BrowserViewHost(BrowserWidget& browser_widget,
                                 std::unique_ptr<BrowserView> browser_view)
    : views::ClientView(nullptr, nullptr), browser_widget_(browser_widget) {
  AddChildView(std::move(browser_view));
}

BrowserViewHost::~BrowserViewHost() = default;

std::vector<BrowserView*> BrowserViewHost::GetBrowserViews() const {
  std::vector<BrowserView*> browser_views;
  for (views::View* child : children()) {
    browser_views.push_back(static_cast<BrowserView*>(child));
  }
  return browser_views;
}

void BrowserViewHost::AddBrowserView(
    std::unique_ptr<BrowserView> browser_view) {
  browser_view->SetVisible(false);
  // Sizing the hidden space lays it out now, so that its tabs have their size
  // before the space is first shown, such as tabs that session restore loads
  // into it.
  AddChildView(std::move(browser_view))->SetBoundsRect(GetLocalBounds());
}

std::unique_ptr<BrowserView> BrowserViewHost::RemoveBrowserView(
    BrowserView* browser_view) {
  return RemoveChildViewT(browser_view);
}

void BrowserViewHost::ShowBrowserView(BrowserView* browser_view) {
  CHECK_EQ(browser_view->parent(), this);
  for (views::View* child : children()) {
    child->SetVisible(child == browser_view);
  }
  InvalidateLayout();
}

views::WidgetDelegate* BrowserViewHost::active_delegate() const {
  return browser_widget_->browser_view();
}

views::WidgetDelegate* BrowserViewHost::window_delegate() const {
  return browser_widget_->window_browser_view();
}

views::ClientView* BrowserViewHost::active_client_view() const {
  return browser_widget_->browser_view();
}

void BrowserViewHost::OnWidgetMove() {
  active_delegate()->OnWidgetMove();
}

views::View* BrowserViewHost::GetInitiallyFocusedView() {
  return active_delegate()->GetInitiallyFocusedView();
}

bool BrowserViewHost::CanResize() const {
  return active_delegate()->CanResize();
}

bool BrowserViewHost::CanFullscreen() const {
  return active_delegate()->CanFullscreen();
}

bool BrowserViewHost::CanMaximize() const {
  return active_delegate()->CanMaximize();
}

bool BrowserViewHost::CanMinimize() const {
  return active_delegate()->CanMinimize();
}

bool BrowserViewHost::CanActivate() const {
  return active_delegate()->CanActivate();
}

std::u16string BrowserViewHost::GetAccessibleWindowTitle() const {
  return active_delegate()->GetAccessibleWindowTitle();
}

std::u16string BrowserViewHost::GetWindowTitle() const {
  return active_delegate()->GetWindowTitle();
}

bool BrowserViewHost::ShouldShowWindowTitle() const {
  return active_delegate()->ShouldShowWindowTitle();
}

bool BrowserViewHost::ShouldShowCloseButton() const {
  return active_delegate()->ShouldShowCloseButton();
}

ui::ImageModel BrowserViewHost::GetWindowAppIcon() {
  return window_delegate()->GetWindowAppIcon();
}

ui::ImageModel BrowserViewHost::GetWindowIcon() {
  return window_delegate()->GetWindowIcon();
}

bool BrowserViewHost::ShouldShowWindowIcon() const {
  return active_delegate()->ShouldShowWindowIcon();
}

bool BrowserViewHost::ExecuteWindowsCommand(int command_id) {
  return active_delegate()->ExecuteWindowsCommand(command_id);
}

std::string BrowserViewHost::GetWindowName() const {
  return active_delegate()->GetWindowName();
}

bool BrowserViewHost::ShouldSaveWindowPlacement() const {
  return active_delegate()->ShouldSaveWindowPlacement();
}

void BrowserViewHost::SaveWindowPlacement(
    const gfx::Rect& bounds,
    ui::mojom::WindowShowState show_state) {
  // Every space shares the window, so every browser remembers its placement.
  for (BrowserView* browser_view : GetBrowserViews()) {
    static_cast<views::WidgetDelegate*>(browser_view)
        ->SaveWindowPlacement(bounds, show_state);
  }
}

bool BrowserViewHost::GetSavedWindowPlacement(
    const views::Widget* widget,
    gfx::Rect* bounds,
    ui::mojom::WindowShowState* show_state) const {
  return active_delegate()->GetSavedWindowPlacement(widget, bounds,
                                                    show_state);
}

void BrowserViewHost::OnWindowBeginUserBoundsChange() {
  active_delegate()->OnWindowBeginUserBoundsChange();
}

void BrowserViewHost::OnWindowEndUserBoundsChange() {
  active_delegate()->OnWindowEndUserBoundsChange();
}

views::Widget* BrowserViewHost::GetWidget() {
  return View::GetWidget();
}

const views::Widget* BrowserViewHost::GetWidget() const {
  return View::GetWidget();
}

views::View* BrowserViewHost::GetContentsView() {
  return active_delegate()->GetContentsView();
}

views::ClientView* BrowserViewHost::CreateClientView(views::Widget* widget) {
  return this;
}

std::unique_ptr<views::View> BrowserViewHost::CreateOverlayView() {
  return active_delegate()->CreateOverlayView();
}

void BrowserViewHost::GetAccessiblePanes(std::vector<views::View*>* panes) {
  active_delegate()->GetAccessiblePanes(panes);
}

bool BrowserViewHost::ShouldDescendIntoChildForEventHandling(
    gfx::NativeView child,
    const gfx::Point& location) {
  return active_delegate()->ShouldDescendIntoChildForEventHandling(child,
                                                                   location);
}

bool BrowserViewHost::RotatePaneFocusFromView(views::View* focused_view,
                                              bool forward,
                                              bool enable_wrapping) {
  return active_delegate()->RotatePaneFocusFromView(focused_view, forward,
                                                    enable_wrapping);
}

views::CloseRequestResult BrowserViewHost::OnWindowCloseRequested() {
  // The window closes with every space in it, so every browser has to agree.
  // The spaces with a page that may ask to stay go first, and no other space
  // closes until they answered: a Cancel keeps the window and its other spaces.
  if (AskBeforeClose()) {
    return views::CloseRequestResult::kCannotClose;
  }
  std::vector<BrowserView*> browser_views = GetBrowserViews();
  std::ranges::stable_partition(browser_views, [](BrowserView* browser_view) {
    return UnloadController::From(browser_view->browser())
               ->GetBrowserClosingStatus() !=
           BrowserWindowInterface::ClosingStatus::kPermitted;
  });
  views::CloseRequestResult result = views::CloseRequestResult::kCanClose;
  for (BrowserView* browser_view : browser_views) {
    if (static_cast<views::ClientView*>(browser_view)
            ->OnWindowCloseRequested() ==
        views::CloseRequestResult::kCannotClose) {
      result = views::CloseRequestResult::kCannotClose;
      TabStripModel* const tab_strip =
          browser_view->browser()->GetTabStripModel();
      if (!tab_strip->empty() && !tab_strip->closing_all()) {
        // It waits for an answer, and closes the window again once it has it.
        return result;
      }
    }
  }
  return result;
}

bool BrowserViewHost::AskBeforeClose() {
  if (browser_shutdown::IsTryingToQuit()) {
    return false;
  }
  if (asked_space_ && UnloadController::From(asked_space_.get())
                          ->is_attempting_to_close_browser()) {
    return true;
  }
  const std::vector<BrowserView*> browser_views = GetBrowserViews();
  if (browser_views.size() < 2) {
    return false;
  }
  // The questions to the pages below skip the warnings of the browser, as for
  // downloads, so those come first. The shown space warns for the window.
  BrowserWindowInterface* const shown_space =
      browser_widget_->browser_view()->browser();
  std::vector<BrowserWindowInterface*> other_spaces;
  for (BrowserView* browser_view : browser_views) {
    if (browser_view->browser() != shown_space) {
      other_spaces.push_back(browser_view->browser());
    }
  }
  if (UnloadController::From(shown_space)
          ->MaybeWarnBeforeClosingWindow(
              base::BindOnce(
                  [](base::WeakPtr<BrowserViewHost> host,
                     UnloadController::WarnBeforeClosingResult result) {
                    if (host && result == UnloadController::
                                              WarnBeforeClosingResult::
                                                  kOkToClose) {
                      host->CloseSoon();
                    }
                  },
                  weak_factory_.GetWeakPtr()),
              other_spaces) ==
      UnloadController::WarnBeforeClosingResult::kDoNotClose) {
    return true;
  }
  for (BrowserView* browser_view : browser_views) {
    BrowserWindowInterface* const space = browser_view->browser();
    asked_space_ = space->GetWeakPtr();
    if (UnloadController::From(space)->RunBeforeUnloadForShutdown(
            /*skip_beforeunload=*/false,
            base::BindRepeating(&BrowserViewHost::OnSpaceAnswered,
                                weak_factory_.GetWeakPtr()))) {
      return true;
    }
  }
  asked_space_.reset();
  return false;
}

void BrowserViewHost::OnSpaceAnswered(bool proceed) {
  // The reset of the other spaces below reports a cancel for each.
  if (!asked_space_) {
    return;
  }
  asked_space_.reset();
  if (proceed) {
    CloseSoon();
    return;
  }
  for (BrowserView* browser_view : GetBrowserViews()) {
    UnloadController::From(browser_view->browser())
        ->ResetBeforeUnloadForShutdown();
  }
}

void BrowserViewHost::CloseSoon() {
  // Posted: the space that answered is still in its own close code.
  base::SequencedTaskRunner::GetCurrentDefault()->PostTask(
      FROM_HERE, base::BindOnce(
                     [](base::WeakPtr<BrowserViewHost> host) {
                       if (host && host->GetWidget()) {
                         host->GetWidget()->Close();
                       }
                     },
                     weak_factory_.GetWeakPtr()));
}

int BrowserViewHost::NonClientHitTest(const gfx::Point& point) {
  gfx::Point point_in_browser_view(point);
  views::View::ConvertPointToTarget(this, active_client_view(),
                                    &point_in_browser_view);
  return active_client_view()->NonClientHitTest(point_in_browser_view);
}

gfx::Size BrowserViewHost::GetMinimumSize() const {
  return active_client_view()->GetMinimumSize();
}

void BrowserViewHost::Layout(PassKey) {
  for (views::View* child : children()) {
    child->SetBoundsRect(GetLocalBounds());
  }
}

void BrowserViewHost::ViewHierarchyChanged(
    const views::ViewHierarchyChangedDetails& details) {
  // The BrowserViews are the contents, so there is no contents view for
  // views::ClientView::ViewHierarchyChanged() to add.
}
