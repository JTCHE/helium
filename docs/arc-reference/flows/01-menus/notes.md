# Menu bar dump (Arc, 2026-12-19)
Files: `menubar.txt` (raw, System Events, every menu and submenu), `menubar-decoded.txt` (same, with the shortcut decoded after `=>`), `dump.js` (script).
Decoding: AXMenuItemCmdModifiers bit 0 = Shift, bit 1 = Option, bit 2 = Control, bit 3 = no Cmd. Cmd is on by default.
Caveat: the decoded shortcuts for Show Sidebar, Pin/Unpin and Spaces look odd (Ctrl-only); verify against Help > Essential Keyboard Shortcuts (see 03-shortcuts-help).
Menus: Arc, File, Edit, View, Spaces, Tabs, Archive, Extensions, Window, Help.
Notes:
- File: New Tab, New Window, Blank Window, New Incognito Window, New Little Arc Window, Restore Last Closed Tab, Open Command Bar, New Profile, New Easel, Capture (+ Full Page, Portrait), Save Page As.
- Edit: "Undo Archive Tab" is the undo label after an auto-archive. Copy URL, Copy URL as Markdown, Copy URL as Quote.
- View: Appearance (Automatic/Light/Dark, applies to Websites, Easels, Notes), Show Sidebar, Show Toolbar, Collapse Pinned Tabs, Split View items (Add, Close pane, Separate Page, Expand Current Split), Cast, Developer submenu.
- Spaces: New Space, Edit Theme, Rename Space, Change Profile, Next/Previous Space, one item per space with a shortcut, Manage Spaces.
- Tabs: New Tab, Pin/Unpin, New Folder, Next/Previous Tab, Reveal Tab in Sidebar, Clear (label shows the group name, here "Clear Today"), Reset all tabs in this Space.
- Archive: Go Back/Forward, View History, View Archive, Clear Archive.
- Extensions: each installed extension, Add Extension, Manage Extensions.
- Window: Library, Downloads, Easels, Media, Boosts, window tiling, Stay On Top.
- Help: Getting Started, Essential Keyboard Shortcuts, Export Arc Notes, Restore Data, Troubleshooting (Task Manager, Reveal Arc Data, Copy Arc Info).
- Arc: "Update Available" row, Export Data, Import from Another Browser, Sign Out.
- A red banner at the bottom of the window says Arc is being shut down: "Move to Dia", "Learn more".
