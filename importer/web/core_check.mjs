// Checks the web build's core against the desktop importer: runs web/core.wasm
// (through web/core-api.js) on every .xex of the test set and compares each
// resource package and upgraded scene with core_reference.py's SHA-1s.
//
//   node importer/web/core_check.mjs [ImporterAssets/input] [importer/build/core_reference.json]
import { createHash } from "node:crypto";
import { readFileSync } from "node:fs";
import { dirname, join, resolve } from "node:path";
import { fileURLToPath } from "node:url";
import { loadCore } from "../../web/core-api.js";

const REPO = resolve(dirname(fileURLToPath(import.meta.url)), "..", "..");
const src = process.argv[2] || join(REPO, "ImporterAssets", "input");
const ref = JSON.parse(readFileSync(process.argv[3] || join(REPO, "importer", "build", "core_reference.json"), "utf8")).modules;

const sha1 = b => createHash("sha1").update(b).digest("hex");
const byName = items => Object.fromEntries(items.map(i => [i.name, sha1(i.data)]));
const same = (a, b) => JSON.stringify(Object.entries(a).sort()) === JSON.stringify(Object.entries(b).sort());

const core = await loadCore();
let bad = 0;
for (const [mod, want] of Object.entries(ref)) {
  const t = performance.now();
  const file = readFileSync(join(src, mod));
  const res = byName(core.resources(file));
  const up = core.upgrade(file);
  const scn = byName(up.scenes);
  const ok = { resources: same(res, want.resources), scenes: same(scn, want.scenes),
               failures: JSON.stringify(up.failures) === JSON.stringify(want.failures) };
  const pass = ok.resources && ok.scenes && ok.failures;
  bad += !pass;
  console.log(`${pass ? "ok  " : "DIFF"} ${mod}: ${Object.keys(res).length} resources, ${Object.keys(scn).length} scenes` +
              `, ${up.failures.length} failed (${Math.round(performance.now() - t)} ms)` +
              (pass ? "" : ` ${JSON.stringify(ok)}`));
}
console.log(bad ? `${bad} of ${Object.keys(ref).length} modules differ` : `all ${Object.keys(ref).length} modules match`);
process.exit(bad ? 1 : 0);
