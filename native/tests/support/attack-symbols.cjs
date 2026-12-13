'use strict';
// Retail service and hook addresses come from the export and preview catalog.
// Relocated data and generated entries are still read from each candidate ELF.
const {symbols, hooks} = require('../../game/attacks/hooks.json');
module.exports = Object.freeze({
  ...symbols,
  ...Object.fromEntries(hooks.map(site => [site.entry, site.address])),
});
