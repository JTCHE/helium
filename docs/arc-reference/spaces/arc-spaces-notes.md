# Arc spaces: what the video shows

Source: https://www.youtube.com/watch?v=kVZZv1ygNP8 (transcript.txt, frames/ and sheet-*.png in this folder).

## Sidebar, top to bottom (0:44, 2:18, 3:22)
1. Window controls, sidebar toggle, back, forward, reload, history.
2. Address field ("Search or Enter URL...").
3. Favorites: a row of big square icon tiles. Global: shared by every space of the profile (4:06, 4:14: they change with the profile).
4. Space header: [icon] [space name]. On hover or while editing: [profile pill "☺ Default"] [pencil: color] [⋯]. (2:18, 2:56)
5. Space pinned tabs and folders: belong to this space only (3:07 "pinning tabs that won't appear in any of my other spaces").
6. Divider row "+ New Tab" (with "↓ Clear" on the right to clear the unpinned tabs).
7. Unpinned (today) tabs.
8. Bottom bar: library button on the left, one icon per space in the middle (emoji or icon; a space without an icon shows a dot), "+" on the right. (2:18)

## Creating a space: four ways (1:54 to 2:18)
- "+" at the bottom right: menu New Space / New Folder / New Easel / New Note / New Boost / New Tab. (2:00)
- Right-click the sidebar: Space Options ▸ / New Space... / New Folder / New Easel / New Note / New Tab... (2:04)
  - Space Options ▸: Change Icon ▸, Theme..., Profile ▸, Turn "X" into Folder ▸, Manage Spaces..., Delete Space. (2:06)
- macOS menu bar Spaces ▸ New Space... (2:10). Not on Windows.
- Swipe the sidebar past the last space: a "+" circle appears at the edge and fills up; let go and the space is created. (2:12 to 2:16)

## A new space (2:18 to 2:34)
- Name "Space N" (N = its number: the fourth space is "Space 4"). The name field is in edit mode with the caret in it.
- Icon box is dashed and empty. Profile pill shows the profile name. Pencil and ⋯ are visible.
- No tabs: the space is empty, only "+ New Tab". The content area is empty and shows the space color.
- Generic color.
- Typing renames it (2:34 "Apt R"). Enter or click away leaves edit mode; then the header shows only icon and name (2:46).

## Icon picker (2:36 to 2:44)
- Click the dashed icon box: popover with a segmented control Icon | Emoji.
- Icon: grid of 8 columns of monochrome glyphs. Emoji: search field and emoji grid, category bar at the bottom; a trash button removes the icon.
- The picked icon shows in the header and in the bottom bar.

## Color (2:48 to 3:02)
- The pencil opens the theme picker under the header. Picking a color recolors the whole window live.

## Pins (3:07 to 3:30)
- Pinned tabs and folders of a space sit between its header and "+ New Tab".
- Favorites (top tiles) are global per profile.

## States (studied 2026-12-16 from frames, sheet-bar.png, sheet-pins.png, sheet-sidebar.png)
### Bottom bar
- One glyph per space: its icon or emoji; a space without an icon shows a small gray dot (about 6 px). Never letters, never names.
- Active space: glyph at full color and opacity. No chip or fill behind it.
- Other spaces: the same glyph, faded (about 35% opacity, monochrome look).
- Hover: a soft rounded fill under the glyph, and a tooltip with the space name ("Staff Only").
- "+" at the right at full contrast, no chip at rest; hover gives the same soft fill.
- Glyphs about 16 px, pitch about 28 px.
### Space header
- Rest: icon and name only. Name semibold, muted color (theme foreground at about 50%), same size as the tab titles.
- Hover: rounded row fill, plus profile pill, pencil (color), "⋯" on the right.
- New space or editing: an empty icon shows as a dashed rounded square; name field with caret.
- The name is not a form field at rest: no field box, no I-beam until editing.
### Separator
- Only between the space's pinned tabs and its unpinned tabs, and only when there are unpinned tabs. With none, there is no line: "+ New Tab" follows the pins directly.
- Very faint (foreground at about 10%), inset to the tab content; "↓ Clear" at its right end clears the unpinned tabs.

