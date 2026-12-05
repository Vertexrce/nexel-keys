const fs = require('fs');
const path = require('path');

// Install manifest so restore is exact and idempotent.
function create(app) {
  const file = path.join(app.getPath('userData'), 'eac-install.json');

  const read = () => {
    try { return JSON.parse(fs.readFileSync(file, 'utf8')); } catch { return null; }
  };
  const write = (data) => {
    try { fs.writeFileSync(file, JSON.stringify(data, null, 2)); } catch {}
  };
  const clear = () => { try { fs.unlinkSync(file); } catch {} };

  return {
    file,
    read,
    write,
    clear,
    exists: () => !!read()
  };
}

module.exports = { create };