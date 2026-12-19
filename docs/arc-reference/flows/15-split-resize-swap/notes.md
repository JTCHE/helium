# Split View resize and swap
Opened with Ctrl+Shift+= (keystroke "=" with control+shift). Closed again; start state restored.
- Result (shot 01): two panes side by side; the sidebar shows ONE row with two halves, each with a favicon and a short title ("Exampl...").
- Each pane has a thin header: back, forward, reload, address, close X. The active pane header also shows extension icons and a split icon.
- Divider: a short grey grip at x 1082, y 521 between the panes. The cursor changes to a resize cursor over it.
- Resize by drag: NOT recorded. cliclick drags (dd/dm/du, slow and fast) and CGEvent drags (swift) both did nothing. Not proven that Arc has no resize; the tool failed.
- Swap by drag: NOT recorded. Dragging a sidebar half shows a drag ghost and a white drop line above the row, but dropping on the other half did not swap.
- Dragging a pane header moves the whole app window (the header is part of the window drag area). I restored the window with a cliclick drag of the traffic-light row.
- Click a pane to make it active; the sidebar URL field shows that pane's URL.
- Closing: click X on a pane header; the other pane stays as a normal page.
