'use strict';
const fs = require('node:fs');
const path = require('node:path');

const root = path.resolve(process.argv[2] || '.');
const outPath = path.resolve(process.argv[3] || path.join(root, 'reference/search-corpus.json'));
const allowed = new Set(['.c', '.cpp', '.h', '.s', '.md', '.tsv', '.json', '.py']);
const docAllowed = new Set(['.md', '.tsv', '.json', '.py']);

function toHex8(n) {
  return '0x' + (n >>> 0).toString(16).padStart(8, '0');
}

function escapeJsonPointer(s) {
  return String(s).replace(/~/g, '~0').replace(/\//g, '~1');
}

function parseRamAddress(v) {
  if (typeof v === 'number') {
    if (Number.isFinite(v) && Math.floor(v) === v && v >= 0x80000000 && v < 0x80800000) return v;
    return -1;
  }
  if (typeof v === 'string') {
    const t = v.trim();
    if (!/^(0x[0-9a-fA-F]+|[0-9]+)$/.test(t)) return -1;
    const n = Number(t);
    if (Number.isFinite(n) && Math.floor(n) === n && n >= 0x80000000 && n < 0x80800000) return n;
  }
  return -1;
}

function collectAliases(value, relPath, pointer, out) {
  if (Array.isArray(value)) {
    for (let i = 0; i < value.length; ++i) {
      collectAliases(value[i], relPath, `${pointer}/${i}`, out);
    }
    return;
  }
  if (!value || typeof value !== 'object') return;
  for (const [k, child] of Object.entries(value)) {
    const at = `${pointer}/${escapeJsonPointer(k)}`;
    if ((k === 'symbols' || k === 'bindings') && child && typeof child === 'object' && !Array.isArray(child)) {
      for (const [bName, bVal] of Object.entries(child)) {
        const addr = parseRamAddress(bVal);
        if (addr < 0) continue;
        const bEsc = escapeJsonPointer(bName);
        out.push({
          kind: 'alias',
          name: bName,
          path: relPath,
          ramAddress: addr,
          ramAddressHex: toHex8(addr),
          status: 'editor module binding; descriptive name is not proof of game semantics',
          evidence: {
            path: relPath,
            status: 'shipped editor adaptation metadata',
            jsonPointer: `${at}/${bEsc}`,
          },
          next: [{ op: 'read', path: relPath, line: 1, count: 80 }],
        });
      }
    }
    collectAliases(child, relPath, at, out);
  }
}

function walk(dir, relPrefix, entries) {
  if (!fs.existsSync(dir)) return;
  for (const entry of fs.readdirSync(dir, { withFileTypes: true })) {
    const abs = path.join(dir, entry.name);
    const rel = relPrefix ? `${relPrefix}/${entry.name}` : entry.name;
    if (entry.isDirectory()) {
      walk(abs, rel, entries);
    } else if (entry.isFile()) {
      const ext = path.extname(entry.name).toLowerCase();
      if (!allowed.has(ext)) continue;
      if (rel === 'reference/search-corpus.json') continue;
      if (rel.startsWith('game/accepted/') && ext === '.json') continue;
      entries.push({ rel, abs });
    }
  }
}

const discovered = [];
walk(path.join(root, 'game'), 'game', discovered);
if (fs.existsSync(path.join(root, 'reference'))) {
  walk(path.join(root, 'reference'), 'reference', discovered);
} else if (fs.existsSync(path.join(root, 'docs'))) {
  for (const entry of fs.readdirSync(path.join(root, 'docs'), { withFileTypes: true })) {
    if (!entry.isFile() || entry.name === 'releases.md') continue;
    const ext = path.extname(entry.name).toLowerCase();
    if (!docAllowed.has(ext)) continue;
    discovered.push({
      rel: `reference/${entry.name}`,
      abs: path.join(root, 'docs', entry.name),
    });
  }
}
discovered.sort((a, b) => (a.rel < b.rel ? -1 : a.rel > b.rel ? 1 : 0));

const aliases = [];
const files = discovered.map(({ rel, abs }) => {
  const content = fs.readFileSync(abs, 'utf8');
  if (
    rel.startsWith('game/') &&
    rel.endsWith('.json') &&
    !rel.startsWith('game/accepted/') &&
    (content.includes('"symbols"') || content.includes('"bindings"'))
  ) {
    collectAliases(JSON.parse(content), rel, '', aliases);
  }
  return { path: rel, content };
});

fs.mkdirSync(path.dirname(outPath), { recursive: true });
fs.writeFileSync(outPath, JSON.stringify({ version: 2, aliases, files }));
