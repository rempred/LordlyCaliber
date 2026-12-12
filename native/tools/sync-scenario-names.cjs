#!/usr/bin/env node
'use strict';
const fs = require('node:fs');
const path = require('node:path');

const nativeRoot = path.resolve(__dirname, '..');
const entryTitlesPath = path.join(nativeRoot, 'game/encounters/entry-titles.json');
const labelsPath = path.join(nativeRoot, 'game/encounters/labels.json');
const semanticsPath = path.join(nativeRoot, 'game/director/event-semantics.json');
const seederPath = path.join(nativeRoot, 'game/seeder/mission-labels.json');

const GLOBAL_ROW_TITLES = {
  0: 'Story Arrival Routing',
  1: 'New Campaign and Opening Southern Division Scenes',
  62: 'Ending Conversations, Remobilization Vignettes, and Epilogue',
  63: 'Dardunnelles, the Crossroads · The Infernal Aura (Tutorial)',
  64: 'Training Deployment Initializer',
  65: 'Magnus and Deneb Defeat Support',
  66: 'Historical Scene Dispatch and Birthday Cast',
  67: 'Hugo Reports and Birthday Guest Cast',
  68: 'Training Grounds and Tactical Availability',
  69: 'Godeslas Volmus-Operation Briefing',
  70: 'Area Investigation Arrival Routing',
  108: 'Practice Stage',
  109: 'Legion Practice',
  110: 'Chapter One Introduction',
  111: 'Chapter Two Introduction',
  112: 'Chapter Three Introduction (After Ankiseth)',
  113: 'Chapter Three Introduction (After Baldwin)',
  114: 'Final Chapter Introduction'
};

// Rows whose scenario key needs an explicit override (e.g. decision router or Danika final battle).
const STORY_ROW_OVERRIDES = {
  22: 'Wentinus · The Grim Path (Decision)',
  56: 'Mount Keryoleth · The Sleeping Goddess (Danika)'
};

// Area Investigation rows covering multiple story variants share a clean base title.
const AREA_INV_OVERRIDES = {
  84: 'Area Investigation · Audvera Heights · Thoughts (After Sable)',
  85: 'Area Investigation · Audvera Heights · Thoughts (Before Sable)',
  94: 'Area Investigation · Celesis, the Eastern Church · The Bearer of Knowledge',
  95: "Area Investigation · Tremos Mountains (North) · No Man's Land",
  99: 'Area Investigation · Romulus · Betrayal / Separate Ways',
  100: 'Area Investigation · The Blue Basilica · Insanity',
  101: 'Area Investigation · Barpheth · Denizens of the Netherworld',
  102: 'Area Investigation · Ptia, the Secluded Land · The Disillusioned',
  103: 'Area Investigation · The Tundra of Argent · The Lord of Remus Keep',
  105: 'Area Investigation · Latium · March on the Capital'
};

// Canonical story completion flags (102..155, 159) aligned with official US Rev 0
// Map Location names and verified entry-title cards.
const CANONICAL_FLAGS = {
  102: 'Tenne Plains · The Southern Reaches completed',
  103: 'Volmus Mine · Sparks completed',
  104: 'Crenel Canyon · First Assignment completed',
  105: 'Mylesia · The Path Diverges completed',
  106: 'Zenobian Border · True Intentions completed',
  107: 'Volmus Mine · The Revolutionary Army completed',
  108: 'Gunther Piedmont · A New Beginning completed',
  109: 'Dardunnelles, the Crossroads · The Infernal Aura completed',
  110: 'Alba · Liberation of Alba completed',
  111: 'Crenel Canyon · Idealism and Realism completed',
  112: 'Mylesia · Warriors of the Fallen Kingdom completed',
  113: 'The Highland of Soathon · The Steadfast completed',
  114: 'Sable Lowlands · City of the Past completed',
  115: 'Audvera Heights · Thoughts completed',
  116: 'Mount Ithaca · Uncertainty completed',
  117: 'Azure Plains · Visitors From the West completed',
  118: 'Mount Keryoleth · A Legendary Land completed',
  119: 'Wentinus · The Grim Path decision recorded',
  120: 'Wentinus · The Grim Path (Ankiseth) completed',
  121: 'Wentinus · The Grim Path (Baldwin) completed',
  122: 'Dardunnelles, the Crossroads · The Setting Sun completed',
  123: 'Gules Hills · Brigade of Radiant Cross completed',
  124: 'Fair Heights · The Eastern Orthodox Church completed',
  125: 'Capitrium, the Land of Advent · The Rebel completed',
  126: 'Vert Plateau · Suspicion completed',
  127: 'Celesis, the Eastern Church · The Bearer of Knowledge (After Suspicion) completed',
  128: 'Celesis, the Eastern Church · The Bearer of Knowledge (Mountain Approach) completed',
  129: "Tremos Mountains (North) · No Man's Land (First Route) completed",
  130: 'Temple of Berthe · Child of the Covenant completed',
  131: 'Temple of Berthe · Gateway to Another World completed',
  132: 'Tremos Mountains (South) · The Mercenaries completed',
  133: "Tremos Mountains (North) · No Man's Land (Alternate Route) completed",
  134: 'Gules Hills · The March to Latium completed',
  135: 'Romulus · Betrayal (Xevec) completed',
  136: 'Romulus · Separate Ways (Dio) completed',
  137: 'Romulus · Betrayal / Separate Ways completed (either branch)',
  138: 'Fort Romulus · Royal Blood completed',
  139: 'The Blue Basilica · Insanity completed (either variant)',
  140: 'Barpheth · Denizens of the Netherworld (After Latium) completed',
  141: 'Barpheth · Denizens of the Netherworld completed (either variant)',
  142: 'The Tundra of Argent · The Lord of Remus Keep (Before Latium) completed',
  143: 'The Tundra of Argent · The Lord of Remus Keep (After Latium) completed',
  144: 'The Tundra of Argent · The Lord of Remus Keep completed (either variant)',
  145: 'Ptia, the Secluded Land · The Disillusioned completed (either variant)',
  146: 'Tybell, the Wicked Land · Advocates of the Darkness completed',
  147: 'Latium · March on the Capital completed',
  148: 'Winnea · Promises (Map 1) completed',
  149: 'Winnea · Promises (Map 2) completed',
  150: 'Aurua Plains · The Battle Rages On completed',
  151: 'Wentinus · Pressure completed',
  152: 'Castle Talpaea · Adversaries completed',
  153: 'Mount Keryoleth · The Sleeping Goddess (Baldwin) completed',
  154: 'Mount Keryoleth · The Sleeping Goddess (Danika) completed',
  155: 'Aurua Plains · Caliber resolved',
  159: 'Ptia, the Secluded Land · The Disillusioned (After Latium) completed'
};

