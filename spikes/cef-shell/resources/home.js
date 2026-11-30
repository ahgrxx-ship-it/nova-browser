"use strict";
(() => {
  const el = id => document.getElementById(id);
  const es = document.documentElement.lang === "es";
  const t = (english, spanish) => es ? spanish : english;
  el("spaceLabel").textContent = t("Your space", "Tu espacio");
  const defaults = [
    ["Google", "https://www.google.com/", "google"],
    ["YouTube", "https://www.youtube.com/", "youtube"],
    ["Gmail", "https://mail.google.com/", "gmail"],
    ["GitHub", "https://github.com/", "github"]
  ];
  const key = "nort.home.shortcuts.v1";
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
  } catch { /* Usable defaults when the store is unavailable. */ }
  const title = t("Shortcuts", "Accesos directos");
  el("heading").textContent = title;
  el("shortcuts").setAttribute("aria-label", title);
  el("query").placeholder = t("Search the web", "Busca en Internet");
  el("query").setAttribute("aria-label", el("query").placeholder);
  el("submit").setAttribute("aria-label", t("Search", "Buscar"));
  el("close").setAttribute("aria-label", t("Close", "Cerrar"));
  el("nameLabel").textContent = t("Name", "Nombre");
  el("save").textContent = t("Add shortcut", "Añadir acceso");
  function tile(node, label, symbol) {
    node.classList.add("tile");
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
    node.append(glyph, name);
    return node;
  }
  function persist(next) {
    try { localStorage.setItem(key, JSON.stringify(next)); }
    catch { el("feedback").textContent = t("Could not save shortcuts.", "No se pudieron guardar los accesos."); return false; }
    items = next; render();return true;
  }
  function render() {
    const nav = el("shortcuts"), rows = el("rows");
    nav.replaceChildren(); rows.replaceChildren();
    for (const [i, item] of items.entries()) {
      const link = document.createElement("a");
      link.href = item.url;
      nav.append(tile(link, item.label, defaults.find(d => d[1] === item.url)?.[2] || "link"));
      const row = document.createElement("div"), remove = document.createElement("button");
      row.className = "saved"; row.textContent = item.label;
      remove.className = "iconbtn"; remove.textContent = "−";
      remove.setAttribute("aria-label", t("Remove ", "Quitar ") + item.label);
      remove.onclick = () => { if (persist(items.filter((_, index) => index !== i))) el("close").focus(); };
      row.append(remove); rows.append(row);
    }
    const edit = document.createElement("button");
    edit.className = "edit"; edit.onclick = () => el("editor").showModal();
    nav.append(tile(edit, t("Customize", "Personalizar"), "plus"));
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
    if (persist([...items, {label, url:new URL(url).href}])) {
      el("add").reset(); el("editor").close(); el("shortcuts").lastChild.focus();
    }
  };
  render();
})();
