// Copyright 2026 The Helium Authors
// You can use, redistribute, and/or modify this source code under
// the terms of the GPL-3.0 license that can be found in the LICENSE file.

#ifndef CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_HEADER_VIEW_H_
#define CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_HEADER_VIEW_H_

#include <memory>

#include "base/callback_list.h"
#include "base/memory/raw_ptr.h"
#include "ui/base/metadata/metadata_header_macros.h"
#include "ui/events/event_handler.h"
#include "ui/views/context_menu_controller.h"
#include "ui/views/controls/textfield/textfield_controller.h"
#include "ui/views/focus/focus_manager.h"
#include "ui/views/view.h"
#include "ui/views/view_observer.h"

class BrowserWindowInterface;
class SpaceMenu;

namespace ui {
class Event;
}  // namespace ui

namespace views {
class Button;
class Textfield;
}  // namespace views

// The header of a space, between the pinned tabs and the other tabs: its icon,
// which opens its icon picker, its name, which is edited in place, a button
// for its color picker and a button for its menu, which also sets its
// profile.
class SpaceHeaderView : public views::View,
                        public views::TextfieldController,
                        public views::ContextMenuController,
                        public views::FocusChangeListener,
                        public views::ViewObserver {
  METADATA_HEADER(SpaceHeaderView, views::View)

 public:
  explicit SpaceHeaderView(BrowserWindowInterface* space);
  SpaceHeaderView(const SpaceHeaderView&) = delete;
  SpaceHeaderView& operator=(const SpaceHeaderView&) = delete;
  ~SpaceHeaderView() override;

  // Puts the name of `space` in edit mode with all of it selected, as for a
  // new space. Returns false if the space shows no header.
  static bool StartRenaming(BrowserWindowInterface* space);
  // Starts the rename of a new space. A name kept with Enter goes on to the
  // icon picker, so a new space gets told apart from the others at once.
  static bool StartNaming(BrowserWindowInterface* space);

  // Shows the current name of `space` in its header, as after a restore.
  static void UpdateName(BrowserWindowInterface* space);

  // Brings the marks of the space bar of `space` in line with the spaces of its
  // window, as after a reorder in another window.
  static void UpdateSpaceBar(BrowserWindowInterface* space);

  // Opens the color picker of `space` at its header. Returns false if the
  // space shows no header.
  static bool ShowColorPicker(BrowserWindowInterface* space);
  static bool ShowIconPicker(BrowserWindowInterface* space);

  // True while the user is busy with the header: the pointer is over it, the
  // focus is in it, or its menu or one of its pickers is open.
  bool GetActive() const;

  // views::View:
  void AddedToWidget() override;
  void RemovedFromWidget() override;
  void OnMouseEntered(const ui::MouseEvent& event) override;
  void OnMouseExited(const ui::MouseEvent& event) override;
  bool OnMousePressed(const ui::MouseEvent& event) override;
  void OnPaint(gfx::Canvas* canvas) override;
  void OnThemeChanged() override;
  gfx::Size CalculatePreferredSize(
      const views::SizeBounds& available_size) const override;

 private:
  // While the name is edited, a press anywhere else in the window keeps the
  // name and leaves edit mode.
  void SetWatchingClicks(bool watching);
  void OnPressInWindow(const gfx::Point& point_in_screen);

  // views::TextfieldController:
  bool HandleKeyEvent(views::Textfield* sender,
                      const ui::KeyEvent& key_event) override;
  void OnAfterUserAction(views::Textfield* sender) override;

  // views::ViewObserver:
  void OnViewFocused(views::View* observed_view) override;
  void OnViewBlurred(views::View* observed_view) override;
  void OnViewBoundsChanged(views::View* observed_view) override;

  // views::FocusChangeListener:
  void OnDidChangeFocus(views::View* focused_before,
                        views::View* focused_now) override;

  // views::ContextMenuController:
  void ShowContextMenuForViewImpl(
      views::View* source,
      const gfx::Point& point,
      ui::mojom::MenuSourceType source_type) override;

  // Shows the name the space has now.
  void Update();
  // The buttons show while the header is active. At rest they are transparent,
  // not hidden, so the keyboard still reaches them.
  void UpdateButtonsVisibility();
  // Saves the edited name; an empty name gives back the default name.
  void CommitName();
  // Leaves edit mode by focusing the page.
  void FocusPage();

  void OnIconPressed();
  void OnColorPressed();
  void OnMenuPressed(const ui::Event& event);

  const raw_ptr<BrowserWindowInterface> space_;
  raw_ptr<views::Textfield> name_ = nullptr;
  raw_ptr<views::Button> icon_button_ = nullptr;
  raw_ptr<views::Button> color_button_ = nullptr;
  raw_ptr<views::Button> menu_button_ = nullptr;

  // Opens the pickers below the header.
  std::unique_ptr<SpaceMenu> picker_menu_;
  std::unique_ptr<SpaceMenu> menu_;
  std::unique_ptr<SpaceMenu> sidebar_menu_;
  base::CallbackListSubscription theme_subscription_;
  // Set while the name is edited.
  std::unique_ptr<ui::EventHandler> click_watcher_;
  // Escape leaves edit mode without saving the name.
  bool reverting_ = false;
  // Kept from the enter and exit events, which also come from accessibility
  // tools that do not move the pointer.
  bool hovered_ = false;
  // Set while a new space is named: Enter then opens the icon picker.
  bool pick_icon_after_naming_ = false;
};

#endif  // CHROME_BROWSER_UI_VIEWS_TABS_VERTICAL_SPACE_HEADER_VIEW_H_
