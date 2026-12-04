// Checks that run without any C++ toolchain: theme contrast, the block shuffle
// tables, and that every project #include resolves.
// Usage: node tools/check.mjs
import { readFileSync, readdirSync, existsSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const read = (p) => readFileSync(join(root, p), "utf8");
let failures = 0;
const check = (ok, label) => {
  console.log(`${ok ? "ok  " : "FAIL"} ${label}`);
  if (!ok) failures++;
};

// 1. Contrast (WCAG relative luminance) from the tokens in theme.hpp.
const theme = read("include/ui/theme.hpp");
const luminance = (hex) => {
  const [r, g, b] = [16, 8, 0].map((s) => ((hex >> s) & 255) / 255)
    .map((c) => (c <= 0.03928 ? c / 12.92 : ((c + 0.055) / 1.055) ** 2.4));
  return 0.2126 * r + 0.7152 * g + 0.0722 * b;
};
const ratio = (a, b) => {
  const [hi, lo] = [luminance(a), luminance(b)].sort((x, y) => y - x);
  return (hi + 0.05) / (lo + 0.05);
};
for (const name of ["kLight", "kDark"]) {
  const block = theme.split(`constexpr Theme ${name}{`)[1].split("};")[0];
  const v = [...block.matchAll(/rgb\((0x[0-9A-Fa-f]{6})/g)].map((m) => Number(m[1]));
  const [background, surface, fill, , text, secondary, accent, onAccent, success, warning, danger] = v;
  const pairs = { text, secondary, accent, success, warning, danger };
  for (const [fg, color] of Object.entries(pairs))
    for (const [bg, back] of Object.entries({ background, surface, fill })) {
      const r = ratio(color, back);
      check(r >= 4.5, `${name} ${fg} on ${bg}: ${r.toFixed(2)}:1`);
    }
  check(ratio(onAccent, accent) >= 4.5, `${name} onAccent on accent: ${ratio(onAccent, accent).toFixed(2)}:1`);
}

// 2. Shuffle tables: shuffling with sv then inverse(sv) must be the identity.
const crypto = read("source/core/pkcrypto.cpp");
const numbers = (start) => crypto.split(start)[1].split("};")[0].match(/\d+/g).map(Number);
const flat = numbers("kBlockOrder[24][4] = {");
const inverse = numbers("kInverse[24] = {");
const order = Array.from({ length: 24 }, (_, i) => flat.slice(i * 4, i * 4 + 4));
const apply = (blocks, sv) => order[sv].map((from) => blocks[from]);
check(flat.length === 96 && inverse.length === 24, "table sizes");
check(new Set(order.map(String)).size === 24, "24 distinct block orders");
check(order.every((_, sv) => String(apply(apply("ABCD".split(""), sv), inverse[sv])) === "A,B,C,D"),
  "inverse table undoes every shuffle");

// 3. Includes.
const walk = (d) => readdirSync(join(root, d), { withFileTypes: true })
  .flatMap((e) => (e.isDirectory() ? walk(`${d}/${e.name}`) : [`${d}/${e.name}`]));
const files = [...walk("source"), ...walk("include"), ...walk("tests")].filter((f) => /\.(c|h)pp$/.test(f));
const missing = [];
for (const f of files)
  for (const m of read(f).matchAll(/#include "([^"]+)"/g))
    if (!existsSync(join(root, "include", m[1]))) missing.push(`${f} -> ${m[1]}`);
check(missing.length === 0, `project includes resolve (${files.length} files) ${missing.join(", ")}`);
check(files.filter((f) => /core\//.test(f)).every((f) => !/#include <3ds\.h>/.test(read(f))), "core/ is portable");
const names = files.filter((f) => f.startsWith("source/")).map((f) => f.split("/").pop());
check(new Set(names).size === names.length, "source file names are unique (flat object directory)");

process.exit(failures ? 1 : 0);
