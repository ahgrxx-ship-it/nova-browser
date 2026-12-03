"use strict";
(() => {
  const el = id => document.getElementById(id);
  const es = typeof document !== "undefined" && document.documentElement.lang === "es";
  const t = (english, spanish) => es ? spanish : english;
  const defaults = [
    ["Google", "https://www.google.com/", "google"],
    ["YouTube", "https://www.youtube.com/", "youtube"],
    ["Gmail", "https://mail.google.com/", "gmail"],
    ["GitHub", "https://github.com/", "github"]
  ];
  const key = "nort.home.shortcuts.v1";
  const wpKey = "nort.home.wallpaper.v1";
  // A local image used to live only as a blob: URL, which dies with the tab and
  // left the next session with an empty background. Custom wallpapers are now
  // downscaled and stored as data URLs bounded by the settings quota.
  const MAX_WALLPAPER_CHARS = 3000000;
  const WALLPAPER_SOURCES = ["default", "solid", "abstract", "custom"];
  const WALLPAPER_FITS = ["cover", "contain", "fill"];
  const WALLPAPER_POSITIONS = ["center", "top", "bottom", "left", "right"];
  const DATA_IMAGE = /^data:image\/(?:png|jpeg|webp);base64,[A-Za-z0-9+/=]+$/;
  function numberIn(value, min, max, fallback) {
    const parsed = Number(value);
    return Number.isFinite(parsed) ? Math.min(max, Math.max(min, Math.round(parsed))) : fallback;
  }
  function validWallpaperUrl(value) {
    // Local-only by design: the Home CSP has no remote img-src, so an https
    // wallpaper would silently fail. Only encoded image data is accepted.
    return typeof value === "string" && value.length <= MAX_WALLPAPER_CHARS &&
      DATA_IMAGE.test(value);
  }
  function sanitizeWallpaper(raw) {
    const source = raw && typeof raw === "object" ? raw : {};
    const customUrl = validWallpaperUrl(source.customUrl) ? source.customUrl : "";
    const requested = WALLPAPER_SOURCES.includes(source.source) ? source.source : "default";
    return {
      source: requested === "custom" && !customUrl ? "default" : requested,
      fit: WALLPAPER_FITS.includes(source.fit) ? source.fit : "cover",
      pos: WALLPAPER_POSITIONS.includes(source.pos) ? source.pos : "center",
      darkenTop: numberIn(source.darkenTop, 0, 100, 0),
      darkenBottom: numberIn(source.darkenBottom, 0, 100, 0),
      brightness: numberIn(source.brightness, 50, 150, 100),
      contrast: numberIn(source.contrast, 50, 150, 100),
      customUrl
    };
  }
  function safe(value) {
    if (typeof value !== "string" || value.length > 2048 || /[\s\\]/u.test(value)) return false;
    try {
      const u = new URL(value);
      return ["https:", "http:"].includes(u.protocol) && !u.username && !u.password &&
        u.hostname.toLowerCase().replace(/\.$/, "") !== "nort.invalid";
    } catch { return false; }
  }
  function validShortcut(value) {
    return Boolean(value) && safe(value.url) && typeof value.label === "string" &&
      value.label.trim().length > 0 && value.label.length <= 40;
  }
  // An empty list is valid and intentional: it means the user removed every
  // shortcut and the defaults must not come back on the next start.
  function sanitizeShortcuts(list) {
    if (!Array.isArray(list) || list.length > 12 || !list.every(validShortcut)) return null;
    return list.map(({label, url}) => ({label: label.trim(), url}));
  }
  function removeShortcut(list, url) {
    return list.filter(item => item.url !== url);
  }
  let items = defaults.map(([label, url]) => ({label, url}));
  try {
    const raw = localStorage.getItem(key);
    const list = raw && raw.length <= 32768 && JSON.parse(raw);
    const stored = sanitizeShortcuts(list);
    if (stored) items = stored;
  } catch { }
  let wpSettings = sanitizeWallpaper(null);
  try {
    const raw = localStorage.getItem(wpKey);
    wpSettings = sanitizeWallpaper(raw && JSON.parse(raw));
  } catch { }
  // Exposed for tests and diagnostics only; no DOM is touched above this guard.
  globalThis.__nortHomeSettings = {sanitizeWallpaper, validWallpaperUrl, sanitizeShortcuts, removeShortcut};
  if (typeof document === "undefined") return;
  const container = el("shortcuts-island");
  const title = t("Shortcuts", "Accesos directos");
  container.setAttribute("aria-label", title);
  el("query").placeholder = t("Search the web", "Busca en Internet");
  el("query").setAttribute("aria-label", el("query").placeholder);
  el("submit").setAttribute("aria-label", t("Search", "Buscar"));
  el("close").setAttribute("aria-label", t("Close", "Cerrar"));
  el("nameLabel").textContent = t("Name", "Nombre");
  el("save").textContent = t("Add shortcut", "Añadir acceso");
  function symbolFor(url) {
    return defaults.find(d => d[1] === url)?.[2] || "link";
  }
  function createTile(label, url, symbol) {
    const link = document.createElement("a");
    link.href = url;
    link.className = "tile";
    const glyph = document.createElement("span");
    glyph.className = "glyph";
    const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    svg.classList.add("icon");
    svg.setAttribute("aria-hidden", "true");
    const use = document.createElementNS(svg.namespaceURI, "use");
    use.setAttribute("href", "#" + symbol);
    svg.append(use); glyph.append(svg);
    const name = document.createElement("span");
    name.textContent = label;
    link.append(glyph, name);
    return link;
  }
  function persist(next) {
    try { localStorage.setItem(key, JSON.stringify(next)); }
    catch { el("feedback").textContent = t("Could not save shortcuts.", "No se pudieron guardar los accesos."); return false; }
    items = next; render(); return true;
  }
  function renderManager() {
    const rows = el("rows");
    rows.replaceChildren();
    for (const item of items) {
      const row = document.createElement("div");
      row.className = "saved-row";
      const name = document.createElement("span");
      name.textContent = item.label;
      const remove = document.createElement("button");
      remove.type = "button";
      remove.className = "iconbtn";
      remove.setAttribute("aria-label", t("Remove " + item.label, "Quitar " + item.label));
      const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
      svg.classList.add("icon");
      svg.setAttribute("aria-hidden", "true");
      const use = document.createElementNS(svg.namespaceURI, "use");
      use.setAttribute("href", "#x");
      svg.append(use);
      remove.append(svg);
      // Two-step confirmation without a native dialog: a blocked or suppressed
      // confirm() must never make removal impossible.
      let armed = false;
      remove.onclick = () => {
        if (!armed) {
          armed = true;
          remove.classList.add("armed");
          remove.setAttribute("aria-label",
            t("Confirm removing " + item.label, "Confirmar quitar " + item.label));
          el("feedback").textContent = t(
            "Press the same button again to remove this shortcut.",
            "Pulsa otra vez el mismo botón para quitar este acceso.");
          return;
        }
        if (persist(removeShortcut(items, item.url))) {
          el("feedback").textContent = t("Shortcut removed.", "Acceso eliminado.");
        }
      };
      row.append(name, remove);
      rows.append(row);
    }
    rows.hidden = items.length === 0;
  }
  function render() {
    container.replaceChildren();
    for (const item of items) {
      container.append(createTile(item.label, item.url, symbolFor(item.url)));
    }
    const edit = document.createElement("button");
    edit.className = "tile add-tile";
    edit.onclick = () => { renderManager(); el("editor").showModal(); };
    const glyph = document.createElement("span");
    glyph.className = "glyph";
    const svg = document.createElementNS("http://www.w3.org/2000/svg", "svg");
    svg.classList.add("icon");
    svg.setAttribute("aria-hidden", "true");
    const use = document.createElementNS(svg.namespaceURI, "use");
    use.setAttribute("href", "#plus");
    svg.append(use); glyph.append(svg);
    edit.append(glyph);
    container.append(edit);
    el("save").disabled = items.length >= 12;
    el("feedback").textContent = items.length >= 12 ? t("12 shortcuts maximum.", "Máximo 12 accesos.") : "";
    renderManager();
  }
  el("close").onclick = () => el("editor").close();
  el("add").onsubmit = event => {
    event.preventDefault();
    const url = el("address").value.trim(), label = el("label").value.trim();
    if (items.length >= 12 || !label || !safe(url) || items.some(x => x.url === new URL(url).href)) {
      el("feedback").textContent = t("Enter a new HTTP or HTTPS address and a name.", "Introduce un nombre y una dirección HTTP o HTTPS nueva."); return;
    }
    if (persist([...items, {label, url: new URL(url).href}])) {
      el("add").reset(); el("editor").close(); container.lastChild.focus();
    }
  };

  // Wallpaper
  function applyWallpaper(raw) {
    const settings = sanitizeWallpaper(raw);
    const root = document.documentElement;
    if (settings.source === "default") {
      root.style.setProperty("--wallpaper", "");
    } else if (settings.source === "solid") {
      root.style.setProperty("--wallpaper", "var(--obsidian)");
    } else if (settings.source === "abstract") {
      root.style.setProperty("--wallpaper", "radial-gradient(ellipse at 50% 50%, var(--graphite) 0%, var(--obsidian) 100%)");
    } else if (settings.source === "custom" && validWallpaperUrl(settings.customUrl)) {
      root.style.setProperty("--wallpaper", `url("${settings.customUrl}")`);
    }
    root.style.setProperty("--wp-fit", settings.fit);
    root.style.setProperty("--wp-pos", settings.pos);
    root.style.setProperty("--wp-darken-top", settings.darkenTop / 100);
    root.style.setProperty("--wp-darken-bottom", settings.darkenBottom / 100);
    root.style.setProperty("--wp-brightness", settings.brightness / 100);
    root.style.setProperty("--wp-contrast", settings.contrast / 100);
    updatePreview(settings);
  }
  function updatePreview(raw) {
    const settings = sanitizeWallpaper(raw);
    const img = el("wp-preview-img");
    const overlay = document.querySelector(".wp-overlay");
    if (settings.source === "default") {
      img.src = "";
      img.style.display = "none";
      overlay.style.background = "linear-gradient(180deg, rgba(0,0,0," + (settings.darkenTop/100) + ") 0%, rgba(0,0,0," + (settings.darkenBottom/100) + ") 100%)";
    } else if (settings.source === "solid") {
      img.src = "";
      img.style.display = "none";
      overlay.style.background = "linear-gradient(180deg, rgba(0,0,0," + (settings.darkenTop/100) + ") 0%, rgba(0,0,0," + (settings.darkenBottom/100) + ") 100%)";
    } else if (settings.source === "abstract") {
      img.src = "";
      img.style.display = "none";
      overlay.style.background = "linear-gradient(180deg, rgba(0,0,0," + (settings.darkenTop/100) + ") 0%, rgba(0,0,0," + (settings.darkenBottom/100) + ") 100%)";
    } else if (settings.source === "custom" && validWallpaperUrl(settings.customUrl)) {
      img.src = settings.customUrl;
      img.style.display = "block";
      img.style.objectFit = settings.fit;
      img.style.objectPosition = settings.pos;
      img.style.filter = "brightness(" + (settings.brightness/100) + ") contrast(" + (settings.contrast/100) + ")";
      overlay.style.background = "linear-gradient(180deg, rgba(0,0,0," + (settings.darkenTop/100) + ") 0%, rgba(0,0,0," + (settings.darkenBottom/100) + ") 100%)";
    }
  }
  function persistWallpaper(next) {
    const settings = sanitizeWallpaper(next);
    try { localStorage.setItem(wpKey, JSON.stringify(settings)); }
    catch {
      el("wp-feedback").textContent = t(
        "Could not save the wallpaper; choose a smaller image.",
        "No se pudo guardar el fondo; elige una imagen más pequeña.");
      return false;
    }
    wpSettings = settings;
    applyWallpaper(wpSettings);
    return true;
  }
  async function encodeWallpaper(file) {
    if (!file.type.startsWith("image/")) throw new Error("not an image");
    const bitmap = await createImageBitmap(file);
    try {
      const scale = Math.min(1, 2560 / Math.max(bitmap.width, bitmap.height));
      const canvas = document.createElement("canvas");
      canvas.width = Math.max(1, Math.round(bitmap.width * scale));
      canvas.height = Math.max(1, Math.round(bitmap.height * scale));
      const context = canvas.getContext("2d");
      if (!context) throw new Error("no canvas context");
      context.drawImage(bitmap, 0, 0, canvas.width, canvas.height);
      const encoded = canvas.toDataURL("image/webp", 0.85);
      if (!validWallpaperUrl(encoded)) throw new Error("encoding failed");
      return encoded;
    } finally {
      if (typeof bitmap.close === "function") bitmap.close();
    }
  }
  el("wp-btn").onclick = () => {
    el("wp-feedback").textContent = "";
    applyWallpaper(wpSettings);
    syncForm(wpSettings);
    el("wp-dialog").showModal();
  };
  el("wp-close").onclick = () => el("wp-dialog").close();
  el("wp-reset").onclick = () => {
    const defaults = sanitizeWallpaper(null);
    wpSettings = defaults;
    syncForm(defaults);
    updatePreview(defaults);
  };
  el("wp-apply").onclick = () => {
    const settings = sanitizeWallpaper(readForm());
    if (!persistWallpaper(settings)) return;
    el("wp-dialog").close();
  };
  el("wp-source").onchange = () => {
    const src = el("wp-source").value;
    el("wp-file-label").style.display = src === "custom" ? "block" : "none";
    const settings = readForm();
    updatePreview(settings);
  };
  el("wp-file").onchange = async e => {
    const file = e.target.files[0];
    if (!file) return;
    if (!file.type.startsWith("image/")) { el("wp-file").value = ""; return; }
    el("wp-feedback").textContent = t("Processing image…", "Procesando imagen…");
    try {
      const encoded = await encodeWallpaper(file);
      wpSettings.customUrl = encoded;
      el("wp-source").value = "custom";
      el("wp-file-label").style.display = "block";
      updatePreview({...readForm(), source: "custom", customUrl: encoded});
      el("wp-feedback").textContent = t("Image ready. Apply to keep it.", "Imagen lista. Aplica para conservarla.");
    } catch {
      el("wp-file").value = "";
      el("wp-feedback").textContent = t("Could not read that image.", "No se pudo leer esa imagen.");
    }
  };
  ["wp-fit","wp-pos","wp-darken-top","wp-darken-bottom","wp-brightness","wp-contrast"].forEach(id => {
    el(id).oninput = e => {
      if (id === "wp-darken-top") el("wp-darken-top-val").textContent = e.target.value + "%";
      if (id === "wp-darken-bottom") el("wp-darken-bottom-val").textContent = e.target.value + "%";
      if (id === "wp-brightness") el("wp-brightness-val").textContent = e.target.value + "%";
      if (id === "wp-contrast") el("wp-contrast-val").textContent = e.target.value + "%";
      updatePreview(readForm());
    };
  });
  function syncForm(s) {
    el("wp-source").value = s.source;
    el("wp-file-label").style.display = s.source === "custom" ? "block" : "none";
    el("wp-fit").value = s.fit;
    el("wp-pos").value = s.pos;
    el("wp-darken-top").value = s.darkenTop;
    el("wp-darken-top-val").textContent = s.darkenTop + "%";
    el("wp-darken-bottom").value = s.darkenBottom;
    el("wp-darken-bottom-val").textContent = s.darkenBottom + "%";
    el("wp-brightness").value = s.brightness;
    el("wp-brightness-val").textContent = s.brightness + "%";
    el("wp-contrast").value = s.contrast;
    el("wp-contrast-val").textContent = s.contrast + "%";
  }
  function readForm() {
    return {
      source: el("wp-source").value,
      fit: el("wp-fit").value,
      pos: el("wp-pos").value,
      darkenTop: parseInt(el("wp-darken-top").value, 10),
      darkenBottom: parseInt(el("wp-darken-bottom").value, 10),
      brightness: parseInt(el("wp-brightness").value, 10),
      contrast: parseInt(el("wp-contrast").value, 10),
      customUrl: wpSettings.customUrl
    };
  }
  applyWallpaper(wpSettings);
  render();
})();