## Live Arc on the Mac (2026-12-16, current Arc; captures in live/)
Drive it: `ssh mac`, `cliclick m:/c:/rc:` (points), `screencapture -x -R120,125,260,1015` for the sidebar, System Events for the menu bar (Spaces ▸ New Space…).
- Header rest: icon + name. No icon: the name alone, starting on the icon column; no dot, no placeholder. Name muted (like inactive tab text), semibold, tab-title size.
- Header hover: soft rounded row fill, "⋯" at the right. With pinned items the icon turns into a chevron that folds the pins. No profile pill or pencil in the header in this version (the color is "Edit Theme Color…" in the menu).
- Separator: only when the space has unpinned tabs; faint line (about 7% white on the dark theme) from the icon column to the right; "↓ Clear" at its end on hover. No unpinned tabs: no line.
- Bar: library button left, spaces centered, "+" right. Icon (emoji) or a dot for a space without one. Active: full strength. Others: faded and gray. Hover: rounded chip + tooltip "Name [☺ Profile] [^ N]". "+" turns into "×" while its menu is open.
- New space (Spaces ▸ New Space…): a form in the sidebar: "Create a Space", name field with a dashed "+" icon box, Profile dropdown, "Choose a Theme", "Create Space" (disabled until a name is typed), "Cancel". The new space shows as a dot in the bar at once.
- Space menu (right-click a bar glyph): Change Space Icon…, Rename Space…, Edit Theme Color…, Set Profile ›, — New Folder, Live Folders ›, — Share Space…, Export into Folder ›, — Manage Spaces…, — Delete Space (no confirmation).

## Command bar, live Arc 2026-12-17 (live/command-bar/)
- Sidebar top keeps a compact URL field: domain only at rest ("example.com"), placeholder "Search or Enter URL..." when the space has no tab.
- Cmd+T: a floating panel over the content area, centered horizontally, its top at about one third of the content height; width about 56% of the content width. Light surface, rounded corners, soft shadow. The page stays visible around it (no dimming).
  - Row 1: search glyph + field, placeholder "Search or Enter URL...".
  - Then up to 5 suggestion rows: favicon, title, and for open tabs "Switch to Tab" + an arrow box on the right. The first row is selected (filled gray).
  - While the panel is open, "+ New Tab" in the sidebar shows as hovered/selected.
  - No tab exists until a result is chosen.
- Typing: inline completion selected after the typed text ("git|hub.com"), right side hint "Search GitHub [Tab]" for a site search.
- Cmd+L on a page: the same panel, the field holds the full URL ("https://example.com/") selected, first row is the current page.
- Escape closes the panel and changes nothing.
- Cmd+W on the last unpinned tab: the space shows its first favorite/pinned tab; with none, the space is empty (no tab, plain content area).

## Command bar, live Arc on the Mac (2026-12-17)

Captures: E:\src\logs\arc-video\live\command-bar (01–11, `-small` copies at 1/3).

Geometry (points; the Mac is 2x):
- Width is fixed at about 765 pt. It shrinks only when the window is too narrow: a 900 pt window gets a 740 pt bar. It is centered on the whole window, not on the page.
- The top edge sits about 168 pt above the window's vertical center, in both window sizes.
- Input row is about 64 pt high: an icon, then 18 pt text. The placeholder is "Search or Enter URL...". Below it runs a thin inset separator.
- Result rows: 50 pt pitch with a 46 pt rounded highlight inset about 4 pt; 16 pt icon; title in medium weight, then " — domain" in grey.
- Always 5 result rows. The selected row is a solid grey fill with white text.
- Outer corner radius about 12 pt; soft shadow; the page is not dimmed; nothing else in the window changes.

