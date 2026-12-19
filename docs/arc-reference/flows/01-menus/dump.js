ObjC.import('Foundation');
const se = Application('System Events');
const proc = se.processes.byName('Arc');
const out = [];
function attr(item, name) { try { return item.attributes.byName(name).value(); } catch (e) { return null; } }
function walk(menu, depth) {
  const items = menu.menuItems();
  for (let i = 0; i < items.length; i++) {
    const item = items[i];
    const title = attr(item, 'AXTitle');
    const key = attr(item, 'AXMenuItemCmdChar');
    const mods = attr(item, 'AXMenuItemCmdModifiers');
    const enabled = attr(item, 'AXEnabled');
    const mark = attr(item, 'AXMenuItemMarkChar');
    const line = '  '.repeat(depth) + (title === null || title === '' ? '---' : title)
      + (key ? '  [' + 'mods=' + mods + ' key=' + key + ']' : '')
      + (enabled === false ? '  (disabled)' : '') + (mark ? '  (mark ' + mark + ')' : '');
    out.push(line);
    const subs = item.menus();
    if (subs.length > 0) walk(subs[0], depth + 1);
  }
}
const bar = proc.menuBars[0].menuBarItems();
for (let i = 0; i < bar.length; i++) {
  out.push('## ' + bar[i].name());
  const menus = bar[i].menus();
  if (menus.length > 0) walk(menus[0], 0);
}
out.join('\n');
