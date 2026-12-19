# Space theme picker (Spaces menu > Edit Theme..., or space right-click > Edit Theme Color...)
01-edit-theme-open.webp: a popover (about 355 x 505 px) opens above the sidebar's bottom bar, left-aligned to the sidebar. It has a frosted grey look and, in the sidebar, the space colour previews live while you edit.
Layout, top to bottom:
1. Three segment icons: sparkle (Automatic Appearance, selected), sun (Light Appearance), moon (Dark Appearance). Tooltips name them.
2. A large textured field (grain dots). One draggable dot. The dot sits at the CENTRE for a neutral/black theme. Dragging away from the centre adds colour: direction = hue, distance = intensity. The sidebar updated at once (a purple dot gave a purple sidebar, window border and URL field).
3. Under the field: "-" and "+" buttons (remove/add a second colour dot = gradient).
4. A row of 9 colour presets (white, pink, purple, red/orange, yellow, green, teal, blue, indigo) with left and right arrows for more pages (more presets of the same style).
5. Bottom row: a wavy line slider with a white pill handle (texture/grain amount; handle at the right end = max) and a round dial with a small white notch at the top (grain/contrast angle).
Behaviours:
- Esc closes the picker and KEEPS the changes (no cancel).
- There is no Apply button. Every change is live and saved.
- The popover moves vertically between opens (it re-anchors; first at y 650, later at y 445).
Accident: my click sequence moved the dot and turned the Perso space purple. I restored it by dragging the dot back to the exact centre (08-dot-recentred.webp). Sidebar colour looks the same as at the start. The picker has no Reset button.
