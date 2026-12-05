const { execFile } = require('child_process');

const NAME = 'EasyAntiCheat_EOSSys';

function run(file, args) {
  return new Promise((resolve) => {
    execFile(file, args, { windowsHide: true, timeout: 20000 }, (err, stdout, stderr) => {
      resolve({ ok: !err, out: (stdout || '').trim(), err: (stderr || '').trim() });
    });
  });
}

async function isAdmin() {
  const r = await run('net', ['session']);
  return r.ok;
}

async function elevate(args) {
  // run this exe elevated via PowerShell Start-Process
  const quoted = args.map(a => `'${String(a).replace(/'/g, "''")}'`).join(',');
  const ps = `Start-Process -FilePath '${process.execPath}' -ArgumentList @(${quoted}) -Verb RunAs -Wait`;
  return run('powershell', ['-NoProfile', '-Command', ps]);
}

async function stop() { return run('sc', ['stop', NAME]); }
async function remove() { return run('sc', ['delete', NAME]); }

async function create(exePath) {
  const del = await remove();
  const r = await run('sc', ['create', NAME, 'binPath=', exePath, 'start=', 'demand']);
  if (r.ok) {
    await run('sc', ['description', NAME, 'Provides security for online multiplayer games.']);
  }
  return { ...r, existed: del.ok };
}

async function start() { return run('sc', ['start', NAME]); }

async function query() {
  const r = await run('sc', ['query', NAME]);
  const running = /RUNNING/.test(r.out);
  return { exists: r.ok, running };
}

async function seed(exePath) {
  return run(exePath, ['install', '95e760e6a6a447c28dc50db3e78d060f']);
}

module.exports = { isAdmin, elevate, create, start, stop, remove, query, seed, NAME };