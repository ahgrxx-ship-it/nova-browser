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

// Shortcut management: removal must persist, including the empty list.
const { sanitizeShortcuts, removeShortcut } = context.__nortHomeSettings;
assert.ok(sanitizeShortcuts && removeShortcut, "home.js must expose shortcut helpers");
const stored = [
  { label: "  Google  ", url: "https://www.google.com/" },
  { label: "GitHub", url: "https://github.com/" },
];
const normalized = sanitizeShortcuts(stored);
assert.deepEqual(normalized.map(x => x.label), ["Google", "GitHub"]);
assert.notEqual(normalized[0], stored[0], "sanitizing must not alias stored rows");
assert.equal(stored[0].label, "  Google  ", "stored rows must not be mutated");

// An explicit empty list is valid: the user removed every shortcut and the
// defaults must not return on the next start.
assert.deepEqual([...sanitizeShortcuts([])], []);
assert.equal(sanitizeShortcuts(null), null);
assert.equal(sanitizeShortcuts({ length: 0 }), null);
assert.equal(sanitizeShortcuts([{ label: "x", url: "javascript:alert(1)" }]), null);
assert.equal(sanitizeShortcuts([{ label: "   ", url: "https://a.example/" }]), null);
assert.equal(sanitizeShortcuts([{ label: "x".repeat(41), url: "https://a.example/" }]), null);
assert.equal(sanitizeShortcuts(Array.from({ length: 13 }, (_, i) =>
  ({ label: "x" + i, url: "https://a.example/" + i }))), null);

const withoutGitHub = removeShortcut(normalized, "https://github.com/");
assert.deepEqual(withoutGitHub.map(x => x.url), ["https://www.google.com/"]);
assert.equal(normalized.length, 2, "removal must return a new list");
assert.equal(removeShortcut(normalized, "https://unknown.example/").length, 2);
assert.deepEqual([...sanitizeShortcuts(removeShortcut(normalized, "https://www.google.com/"))]
  .map(x => x.label), ["GitHub"]);
assert.deepEqual([...sanitizeShortcuts(removeShortcut(withoutGitHub, "https://www.google.com/"))], []);

console.log("home_settings: ok");
