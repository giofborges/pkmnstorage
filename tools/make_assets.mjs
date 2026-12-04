// Generates the original HOME Menu icon, banner and (silent) banner audio.
// Usage: node tools/make_assets.mjs
import { writeFileSync, mkdirSync } from "node:fs";
import { deflateSync } from "node:zlib";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";

const out = join(dirname(fileURLToPath(import.meta.url)), "..", "resources");
mkdirSync(out, { recursive: true });

const crcTable = Array.from({ length: 256 }, (_, n) => {
  let c = n;
  for (let k = 0; k < 8; k++) c = c & 1 ? 0xedb88320 ^ (c >>> 1) : c >>> 1;
  return c >>> 0;
});
const crc32 = (buf) => {
  let c = 0xffffffff;
  for (const b of buf) c = crcTable[(c ^ b) & 0xff] ^ (c >>> 8);
  return (c ^ 0xffffffff) >>> 0;
};
const chunk = (type, data) => {
  const body = Buffer.concat([Buffer.from(type), data]);
  const len = Buffer.alloc(4), crc = Buffer.alloc(4);
  len.writeUInt32BE(data.length);
  crc.writeUInt32BE(crc32(body));
  return Buffer.concat([len, body, crc]);
};

function png(width, height, pixel) {
  const raw = Buffer.alloc((width * 4 + 1) * height);
  for (let y = 0; y < height; y++) {
    for (let x = 0; x < width; x++) {
      // 4x4 supersampling for clean edges.
      const sum = [0, 0, 0, 0];
      for (let j = 0; j < 4; j++)
        for (let i = 0; i < 4; i++) {
          const c = pixel(x + (i + 0.5) / 4, y + (j + 0.5) / 4);
          for (let k = 0; k < 4; k++) sum[k] += c[k];
        }
      const at = y * (width * 4 + 1) + 1 + x * 4;
      for (let k = 0; k < 4; k++) raw[at + k] = Math.round(sum[k] / 16);
    }
  }
  const head = Buffer.alloc(13);
  head.writeUInt32BE(width, 0);
  head.writeUInt32BE(height, 4);
  head.set([8, 6, 0, 0, 0], 8);
  return Buffer.concat([
    Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]),
    chunk("IHDR", head),
    chunk("IDAT", deflateSync(raw)),
    chunk("IEND", Buffer.alloc(0)),
  ]);
}

const blue = [0x00, 0x60, 0xc7, 255], white = [255, 255, 255, 255];
const inRound = (x, y, cx, cy, hw, hh, r) => {
  const dx = Math.max(Math.abs(x - cx) - (hw - r), 0), dy = Math.max(Math.abs(y - cy) - (hh - r), 0);
  return dx * dx + dy * dy <= r * r;
};
// A storage box grid: four slots, one filled with a ring.
function mark(x, y, cx, cy, s) {
  for (const [ox, oy] of [[-1, -1], [1, -1], [-1, 1], [1, 1]]) {
    const px = cx + ox * 0.55 * s, py = cy + oy * 0.55 * s;
    if (!inRound(x, y, px, py, 0.45 * s, 0.45 * s, 0.18 * s)) continue;
    if (ox === 1 && oy === 1) {
      const d = Math.hypot(x - px, y - py);
      return d < 0.12 * s || (d > 0.22 * s && d < 0.32 * s) ? blue : white;
    }
    return white;
  }
  return null;
}

writeFileSync(join(out, "icon.png"), png(48, 48, (x, y) => mark(x, y, 24, 24, 17) ?? blue));
writeFileSync(join(out, "banner.png"), png(256, 128, (x, y) => {
  if (!inRound(x, y, 128, 64, 120, 56, 18)) return [0, 0, 0, 0];
  return mark(x, y, 128, 64, 34) ?? blue;
}));

// Half a second of silence, 16-bit mono PCM.
const samples = 22050 / 2;
const wav = Buffer.alloc(44 + samples * 2);
wav.write("RIFF", 0);
wav.writeUInt32LE(36 + samples * 2, 4);
wav.write("WAVEfmt ", 8);
wav.writeUInt32LE(16, 16);
wav.writeUInt16LE(1, 20);
wav.writeUInt16LE(1, 22);
wav.writeUInt32LE(22050, 24);
wav.writeUInt32LE(44100, 28);
wav.writeUInt16LE(2, 32);
wav.writeUInt16LE(16, 34);
wav.write("data", 36);
wav.writeUInt32LE(samples * 2, 40);
writeFileSync(join(out, "audio.wav"), wav);
console.log("Wrote icon.png, banner.png and audio.wav to", out);
