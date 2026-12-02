"use strict";
(() => {
  const el = id => document.getElementById(id);
  const es = document.documentElement.lang === "es";
  const t = (english, spanish) => es ? spanish : english;
  const defaults = [
    ["Google", "https://www.google.com/", "google"],
    ["YouTube", "https://www.youtube.com/", "youtube"],
    ["Gmail", "https://mail.google.com/", "gmail"],
    ["GitHub", "https://github.com/", "github"]
  ];
  const key = "nort.home.shortcuts.v1";
  const wpKey = "nort.home.wallpaper.v1";
  function safe(value) {
    if (typeof value !== "string" || value.length > 2048 || /[\s\\]/u.test(value)) return false;
    try {
      const u = new URL(value);
      return ["https:", "http:"].includes(u.protocol) && !u.username && !u.password &&
        u.hostname.toLowerCase().replace(/\.$/, "") !== "nort.invalid";
    } catch { return false; }
  }
  let items = defaults.map(([label, url]) => ({label, url}));
  try {
    const raw = localStorage.getItem(key);
    const list = raw && raw.length <= 32768 && JSON.parse(raw);
    if (Array.isArray(list) && list.length <= 12 && list.every(x => x && safe(x.url) &&
        typeof x.label === "string" && x.label.trim() && x.label.length <= 40)) items = list;
  } catch { }
  let wpSettings = {
    source: "default",
    fit: "cover",
    pos: "center",
    darkenTop: 0,
    darkenBottom: 0,
    brightness: 100,
    contrast: 100,
    customUrl: ""
  };
  try {
    const raw = localStorage.getItem(wpKey);
    const parsed = raw && JSON.parse(raw);
    if (parsed && typeof parsed === "object") wpSettings = {...wpSettings, ...parsed};
  } catch { }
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
  function render() {
    container.replaceChildren();
    for (const item of items) {
      container.append(createTile(item.label, item.url, symbolFor(item.url)));
    }
    const edit = document.createElement("button");
    edit.className = "tile add-tile";
    edit.onclick = () => el("editor").showModal();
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
  function applyWallpaper(settings) {
    const root = document.documentElement;
    if (settings.source === "default") {
      root.style.setProperty("--wallpaper", "");
    } else if (settings.source === "solid") {
      root.style.setProperty("--wallpaper", "var(--obsidian)");
    } else if (settings.source === "abstract") {
      root.style.setProperty("--wallpaper", "radial-gradient(ellipse at 50% 50%, var(--graphite) 0%, var(--obsidian) 100%)");
    } else if (settings.source === "custom" && settings.customUrl) {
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
  function updatePreview(settings) {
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
    } else if (settings.source === "custom" && settings.customUrl) {
      img.src = settings.customUrl;
      img.style.display = "block";
      img.style.objectFit = settings.fit;
      img.style.objectPosition = settings.pos;
      img.style.filter = "brightness(" + (settings.brightness/100) + ") contrast(" + (settings.contrast/100) + ")";
      overlay.style.background = "linear-gradient(180deg, rgba(0,0,0," + (settings.darkenTop/100) + ") 0%, rgba(0,0,0," + (settings.darkenBottom/100) + ") 100%)";
    }
  }
  function persistWallpaper(next) {
    try { localStorage.setItem(wpKey, JSON.stringify(next)); }
    catch { }
    wpSettings = next; applyWallpaper(wpSettings);
  }
  el("wp-btn").onclick = () => {
    applyWallpaper(wpSettings);
    syncForm(wpSettings);
    el("wp-dialog").showModal();
  };
  el("wp-close").onclick = () => el("wp-dialog").close();
  el("wp-reset").onclick = () => {
    const defaults = {source:"default", fit:"cover", pos:"center", darkenTop:0, darkenBottom:0, brightness:100, contrast:100, customUrl:""};
    syncForm(defaults);
    updatePreview(defaults);
  };
  el("wp-apply").onclick = () => {
    const settings = readForm();
    persistWallpaper(settings);
    el("wp-dialog").close();
  };
  el("wp-source").onchange = () => {
    const src = el("wp-source").value;
    el("wp-file-label").style.display = src === "custom" ? "block" : "none";
    const settings = readForm();
    updatePreview(settings);
  };
  el("wp-file").onchange = e => {
    const file = e.target.files[0];
    if (!file) return;
    if (!file.type.startsWith("image/")) { el("wp-file").value = ""; return; }
    const url = URL.createObjectURL(file);
    el("wp-preview-img").src = url;
    el("wp-preview-img").style.display = "block";
    wpSettings.customUrl = url;
    updatePreview({...wpSettings, source:"custom", customUrl:url});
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