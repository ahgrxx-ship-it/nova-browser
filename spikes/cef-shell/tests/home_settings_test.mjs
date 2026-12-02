// Regression tests for the pure wallpaper/URL rules in resources/home.js.
// The script exposes them through __nortHomeSettings before touching the DOM.
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";
import { dirname, join } from "node:path";
import vm from "node:vm";

const root = join(dirname(fileURLToPath(import.meta.url)), "..");
const source = readFileSync(join(root, "resources", "home.js"), "utf8");
const context = { URL, console };
context.globalThis = context;
vm.runInNewContext(source, context, { filename: "home.js" });
const { sanitizeWallpaper, validWallpaperUrl } = context.__nortHomeSettings;
assert.ok(sanitizeWallpaper && validWallpaperUrl, "home.js must expose its settings helpers");

const DATA_URL = "data:image/webp;base64,UklGRg==";

assert.equal(validWallpaperUrl(DATA_URL), true);
assert.equal(validWallpaperUrl("https://images.example.invalid/a.webp"), false);
for (const value of [
  "",
  "javascript:alert(1)",
  "blob:https://nort.invalid/1234",
  "data:text/html;base64,PHNjcmlwdD4=",
  "https://nort.invalid/wallpaper.png",
  "https://user:secret@images.example.invalid/a.png",
  "https://images.example.invalid/a<script>",
  `data:image/webp;base64,${"A".repeat(3_000_001)}`,
  "data:image/svg+xml;base64,PHN2Zz4=",
  null,
  42,
]) {
  assert.equal(validWallpaperUrl(value), false, `accepted ${String(value).slice(0, 40)}`);
}

const defaults = sanitizeWallpaper(null);
assert.deepEqual({ ...defaults }, {
  source: "default",
  fit: "cover",
  pos: "center",
  darkenTop: 0,
  darkenBottom: 0,
  brightness: 100,
  contrast: 100,
  customUrl: "",
});

// A dead blob: URL must never be persisted as a custom wallpaper.
assert.equal(sanitizeWallpaper({ source: "custom", customUrl: "blob:https://x/1" }).source, "default");
assert.equal(sanitizeWallpaper({ source: "custom", customUrl: DATA_URL }).source, "custom");

// Corrupt or hostile stored values are clamped instead of reaching CSS or the DOM.
const repaired = sanitizeWallpaper({
  source: "custom",
  customUrl: DATA_URL,
  fit: "stretch",
  pos: "somewhere",
  darkenTop: 999,
  darkenBottom: "nope",
  brightness: -40,
  contrast: "120",
});
assert.equal(repaired.fit, "cover");
assert.equal(repaired.pos, "center");
assert.equal(repaired.darkenTop, 100);
assert.equal(repaired.darkenBottom, 0);
assert.equal(repaired.brightness, 50);
assert.equal(repaired.contrast, 120);
assert.equal(repaired.customUrl, DATA_URL);

// Empty and unknown sources fall back to the default gradient.
for (const source of ["", "image", null, 7]) {
  assert.equal(sanitizeWallpaper({ source }).source, "default");
}

console.log("home_settings: ok");
