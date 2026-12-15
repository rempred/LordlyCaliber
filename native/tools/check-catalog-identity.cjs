'use strict';
const fs = require('node:fs'), path = require('node:path');
const [root, ...names] = process.argv.slice(2);
const identities = names.map(name => {
    const catalog = JSON.parse(fs.readFileSync(path.join(root, name), 'utf8'));
    const fingerprint = name === 'owners.json' ? catalog.acceptedFingerprint : catalog.fingerprint;
    if (!/^[0-9a-f]{40}$/i.test(catalog.revision) || !/^[0-9a-f]{64}$/i.test(fingerprint))
        throw Error('Missing or invalid accepted source identity in ' + name);
    return catalog.revision + '/' + fingerprint;
});
if (names.length !== 6 || new Set(identities).size !== 1) throw Error('Accepted catalog identities differ');