function sanitizeProse(text) {
  if (typeof text !== 'string') return text;
  return text
    .replace(/\u2014/g, ': ')
    .replace(/\u2013/g, '-')
    .replace(/\bWorld story entry(\d+)\s*\(([^)]+)\)/g, 'Story Arrival · Loc $1 ($2)')
    .replace(/\bWorld story entry(\d+)\b/g, 'Story Arrival · Loc $1')
    .replace(/\bWorld investigation entry(\d+)\s*\(([^)]+)\)/g, 'Area Investigation Arrival · Loc $1 ($2)')
    .replace(/\bWorld investigation entry(\d+)\b/g, 'Area Investigation Arrival · Loc $1')
    .replace(/\b(entry|event)(\d+)\b/g, '$1 $2')
    .replace(/\bdecoded(0x[0-9a-fA-F]+)\b/g, 'decoded $1')
    .replace(/\bUnnamed world location slot (\d+)\b/g, 'Unused map location slot $1')
    .replace(/\bworld location\b/g, 'map location')
    .replace(/\bWorld location\b/g, 'Map location')
    .replace(/\bevent program\b/g, 'event row')
    .replace(/\bEvent program\b/g, 'Event row')
    .replace(/  +/g, ' ')
    .trim();
}

function canonicalRowTitle(rowNum, rowObj, labels) {
  if (Object.prototype.hasOwnProperty.call(GLOBAL_ROW_TITLES, rowNum))
    return GLOBAL_ROW_TITLES[rowNum];
  if (Object.prototype.hasOwnProperty.call(STORY_ROW_OVERRIDES, rowNum))
    return STORY_ROW_OVERRIDES[rowNum];
  if (Object.prototype.hasOwnProperty.call(AREA_INV_OVERRIDES, rowNum))
    return AREA_INV_OVERRIDES[rowNum];
  const keys = Array.isArray(rowObj.scenarioKeys) ? rowObj.scenarioKeys : [];
  if (keys.length === 1) {
    const label = labels.labels[String(keys[0])];
    if (label && label !== 'Dev Key') {
      if (rowNum >= 71 && rowNum <= 107) return `Area Investigation · ${label}`;
      return label;
    }
  }
  return sanitizeProse(rowObj.title || `Event Row ${rowNum}`);
}

