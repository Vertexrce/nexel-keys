const fs = require('fs');

// Minimal PE reader: section table, RVA<->offset, string scan.
function open(file) {
  const buf = fs.readFileSync(file);
  if (buf.readUInt16LE(0) !== 0x5a4d) throw new Error('NOT_PE');

  const peOff = buf.readUInt32LE(0x3c);
  if (buf.readUInt32LE(peOff) !== 0x00004550) throw new Error('NOT_PE');

  const coff = peOff + 4;
  const numSections = buf.readUInt16LE(coff + 2);
  const optSize = buf.readUInt16LE(coff + 16);
  const optOff = coff + 20;
  const magic = buf.readUInt16LE(optOff);

  const imageBase = magic === 0x20b
    ? Number(buf.readBigUInt64LE(optOff + 24))
    : buf.readUInt32LE(optOff + 28);

  const secOff = optOff + optSize;
  const sections = [];
  for (let i = 0; i < numSections; i++) {
    const o = secOff + i * 40;
    sections.push({
      name: buf.toString('ascii', o, o + 8).replace(/\0+$/, ''),
      vaddr: buf.readUInt32LE(o + 12),
      vsize: buf.readUInt32LE(o + 8),
      rawSize: buf.readUInt32LE(o + 16),
      rawPtr: buf.readUInt32LE(o + 20),
      flags: buf.readUInt32LE(o + 36)
    });
  }

  const rvaToOff = (rva) => {
    for (const s of sections) {
      if (rva >= s.vaddr && rva < s.vaddr + Math.max(s.vsize, s.rawSize)) {
        return s.rawPtr + (rva - s.vaddr);
      }
    }
    return -1;
  };

  const offToRva = (off) => {
    for (const s of sections) {
      if (off >= s.rawPtr && off < s.rawPtr + s.rawSize) {
        return s.vaddr + (off - s.rawPtr);
      }
    }
    return -1;
  };

  return { buf, sections, imageBase, rvaToOff, offToRva };
}

function section(pe, name) {
  return pe.sections.find(s => s.name === name) || null;
}

// hex pattern with ?? wildcards, scanned inside a section's raw range
function scan(pe, secName, pattern) {
  const s = section(pe, secName);
  if (!s) return [];
  const tokens = pattern.trim().split(/\s+/);
  const bytes = tokens.map(t => (t === '??' || t === '?') ? -1 : parseInt(t, 16));
  const hits = [];
  const end = s.rawPtr + s.rawSize - bytes.length;

  for (let i = s.rawPtr; i <= end; i++) {
    let ok = true;
    for (let j = 0; j < bytes.length; j++) {
      if (bytes[j] !== -1 && pe.buf[i + j] !== bytes[j]) { ok = false; break; }
    }
    if (ok) hits.push(i);
  }
  return hits;
}

// ASCII string offsets (for xref anchoring)
function findString(pe, text) {
  const needle = Buffer.from(text, 'ascii');
  const hits = [];
  let i = pe.buf.indexOf(needle);
  while (i !== -1) {
    hits.push(i);
    i = pe.buf.indexOf(needle, i + 1);
  }
  return hits;
}

module.exports = { open, section, scan, findString };