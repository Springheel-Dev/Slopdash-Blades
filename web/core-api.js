// The core (core.wasm, from importer/native/web_api.cpp) as two JavaScript calls:
//
//   const core = await loadCore();
//   core.resources(xexBytes)   [{ name, data }]: the .xex's resource packages
//   core.upgrade(xexBytes)     { scenes: [{ name, data }], failures: [lines] }
//
// Both throw an Error (the core's own message) if the .xex can't be read.
import SlopDashCore from "./core.js";

export async function loadCore(options = {}) {
  const m = await SlopDashCore(options);

  function call(fn, bytes) {
    const p = m._sd_alloc(bytes.length);
    m.HEAPU8.set(bytes, p);
    try {
      const n = fn(p, bytes.length);
      if (n < 0) throw new Error(m.UTF8ToString(m._sd_error()));
      const items = [];
      for (let i = 0; i < n; i++) {
        const at = m._sd_data(i), size = m._sd_size(i);
        // (copied out: the next call replaces the core's results)
        items.push({ name: m.UTF8ToString(m._sd_name(i)), data: m.HEAPU8.slice(at, at + size) });
      }
      return items;
    } finally {
      m._sd_free(p);
    }
  }

  return {
    resources: bytes => call(m._sd_resources, bytes),
    upgrade(bytes) {
      const scenes = call(m._sd_upgrade, bytes);
      const failures = m.UTF8ToString(m._sd_failures()).split("\n").filter(Boolean);
      return { scenes, failures };
    },
  };
}
