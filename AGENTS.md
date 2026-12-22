# Agent guide

Read this before you change Helium's UI, in particular spaces (`chromium/chrome/browser/ui/spaces/`, `chromium/chrome/browser/ui/views/frame/space_*`, `chromium/chrome/browser/ui/views/tabs/vertical/space_*`).

## Product principles

Spaces follow Arc. When a behaviour is in doubt, do what Arc does. The archive of Arc's behaviour (screenshots plus notes, made before Arc shut down) is the reference. Read it before you design a feature. It lives in `docs/arc-reference/`: `flows/` (one folder per flow, numbered screenshots and `notes.md`, listed in `flows/INDEX.md`), `help-center/` (Arc's help articles as markdown) and `spaces/arc-spaces-notes.md` (spaces, windows, Ctrl+N, Ctrl+Tab, icon picker).

1. **Spaces are the core model.** A space is a first-class object with an id, saved in Local State (`helium.spaces`). Windows are views of the spaces. Every window shows the same spaces and the same tabs. Never build a feature on the window first and fit spaces in afterwards.
2. **An interaction in progress pins its context.** While the user is in the middle of something, nothing it depends on may hide, collapse, move, re-layout, re-order, switch space or window, lose focus, or close by itself. "Something" includes:
   - an open menu, picker or bubble;
   - a rename field;
   - a drag;
   - a hover peek;
   - the command bar.

   When the interaction ends (a pick, Escape, a click away), undo every temporary state it caused. For example, the hover sidebar collapses again if the pointer has left, and focus returns to the page.

   The test: *does anything change that the user did not ask for, while they are still doing something?*

   Implement such rules once, centrally, not as a lock per feature. Example: `VerticalTabStripRegionView::HasInteractionInSidebar()` keeps a hover-opened sidebar open while any menu, any bubble anchored in it, or focus inside it is open.
3. **Little things matter most.** A user meets a flow as a sequence of states, not only as its end state. Check the in-between states: hover, open, typing, closing, and what happens when a background event lands mid-flow. Examples of background events:
   - a tab finishes loading;
   - a background tab opens;
   - the other window syncs;
   - the window resizes.
4. **Place tells what a thing is.** Every part of the sidebar keeps its place in the order, in every state: open, rail and peek, one tab and many, a short window and a tall one. Things of different kinds never sit in one even row or column, or the user takes one for the other (space marks right under the tabs read as tabs). Nothing moves under the pointer when a state changes. Test: `sidebar_layout` in the probe suite checks the sidebar as a whole.
5. **A reported annoyance becomes a rule.** When the owner reports one, name the general principle behind it and add it to this list. Fix it in one central place, and cover it with a test.

## Design

- Corners nest: inner radius = outer radius - padding.
- Optical alignment over box alignment.
- Spacing follows the hierarchy.
- An accent colour is rare.
- No helper text that repeats the label.

## Testing

- Never drive the owner's mouse or keyboard, and never take focus. Tests run on a hidden Windows desktop, with input sent as:
  - window messages;
  - UI DevTools synthetic events (`--enable-ui-devtools`);
  - the DevTools protocol (`--remote-debugging-port`).
- Use stub data on the test profile, never the owner's profile.
- A UI change is done only when a test covers it, and a screenshot of each state has been looked at.
- Traps of the hidden desktop (the browser is right, the test is wrong):
  - When a page holds focus, a synthetic key sent to the window skips the browser's shortcuts. Real keys pass through the page and reach them. Open windows and tabs through menus or the DevTools protocol, or send keys before any click into a page.
  - A page may report `document.visibilityState` wrongly. Read the shown tab from the window title.
  - A popup (menu, bubble) takes keys only after `WM_ACTIVATE` and `WM_SETFOCUS`. A key that closes a popup leaves its release with no target: send the press alone.
  - A test that crashes leaves its browser running, and the next run cannot reuse the profile. Kill only that test's processes.

## Source layout

- `chromium/` here is copied into the build tree (`build/src`); it is not linked. Edit here, copy to the build tree, and before a commit check that both match (`cmp` per file). An edit made only in the build tree is lost.
