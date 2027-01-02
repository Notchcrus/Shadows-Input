// SPDX-License-Identifier: GPL-2.0-or-later
// Run with --write to refresh the OBS layouts after editing the HTML presets.
import assert from 'node:assert/strict';
import {readFileSync, writeFileSync} from 'node:fs';
import {runInNewContext} from 'node:vm';

const file = name => new URL('../' + name, import.meta.url);
const read = name => readFileSync(file(name), 'utf8').replaceAll('\r\n', '\n');
const html = read('layout-editor.html');
const block = (from, to) => {
    const start = html.indexOf(from), end = html.indexOf(to, start);
    assert(start >= 0 && end > start, from);
    return html.slice(start, end);
};
// Run the editor's layout builder without its browser UI.
const {gameGroups, makeGameLayout, nativeThemes, themesByGame} = runInNewContext([
    block('const item=', '\n'),
    block('const gameKeyCodes=', 'for(const [category,games]'),
    block('const nativeThemes=', 'function racingWheel'),
    '({gameGroups,makeGameLayout,nativeThemes,themesByGame})'
].join('\n'));
const themes = read('src/game_themes.hpp').replace(/\s/g, '');
const entries = gameGroups.flatMap(([, games]) => games).map(([id, name, rows, mouse]) => {
    const layout = makeGameLayout(rows, mouse);
    const design = themesByGame[id], theme = nativeThemes[design];
    const colors = ['idle','active','text','activeText','border','activeBorder']
        .map(key => theme[key].replace('#','0x'));
    const props = [...colors,theme.radius,theme.line,theme.bold,theme.glow,theme.shadow];
    const spec = `{${design},"${id}",{${props}},Frame::${theme.frame},"${theme.font}"}`;
    assert(themes.includes(spec.replace(/\s/g, '')), 'OBS theme mismatch: ' + id);
    for (const {x,y,w,h} of layout.items)
        assert(x >= 0 && y >= 0 && x+w <= layout.width && y+h <= layout.height, id);
    return `    {"${id}", ${JSON.stringify(name)}, R"layout(${JSON.stringify(layout)})layout"},`;
});
assert.equal(entries.length, Object.keys(themesByGame).length);
const path = 'src/game_presets.hpp';
const current = read(path);
const generated = current.replace(/(gamePresets\[\] = \{\n)[\s\S]*?(?=\n\};)/, '$1'+entries.join('\n'));
assert(generated.includes(entries.at(-1)));
if (process.argv.includes('--write')) writeFileSync(file(path), generated);
else assert(current === generated, 'Run node tests/game_presets.mjs --write');
console.log(entries.length + ' layouts and matching themes verified');