// MONOCHROME (M0084): minimalist clock + light/dark theme toggle.
// Additive and self-contained; storage logic above is untouched.
(() => {
  if (typeof document === "undefined") return;
  const root = document.documentElement;
  const themeKey = "nort.home.theme.v1";
  const mq = window.matchMedia ? window.matchMedia("(prefers-color-scheme: light)") : null;
  function applyTheme(mode) {
    const resolved = mode === "light" || mode === "dark" ? mode : (mq && mq.matches ? "light" : "dark");
    root.dataset.theme = resolved;
    const btn = document.getElementById("theme-toggle");
    if (!btn) return;
    const use = btn.querySelector("use");
    if (use) use.setAttribute("href", resolved === "light" ? "#moon" : "#sun");
    const es = root.lang === "es";
    btn.setAttribute("aria-label", resolved === "light"
      ? (es ? "Cambiar a tema oscuro" : "Switch to dark theme")
      : (es ? "Cambiar a tema claro" : "Switch to light theme"));
  }
  let stored = null;
  try { stored = localStorage.getItem(themeKey); } catch { }
  applyTheme(stored);
  const btn = document.getElementById("theme-toggle");
  if (btn) btn.onclick = () => {
    const next = root.dataset.theme === "light" ? "dark" : "light";
    applyTheme(next);
    try { localStorage.setItem(themeKey, next); } catch { }
  };
  const timeEl = document.getElementById("clock-time");
  const zoneEl = document.getElementById("clock-zone");
  if (timeEl) {
    let fmt;
    try { fmt = new Intl.DateTimeFormat(undefined, { hour: "2-digit", minute: "2-digit", hour12: false }); } catch { fmt = null; }
    const tick = () => {
      try { timeEl.textContent = fmt ? fmt.format(new Date()) : new Date().toTimeString().slice(0, 5); }
      catch { timeEl.textContent = ""; }
    };
    tick();
    setInterval(tick, 15000);
    if (zoneEl) {
      try {
        const part = new Intl.DateTimeFormat("en", { timeZoneName: "short" }).formatToParts(new Date()).find(p => p.type === "timeZoneName");
        zoneEl.textContent = part ? part.value : "";
      } catch { zoneEl.textContent = ""; }
    }
  }
})();