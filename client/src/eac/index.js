const fs = require('fs');
const path = require('path');
const { eacDir, stubDir, resolveSlots } = require('./paths');
const manifest = require('./manifest');
const deploy = require('./deploy');
const service = require('./service');

const PRODUCT = '95e760e6a6a447c28dc50db3e78d060f';

function preflight(app, shippingExe) {
  const stubs = stubDir(app);
  if (!fs.existsSync(stubs)) {
    return { ok: false, reason: 'STUBS_MISSING', detail: stubs };
  }
  if (!shippingExe || !fs.existsSync(shippingExe)) {
    return { ok: false, reason: 'NO_TARGET' };
  }
  const dir = eacDir(shippingExe);
  if (!fs.existsSync(dir)) {
    return { ok: false, reason: 'EAC_DIR_MISSING', detail: dir };
  }
  const slots = resolveSlots(shippingExe, stubs);
  if (!slots.length) return { ok: false, reason: 'NO_SLOTS' };
  return { ok: true, stubs, dir, slots };
}

async function install(app, shippingExe, opts = {}) {
  const pre = preflight(app, shippingExe);
  if (!pre.ok) return pre;

  const mf = manifest.create(app);
  const existing = mf.read();
  if (existing) return { ok: false, reason: 'ALREADY_INSTALLED' };

  const record = {
    version: 1,
    dir: pre.dir,
    shippingExe,
    createdAt: Date.now(),
    files: [],
    patches: [],
    service: false
  };

  try {
    for (const slot of pre.slots) {
      record.files.push(deploy.deploySlot(slot));
    }
  } catch (e) {
    for (const f of record.files) deploy.restoreSlot(f);
    return { ok: false, reason: 'DEPLOY_FAILED', detail: e.message };
  }

  if (opts.patchGame !== false) {
    try {
      const res = deploy.patchBinary(shippingExe);
      record.patches = res.applied;
      record.patchErrors = res.errors;
    } catch (e) {
      record.patchErrors = [e.message];
    }
  }

  // service: best effort, needs admin
  const svcExe = path.join(pre.dir, 'EasyAntiCheat_EOS.exe');
  if (fs.existsSync(svcExe)) {
    if (await service.isAdmin()) {
      const c = await service.create(svcExe);
      record.service = c.ok;
      if (c.ok) {
        await service.seed(svcExe);
        await service.start();
      }
    } else {
      record.service = false;
      record.serviceNeedsAdmin = true;
    }
  }

  mf.write(record);
  return {
    ok: true,
    files: record.files.length,
    patches: record.patches.length,
    patchErrors: record.patchErrors || [],
    service: record.service,
    needsAdmin: !!record.serviceNeedsAdmin
  };
}

async function uninstall(app) {
  const mf = manifest.create(app);
  const record = mf.read();
  if (!record) return { ok: false, reason: 'NOT_INSTALLED' };

  await service.stop();
  await service.remove();

  const svcExe = path.join(record.dir, 'EasyAntiCheat_EOS.exe');
  try {
    if (fs.existsSync(svcExe)) await service.seed(svcExe);
  } catch {}

  if (record.patches?.length) {
    try { deploy.unpatchBinary(record.shippingExe, record.patches); } catch {}
  }

  for (const f of record.files) deploy.restoreSlot(f);

  mf.clear();
  return { ok: true };
}

async function status(app, shippingExe) {
  const mf = manifest.create(app);
  const record = mf.read();
  const svc = await service.query();
  return {
    installed: !!record,
    files: record?.files.length || 0,
    patches: record?.patches.length || 0,
    patchErrors: record?.patchErrors || [],
    service: svc,
    stubsPresent: fs.existsSync(stubDir(app))
  };
}

// dry-run the patcher without writing
function probe(app, shippingExe) {
  const stubs = stubDir(app);
  if (!shippingExe || !fs.existsSync(shippingExe)) return { ok: false, reason: 'NO_TARGET' };
  const { CATALOG } = require('./patches');
  const pe = require('./pe');
  const out = [];
  let peObj;
  try { peObj = pe.open(shippingExe); } catch (e) { return { ok: false, reason: e.message }; }

  for (const entry of CATALOG) {
    try {
      const r = entry.apply(peObj);
      out.push({ id: entry.id, offset: '0x' + r.offset.toString(16), note: r.note });
    } catch (e) {
      out.push({ id: entry.id, error: e.message });
    }
  }
  return { ok: true, results: out };
}

module.exports = { install, uninstall, status, probe, preflight, PRODUCT };