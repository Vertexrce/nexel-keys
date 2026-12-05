const fs = require('fs');
const path = require('path');
const crypto = require('crypto');
const pe = require('./pe');
const { CATALOG } = require('./patches');

function sha(file) {
  try { return crypto.createHash('sha256').update(fs.readFileSync(file)).digest('hex'); }
  catch { return null; }
}

function backupName(target) {
  return target + '.nexel-bak';
}

function isInstalledFile(target) {
  return fs.existsSync(backupName(target));
}

function deploySlot(slot) {
  const bak = backupName(slot.path);
  if (!fs.existsSync(bak)) {
    fs.copyFileSync(slot.path, bak);
  }
  fs.copyFileSync(slot.stubPath, slot.path);
  return {
    target: slot.path,
    backup: bak,
    stub: slot.stub,
    before: sha(bak),
    after: sha(slot.path)
  };
}

function restoreSlot(rec) {
  try {
    if (fs.existsSync(rec.backup)) {
      fs.copyFileSync(rec.backup, rec.target);
      fs.unlinkSync(rec.backup);
      return true;
    }
  } catch {}
  return false;
}

// Apply catalog patches to the shipping exe. Returns applied patch records.
function patchBinary(exePath) {
  const peObj = pe.open(exePath);
  const applied = [];
  const errors = [];

  for (const entry of CATALOG) {
    try {
      const result = entry.apply(peObj);
      const orig = Buffer.from(result.original);
      for (let i = 0; i < result.patched.length; i++) {
        peObj.buf[result.offset + i] = result.patched[i];
      }
      applied.push({
        id: entry.id,
        offset: result.offset,
        original: orig,
        note: result.note
      });
    } catch (e) {
      errors.push(`${entry.id}: ${e.message}`);
    }
  }

  if (!applied.length) throw new Error('NO_PATCH_APPLIED: ' + errors.join('; '));

  fs.writeFileSync(exePath, peObj.buf);
  return { applied, errors };
}

function unpatchBinary(exePath, patches) {
  const peObj = pe.open(exePath);
  for (const p of patches) {
    const orig = Buffer.from(p.original);
    orig.copy(peObj.buf, p.offset);
  }
  fs.writeFileSync(exePath, peObj.buf);
  return true;
}

module.exports = {
  deploySlot, restoreSlot, patchBinary, unpatchBinary,
  backupName, isInstalledFile, sha
};