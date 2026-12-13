'use strict';
// Independently recorded table offsets by runtime key. Zero means no reference sites.
const fs = require('node:fs'), path = require('node:path');
const offsets = [
  0, 0x262699c, 0x26268c2, 0x262686d, 0x2626b20, 0x2626810, 0x2626927, 0x2626ac3,
  0x2626a5e, 0x2626a01, 0x262699c, 0x262686d, 0x2626b20, 0x2626f1a, 0x2626e50, 0x2626eb5,
  0x2626eb5, 0x2626f77, 0x2626fec, 0x26270ae, 0x262758a, 0x262758a, 0x262699c, 0x2626a5e,
  0x2626b8d, 0x2626c67, 0x2626d29, 0x26271e5, 0x2626d8e, 0x2626d8e, 0x2626dfb, 0x2626cc4,
  0x2626cc4, 0x2626c02, 0x2626dfb, 0, 0x2626b8d, 0x2627483, 0x2627483, 0,
  0x26273a1, 0x26272c7, 0x262740e, 0x2627180, 0x262711b, 0x262733c, 0x262733c, 0x26276c1,
  0x26276c1, 0x262724a, 0x2627051, 0x26277a8, 0x26270ae, 0x26270ae, 0x26270ae, 0x26273a1,
  0x26272c7, 0x262740e, 0x2627180, 0x26274e0, 0x26276c1, 0x26276c1, 0, 0x2627535,
  0x2626ac3
];
const rom = fs.readFileSync(process.env.LORDLY_TEST_ROM);
if (rom.readUInt32BE(0) === 0x37804012) rom.swap16();
if (rom.readUInt32BE(0) === 0x40123780) rom.swap32();
function sites(key) {
  const base = offsets[key];
  if (!base) return [];
  return Array.from({length:rom.readUInt32BE(base+24)}, (_, i) => ({
    selector:i+1, x:rom.readFloatBE(base+28+i*8), z:rom.readFloatBE(base+32+i*8)
  }));
}
const read = name => JSON.parse(fs.readFileSync(path.join(process.argv[2], 'wiki', name)));
const calibration = read('scenario-map-calibration.json').scenarios;
const rows = read('bounds-postmap-recapture.json').results.map(({runtimeKey:key, liveBounds}) => ({
  key, bounds:liveBounds?.raw16, sites:sites(key),
  deployments:calibration.find(s => s.runtimeKey === key).points
    .filter(p => p.world && p.placement).map(({placement,world}) => ({placement,world}))
}));
fs.writeFileSync(process.argv[3], JSON.stringify({rows}));
