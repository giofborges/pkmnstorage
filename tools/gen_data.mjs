// Builds romfs/data from PokeAPI's CSV files, which you download yourself
// (https://github.com/PokeAPI/pokeapi/tree/master/data/v2/csv):
//   pokemon_species.csv pokemon_stats.csv pokemon_species_names.csv
//   move_names.csv item_game_indices.csv item_names.csv
// Usage: node tools/gen_data.mjs <csv dir> [generation=6]
import { readFileSync, writeFileSync, mkdirSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";

const dir = process.argv[2];
const generation = Number(process.argv[3] ?? 6);
if (!dir) {
  console.error("Usage: node tools/gen_data.mjs <csv dir> [generation]");
  process.exit(1);
}
const out = join(dirname(fileURLToPath(import.meta.url)), "..", "romfs", "data");
mkdirSync(out, { recursive: true });

function parseLine(line) {
  const cells = [""];
  let quoted = false;
  for (let i = 0; i < line.length; i++) {
    const c = line[i];
    if (c === '"') {
      if (quoted && line[i + 1] === '"') { cells[cells.length - 1] += '"'; i++; }
      else quoted = !quoted;
    } else if (c === "," && !quoted) cells.push("");
    else cells[cells.length - 1] += c;
  }
  return cells;
}
function csv(name) {
  const lines = readFileSync(join(dir, name), "utf8").split(/\r?\n/).filter(Boolean);
  const head = parseLine(lines.shift());
  return lines.map((l) => Object.fromEntries(parseLine(l).map((v, i) => [head[i], v])));
}
function writeNames(file, map) {
  const max = Math.max(0, ...map.keys());
  const lines = Array.from({ length: max + 1 }, (_, i) => map.get(i) ?? "");
  writeFileSync(join(out, file), lines.join("\n") + "\n");
}
const english = (rows, key) =>
  new Map(rows.filter((r) => r.local_language_id === "9").map((r) => [Number(r[key]), r.name]));

const species = csv("pokemon_species.csv");
const maxId = Math.max(...species.map((s) => Number(s.id)));
const personal = Buffer.alloc((maxId + 1) * 8);
for (const s of species) personal[Number(s.id) * 8 + 6] = Number(s.growth_rate_id);
// stat_id: 1 HP, 2 Atk, 3 Def, 4 SpA, 5 SpD, 6 Spe. File order: HP Atk Def Spe SpA SpD.
const column = { 1: 0, 2: 1, 3: 2, 4: 4, 5: 5, 6: 3 };
for (const r of csv("pokemon_stats.csv")) {
  const id = Number(r.pokemon_id);
  if (id <= maxId && column[r.stat_id] !== undefined) personal[id * 8 + column[r.stat_id]] = Number(r.base_stat);
}
writeFileSync(join(out, "personal.bin"), personal);
writeNames("species.txt", english(csv("pokemon_species_names.csv"), "pokemon_species_id"));
writeNames("moves.txt", english(csv("move_names.csv"), "move_id"));

// In-game item numbers differ from PokeAPI ids and per generation.
const itemNames = english(csv("item_names.csv"), "item_id");
const items = new Map(
  csv("item_game_indices.csv")
    .filter((r) => Number(r.generation_id) === generation)
    .map((r) => [Number(r.game_index), itemNames.get(Number(r.item_id)) ?? ""]),
);
writeNames("items.txt", items);
console.log("Wrote personal.bin, species.txt, moves.txt, items.txt to", out);
