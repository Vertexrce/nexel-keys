/*
 * Patch catalog. Each entry:
 *   id, desc, anchor (ascii string), require (optional), apply(pe, ctx)
 * apply() returns { offset, original, patched, note } or throws.
 *
 * Strategy: locate the EAC anchor string, find a RIP-relative LEA/MOV to it
 * in .text, then neutralise the first conditional branch that follows. That
 * is the shape of the "anti-cheat init failed" gate on current builds.
 */
const pe = require('./pe');

const REL_OPCODES = [0x8d, 0x8b, 0x48, 0x4c]; // lea/mov forms seen in the gate

function findXrefs(peObj, strOff) {
  const target = peObj.offToRva(strOff);
  if (target < 0) return [];
  const text = pe.section(peObj, '.text');
  if (!text) return [];

  const hits = [];
  const end = text.rawPtr + text.rawSize - 7;

  for (let i = text.rawPtr; i <= end; i++) {
    // look for 48 8D 0D/15 or 48 8B 0D/15 with rel32 resolving to target
    if (peObj.buf[i] !== 0x48) continue;
    const op = peObj.buf[i + 1];
    if (op !== 0x8d && op !== 0x8b) continue;
    const modrm = peObj.buf[i + 2];
    if ((modrm & 0xc7) !== 0x05) continue; // RIP-relative

    const rel = peObj.buf.readInt32LE(i + 3);
    const fromRva = peObj.offToRva(i);
    if (fromRva < 0) continue;
    if (fromRva + 7 + rel === target) hits.push(i);
  }
  return hits;
}

// first conditional jump in the window after a xref
const COND = [0x74, 0x75, 0x84, 0x85]; // je jne je-near jne-near

function findCondBranch(peObj, fromOff, window = 96) {
  const text = peObj.section(peObj, '.text');
  if (!text) return null;
  const end = Math.min(fromOff + window, text.rawPtr + text.rawSize - 6);

  for (let i = fromOff; i < end; i++) {
    const b = peObj.buf[i];
    if (!COND.includes(b)) continue;
    // skip 84/85 which are `test`; the branch is 74/75
    if (b === 0x84 || b === 0x85) continue;
    return i;
  }
  return null;
}

const CATALOG = [
  {
    id: 'eac-init-gate',
    desc: 'Neutralise the EAC init signature gate (jne -> jmp short)',
    anchor: 'anti-cheat init failed',
    apply(peObj) {
      const strs = pe.findString(peObj, this.anchor);
      if (!strs.length) throw new Error('anchor not found');
      for (const s of strs) {
        for (const x of findXrefs(peObj, s)) {
          const br = findCondBranch(peObj, x);
          if (br === null) continue;
          const original = peObj.buf[br];
          // je -> jmp (always take), jne -> nop pair
          const patched = original === 0x74 ? [0xeb] : [0x90, 0x90];
          if (patched.length === 2) {
            return {
              offset: br,
              original: [peObj.buf[br], peObj.buf[br + 1]],
              patched,
              note: 'jne neutralised (nop)'
            };
          }
          return { offset: br, original: [original], patched, note: 'je -> jmp' };
        }
      }
      throw new Error('no branch after xref');
    }
  },
  {
    id: 'eac-init-gate-alt',
    desc: 'Alternate anchor: EasyAntiCheat module name',
    anchor: 'EasyAntiCheat_EOS',
    apply(peObj) {
      const strs = pe.findString(peObj, this.anchor);
      if (!strs.length) throw new Error('anchor not found');
      for (const s of strs) {
        for (const x of findXrefs(peObj, s)) {
          const br = findCondBranch(peObj, x, 128);
          if (br === null) continue;
          const original = peObj.buf[br];
          if (original !== 0x74 && original !== 0x75) continue;
          return {
            offset: br,
            original: [original],
            patched: [original === 0x74 ? 0xeb : 0x75],
            note: 'conditional branch found'
          };
        }
      }
      throw new Error('no branch after xref');
    }
  }
];

module.exports = { CATALOG };