function applyCanonicalNames(semantics, labels, entryTitles) {
  // 1. Canonicalize global flag labels.
  const oldFlagNames = {};
  for (const [idStr, canonical] of Object.entries(CANONICAL_FLAGS)) {
    if (semantics.flags && Object.prototype.hasOwnProperty.call(semantics.flags, idStr)) {
      oldFlagNames[idStr] = semantics.flags[idStr];
      semantics.flags[idStr] = canonical;
    }
  }
  for (const [idStr, val] of Object.entries(semantics.flags || {})) {
    semantics.flags[idStr] = sanitizeProse(val);
  }

  // 2. Canonicalize every row title, handler title, scoped flag label, and step prose.
  const canonicalRows = {};
  for (const [rowKey, rowObj] of Object.entries(semantics.rows || {})) {
    const rowNum = Number(rowKey);
    const title = canonicalRowTitle(rowNum, rowObj, labels);
    canonicalRows[rowNum] = title;
    rowObj.title = title;

    if (rowObj.flags && typeof rowObj.flags === 'object') {
      for (const [fid, fval] of Object.entries(rowObj.flags)) {
        rowObj.flags[fid] = Object.prototype.hasOwnProperty.call(CANONICAL_FLAGS, fid)
          ? CANONICAL_FLAGS[fid]
          : sanitizeProse(fval);
      }
    }

    if (Array.isArray(rowObj.handlers)) {
      for (const h of rowObj.handlers) {
        if (typeof h.title === 'string') {
          h.title = sanitizeProse(h.title);
          // Normalize old mission-name typos inside handler titles too.
          h.title = h.title
            .replace(/Brigade of the Radiant Cross/g, 'Brigade of Radiant Cross')
            .replace(/No Mans Land/g, "No Man's Land")
            .replace(/Visitors from the West/g, 'Visitors From the West');
        }
      }
    }

    if (Array.isArray(rowObj.steps)) {
      for (const step of rowObj.steps) {
        if (typeof step[1] === 'string') {
          let s = sanitizeProse(step[1]);
          if (step[2] && typeof step[2] === 'object') {
            for (const [fid, fval] of Object.entries(step[2])) {
              const target = Object.prototype.hasOwnProperty.call(CANONICAL_FLAGS, fid)
                ? CANONICAL_FLAGS[fid]
                : sanitizeProse(fval);
              if (fval && fval !== target) {
                s = s.split(fval).join(target);
              }
              step[2][fid] = target;
            }
          }
          // Replace stale flag labels embedded in non-read instructions (e.g. Prepare R1 = 124).
          for (const [fid, oldName] of Object.entries(oldFlagNames)) {
            if (oldName && oldName !== CANONICAL_FLAGS[fid] && s.includes(`Flag ${fid} (${oldName})`)) {
              s = s.split(`Flag ${fid} (${oldName})`).join(`Flag ${fid} (${CANONICAL_FLAGS[fid]})`);
            }
          }
          step[1] = s;
        }
      }
    }
  }

  // 3. Synchronize names['event-row'] entries with canonical row titles.
  if (Array.isArray(semantics.names)) {
    for (const entry of semantics.names) {
      if (Array.isArray(entry) && entry[0] === 'event-row' && entry.length >= 4) {
        const rowNum = Number(entry[2]);
        if (Object.prototype.hasOwnProperty.call(canonicalRows, rowNum)) {
          entry[3] = canonicalRows[rowNum];
        } else {
          entry[3] = sanitizeProse(entry[3]);
        }
      }
    }
  }

  // Validate every verified title card is preserved cleanly in labels.json.
  for (const [keyStr, card] of Object.entries(entryTitles.titles || {})) {
    const key = Number(keyStr);
    if ((labels.devKeys || []).includes(key)) continue;
    const lbl = labels.labels[keyStr];
    if (!lbl || !lbl.includes(card)) {
      throw new Error(`labels.json key ${keyStr} (${lbl}) does not contain verified ROM card "${card}"`);
    }
  }
  return semantics;
}

function syncSeederLabels(seeder, labels) {
  if (!seeder || !Array.isArray(seeder.keys)) return seeder;
  for (const item of seeder.keys) {
    const key = item.key;
    const keyStr = String(key);
    if ((labels.devKeys || []).includes(key)) continue;
    const canonical = labels.labels[keyStr];
    if (canonical && canonical !== 'Dev Key') {
      item.label = canonical;
    }
  }
  return seeder;
}

if (require.main === module) {
  const checkOnly = process.argv.includes('--check');
  const entryTitles = JSON.parse(fs.readFileSync(entryTitlesPath, 'utf8'));
  const labels = JSON.parse(fs.readFileSync(labelsPath, 'utf8'));
  const origSemanticsText = fs.readFileSync(semanticsPath, 'utf8');
  const origSeederText = fs.readFileSync(seederPath, 'utf8');

  const semantics = applyCanonicalNames(JSON.parse(origSemanticsText), labels, entryTitles);
  const seeder = syncSeederLabels(JSON.parse(origSeederText), labels);

  const nextSemanticsText = JSON.stringify(semantics) + '\n';
  const nextSeederText = JSON.stringify(seeder, null, 2) + '\n';

  if (checkOnly) {
    const diffs = [];
    if (origSemanticsText !== nextSemanticsText) diffs.push('game/director/event-semantics.json');
    if (origSeederText !== nextSeederText) diffs.push('game/seeder/mission-labels.json');
    if (diffs.length) {
      console.error('Scenario naming drift detected in: ' + diffs.join(', '));
      process.exit(1);
    }
    console.log('Scenario naming catalogs verified: labels.json, event-semantics.json, and mission-labels.json are synchronized.');
    process.exit(0);
  }

  fs.writeFileSync(semanticsPath, nextSemanticsText, 'utf8');
  fs.writeFileSync(seederPath, nextSeederText, 'utf8');
  console.log('Synchronized event-semantics.json and mission-labels.json with canonical US Rev 0 scenario and map location names.');
}

module.exports = {applyCanonicalNames, syncSeederLabels, sanitizeProse, CANONICAL_FLAGS};