Content:
- Empty (Cmd+T): 4 open tabs, each with "Switch to Tab →" on the right, then "Contact the Team" (a command).
- Cmd+L: the current URL, selected. The rows show the current page first, then recent tabs and history.
- Typing "you": the top domain completes inline ("you|tube.com"), and "Search YouTube [Tab]" shows on the right of the input. The input icon becomes the favicon of the top match. Rows: top site, "you" search, history rows as "Title — domain".
- Commands match by name and show their shortcut as keycaps on the right:
  - "copy": Copy ⌘C, Copy URL ⇧⌘C, New Window ⌘N, Copy URL as Markdown ⌥⇧⌘C.
  - "settings": Settings, with a gear icon. The input icon becomes a gear.
  - "space": Manage Spaces…
- Extensions: "extension" lists "Extension [icon] uBlock Origin Lite" rows, one per installed extension, plus New Boost.
- Folders: "films" gives "Open  Perso / Films" and "Pin to  Perso / Films" (path chips).

Helium gaps (owner's report and this study):
1. Zen title bar shows while typing in the bar. Arc never reveals chrome.
2. Width and shape: Helium is 56% of the page (420–760) with short rows. Arc is a fixed ~765 with 50 pt rows and a 64 pt input.
3. Tab search misses tabs of the other space's profile (YouTube).
4. Empty state shows no rows. Arc shows 5: open tabs and commands.
5. No commands: settings, extensions, copy URL, new window, spaces, with their shortcuts.
6. No inline completion hint "Search X [Tab]" on the right of the input.

## New window (Cmd+N), studied live 2026-12-19

Captures: live/arc-new-window.png, arc-after-tab.png, arc-same-tab.png, arc-other-window-sidebar.png.
State dumps: arc-state-before.txt, arc-state-new-window.txt, arc-state-after-tab.txt (script: arc_state.sh).

- Cmd+N opens a second window with the SAME spaces (Perso, dev, school) and the SAME tabs:
  favorites (topApp), pinned folders and today tabs. It is a second view of one model, not a copy.
- The new window opens in the space of the window it came from, with the command bar open
  ("Search or Enter URL...", open tabs listed with "Switch to Tab") and no tab selected.
- A tab opened in one window appears at once in the other window's sidebar (same space).
- Closing a tab in one window closes it in every window.
- Each window has its own active space: switching space in one leaves the other where it was.
- Each window has its own active tab. When both select the same tab, the window that selected it
  last gets the live page; the other keeps showing a dimmed still of it.
- Closing every window keeps all spaces and tabs; Cmd+N brings them back.

## Space icon picker, live 2026-12-19 (live/arc-icon-picker*.png)

- Right-click the space header: Change Space Icon..., Rename Space..., Edit Theme Color..., Set Profile >,
  New Folder, Live Folders >, Share Space..., Export into Folder >, Manage Spaces..., Delete Space.
- "Change Space Icon..." opens a popover under the header with a segmented control "Emoji | Icon"
  (Emoji selected by default) and a trash button (no icon).
- Emoji tab: search field (focused, blue ring), an 8-column grid of colour emoji at about 28 pt
  cells, the current emoji on a grey rounded fill, and a category bar at the bottom (smileys,
  nature, food, activity, travel, objects, symbols, flags) that scrolls the grid.
- The chosen emoji shows in colour before the space name in the header and in the bottom bar.

## Ctrl+Tab, live Arc 2026-12-19 (live/ctrl-tab-*.png)
- Ctrl+Tab cycles in most-recently-used order; no switcher overlay appears, the tab just changes.
- Cmd+click a link: the tab opens in the background. The first Ctrl+Tab goes to it; a second press goes back.
- Two background tabs (Chrome, then Edge): first press goes to Edge (the newest), the next press to Chrome.
  An unvisited tab counts from when it opened, ahead of pages shown before it opened.
