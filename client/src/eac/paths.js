const path = require('path');
const fs = require('fs');

const EAC_DIR = 'EasyAntiCheat';

// Slot map: which on-disk file each stub replaces, in priority order.
const SLOTS = [
  { stub: 'EasyAntiCheat_EOS_x64.dll', names: ['EasyAntiCheat_EOS_x64.dll'] },
  { stub: 'EasyAntiCheat_EOS.dll',     names: ['EasyAntiCheat_EOS.dll'] },
  { stub: 'EasyAntiCheat.dll',         names: ['EasyAntiCheat.packed (1).dll', 'EasyAntiCheat.packed.dll', 'EasyAntiCheat.dll'] },
  { stub: 'EasyAntiCheat_EOS.exe',     names: ['EasyAntiCheat_EOS.exe'] }
];

function eacDir(shippingExe) {
  return path.join(path.dirname(shippingExe), EAC_DIR);
}

function stubDir(app) {
  if (app.isPackaged) return path.join(process.resourcesPath, 'eac');
  return path.join(__dirname, '..', '..', 'native', 'eac', 'bin');
}

// Returns [{ name, path, stub, stubPath, exists }] for slots present on disk.
function resolveSlots(shippingExe, stubs) {
  const dir = eacDir(shippingExe);
  const out = [];
  if (!fs.existsSync(dir)) return out;

  for (const slot of SLOTS) {
    const stubPath = path.join(stubs, slot.stub);
    if (!fs.existsSync(stubPath)) continue;
    for (const name of slot.names) {
      const full = path.join(dir, name);
      if (fs.existsSync(full)) {
        out.push({ name, path: full, stub: slot.stub, stubPath, exists: true });
        break;
      }
    }
  }
  return out;
}

module.exports = { eacDir, stubDir, resolveSlots, SLOTS };