/*
 * NORT — M0088 visual laboratory
 *
 * Three material proposals, one skeleton. The chrome is identical in all three;
 * only the material, the ink and the light change. That is deliberate: it is
 * the only way to compare them honestly.
 *
 * Every control below is described by the same record the native shell uses
 * (role, state, light position), so what you see here is what the Win32 code
 * paints, not a mock-up of it.
 */
(function () {
  const $ = (s, r = document) => r.querySelector(s);
  const $$ = (s, r = document) => Array.from(r.querySelectorAll(s));

  /* ---------------------------------------------------------------- materials */
  // The chosen proposal: the pearl canvas, with the obsidian field and the
  // obsidian strip. Light where the eye rests, dark where the hand acts.
  const MATERIALS = {
    obsidian: {
      name: 'Liquid Obsidian',
      note: 'Cristal oscuro, profundidad y elegancia',
      vars: {
        '--canvas': '#07070A',
        '--chrome': 'linear-gradient(180deg, #1A1A1F 0%, #121216 100%)',
        '--chrome-solid': '#141418',
        '--strip': '#0B0B0E',
        '--plate-top': '#26262B',
        '--plate-bottom': '#17171B',
        '--plate-border': 'rgba(255,255,255,.085)',
        '--plate-sheen': 'rgba(255,255,255,.10)',
        '--field-top': '#16161A',
        '--field-bottom': '#0E0E12',
        '--field-border': 'rgba(255,255,255,.075)',
        '--hairline': 'rgba(255,255,255,.06)',
        '--ink': '#F2F2F5',
        '--ink-dim': '#B4B4BC',
        '--ink-faint': '#74747E',
        '--wash': 'rgba(255,255,255,.075)',
        '--wash-strong': 'rgba(255,255,255,.13)',
        '--accent': '#EDEDF1',
        '--shadow': '0 18px 44px rgba(0,0,0,.72), 0 2px 8px rgba(0,0,0,.5)',
        '--glow': 'rgba(255,255,255,.30)',
        '--radius-window': '12px',
      },
      grain: 0.05,
    },
    pearl: {
      name: 'Pearl Duality',
      note: 'Lienzo claro, cristal oscuro: el contraste que faltaba',
      vars: {
        '--canvas': '#F5F4F1',
        '--chrome': 'linear-gradient(180deg, #FCFBF8 0%, #EFEEE9 100%)',
        '--chrome-solid': '#FBFAF7',
        '--strip': '#E9E7E2',
        '--plate-top': '#FFFFFF',
        '--plate-bottom': '#F7F6F2',
        '--plate-border': 'rgba(28,25,23,.13)',
        '--plate-sheen': 'rgba(255,255,255,1)',
        '--field-top': '#1B1B20',
        '--field-bottom': '#101014',
        '--field-border': 'rgba(255,255,255,.10)',
        '--hairline': 'rgba(28,25,23,.11)',
        '--ink': '#14120F',
        '--ink-dim': '#494440',
        '--ink-faint': '#8A857D',
        '--wash': 'rgba(28,25,23,.055)',
        '--wash-strong': 'rgba(28,25,23,.10)',
        '--accent': '#14120F',
        '--shadow': '0 22px 50px rgba(56,48,36,.20), 0 2px 6px rgba(56,48,36,.10)',
        '--glow': 'rgba(20,18,15,.26)',
        '--radius-window': '12px',
      },
      grain: 0.03,
    },
    future: {
      name: 'Monochrome Future',
      note: 'Minimalismo futurista y precisión visual',
      vars: {
        '--canvas': '#000000',
        '--chrome': 'linear-gradient(180deg, #0E0E10 0%, #08080A 100%)',
        '--chrome-solid': '#0A0A0C',
        '--strip': '#000000',
        '--plate-top': '#131316',
        '--plate-bottom': '#0C0C0E',
        '--plate-border': 'rgba(255,255,255,.11)',
        '--plate-sheen': 'rgba(255,255,255,.14)',
        '--field-top': '#0C0C0E',
        '--field-bottom': '#050506',
        '--field-border': 'rgba(255,255,255,.10)',
        '--hairline': 'rgba(255,255,255,.055)',
        '--ink': '#FFFFFF',
        '--ink-dim': '#A9A9B2',
        '--ink-faint': '#5E5E66',
        '--wash': 'rgba(255,255,255,.06)',
        '--wash-strong': 'rgba(255,255,255,.14)',
        '--accent': '#FFFFFF',
        '--shadow': '0 20px 50px rgba(0,0,0,.85), 0 0 0 1px rgba(255,255,255,.04)',
        '--glow': 'rgba(255,255,255,.45)',
        '--radius-window': '8px',
      },
      grain: 0.0,
    },
  };

  /* ------------------------------------------------------------------- icons */
  // 24-unit geometry on a 32 box, 1.7 stroke, round caps: the same optical rules
  // as the native vector_icons.h, so the preview cannot drift from the shell.
  const ICONS = {
    back: 'M19 10 L12 16 L19 22',
    forward: 'M13 10 L20 16 L13 22',
    reload: 'M22 16a6 6 0 1 1-2-4.5 M22 10v5h-5',
    plus: 'M16 10v12 M10 16h12',
    search: 'M15 21a5.2 5.2 0 1 1 0-10.4 5.2 5.2 0 0 1 0 10.4 Z M19.6 19.6 L23 23',
    star: 'M16 9.5l2 4.4 4.8.6-3.5 3.3.9 4.7-4.2-2.3-4.2 2.3.9-4.7-3.5-3.3 4.8-.6z',
    menu: 'M11 16h.01 M16 16h.01 M21 16h.01',
    download: 'M16 9v9 M12 14l4 4 4-4 M10 21h12',
    profile: 'M16 11.5a3 3 0 1 0 0 6 3 3 0 0 0 0-6Z M16 9a7 7 0 1 0 0 14 7 7 0 0 0 0-14Z',
    overflow: 'M12 16h.01 M16 16h.01 M20 16h.01',
    close: 'M12 12l8 8 M20 12l-8 8',
    lock: 'M13 16v-2.4a3 3 0 0 1 6 0V16 M11.8 16h8.4v6.2h-8.4z',
    globe: 'M16 10a6 6 0 1 0 0 12 6 6 0 0 0 0-12Z M10 16h12 M16 10c2.4 2.4 2.4 9.6 0 12 M16 10c-2.4 2.4-2.4 9.6 0 12',
    volume: 'M11 13h3l4-3.5v13L14 19h-3z M20 13.2a4 4 0 0 1 0 5.6',
    pin: 'M16 10l3 3-3 3-1-1-2.5 2.5L13 21l-2-2-3.5 3.5 M13 12l3 3',
    chevron: 'M13 13l3 3 3-3',
    check: 'M11 16.5l3 3 6-7',
    shield: 'M16 9.5l6 2.2v5.6c0 3.4-2.4 5.7-6 7-3.6-1.3-6-3.6-6-7v-5.6z',
    minimize: 'M12 16h8',
    maximize: 'M12 12h8v8h-8z',
    restore: 'M14 12h6v6h-6z M12 14v-2h6',
    find: 'M14.5 20a5.5 5.5 0 1 1 0-11 5.5 5.5 0 0 1 0 11Z M18.6 18.6L23 23',
    group: 'M10 12h8v8h-8z M14 12V8h8v8h-4',
  };

  function icon(name, cls) {
    return `<svg class="i ${cls || ''}" viewBox="0 0 32 32" aria-hidden="true">
      <path d="${ICONS[name] || ''}" /></svg>`;
  }

  /* --------------------------------------------------------------- the chrome */
  const TABS = [
    { title: 'GitHub · Change is constant', icon: 'globe', state: 'idle' },
    { title: 'YouTube', icon: 'video', state: 'active', audio: true, loading: true },
    { title: 'Documentación de Rust', icon: 'globe', state: 'idle', group: 1 },
    { title: 'M0088 · Monochrome', icon: 'globe', state: 'idle', group: 1 },
    { title: 'NORT Home', icon: 'globe', state: 'idle' },
  ];

  function tabEl(tab, i) {
    const cls = ['tab', tab.state, tab.group ? 'grouped' : '', tab.loading ? 'loading' : '']
      .filter(Boolean).join(' ');
    const glyph = tab.icon === 'video'
      ? `<span class="favicon favicon-video"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M9 7.5l7 4.5-7 4.5z" fill="currentColor" stroke="none"/></svg></span>`
      : `<span class="favicon">${icon(tab.icon)}</span>`;
    return `<div class="${cls}" data-tab="${i}" role="tab" tabindex="0"
      aria-selected="${tab.state === 'active'}">
      ${tab.group ? '<span class="tab-group-rail"></span>' : ''}
      ${glyph}
      <span class="tab-title">${tab.title}</span>
      ${tab.audio ? `<span class="tab-audio">${icon('volume')}</span>` : ''}
      <span class="tab-close">${icon('close')}</span>
      <span class="tab-progress"></span>
    </div>`;
  }

  function chromeHTML() {
    return `
    <div class="window" data-window>
      <div class="caption" data-drag>
        <span class="caption-mark" aria-hidden="true">
          <svg viewBox="0 0 24 24"><path d="M6 18V6l12 12V6" /></svg>
        </span>
        <span class="caption-title">NORT Browser — <span data-status>Monochrome</span></span>
        <div class="captions">
          <button class="caption-btn" data-caption="min" aria-label="Minimizar">${icon('minimize')}</button>
          <button class="caption-btn" data-caption="max" aria-label="Maximizar">${icon('maximize')}</button>
          <button class="caption-btn danger" data-caption="close" aria-label="Cerrar">${icon('close')}</button>
        </div>
      </div>

      <div class="strip" data-strip>
        <button class="tab-add" aria-label="Nueva pestaña">${icon('plus')}</button>
        <div class="tabs" data-tabs>${TABS.map(tabEl).join('')}</div>
        <div class="strip-tail">
          <button class="ghost-btn" data-tip="Buscar en la página" aria-label="Buscar en la página">${icon('find')}</button>
          <button class="ghost-btn" aria-label="Lista de pestañas">${icon('overflow')}</button>
        </div>
      </div>

      <div class="toolbar">
        <div class="nav-group">
          <button class="ghost-btn" data-nav="back" aria-label="Atrás">${icon('back')}</button>
          <button class="ghost-btn" data-nav="forward" aria-label="Adelante">${icon('forward')}</button>
          <button class="ghost-btn" data-nav="reload" aria-label="Recargar">${icon('reload')}</button>
        </div>
        <div class="field" data-field>
          <span class="field-security" data-security="secure">${icon('lock')}</span>
          <input class="field-input" value="nort://monochrome" aria-label="Dirección" spellcheck="false" />
          <span class="field-actions">
            <button class="ghost-btn small" aria-label="Añadir favorito">${icon('star')}</button>
            <button class="ghost-btn small" aria-label="Buscar">${icon('search')}</button>
          </span>
        </div>
        <div class="action-group">
          <button class="capsule" aria-label="Descargas">${icon('download')}</button>
          <button class="capsule" aria-label="Perfil y ajustes">${icon('profile')}</button>
          <button class="capsule" aria-label="Menú principal">${icon('menu')}</button>
        </div>
      </div>

      <div class="content">
        <div class="content-inner">
          <p class="content-eyebrow">nort://monochrome</p>
          <h1>Un navegador que se siente hecho para ti.</h1>
          <p class="content-lead">Cristal, luz y movimiento medido. Nada de lo que ves aquí
          existe por decoración: cada borde es una jerarquía y cada transición responde a un gesto.</p>
          <div class="content-cards">
            <div class="card"><span class="card-k">CPU en reposo</span><strong>0,52 %</strong><span class="card-n">de un núcleo</span></div>
            <div class="card"><span class="card-k">Fotograma</span><strong>16 ms</strong><span class="card-n">solo mientras algo se mueve</span></div>
            <div class="card"><span class="card-k">Dependencias</span><strong>0</strong><span class="card-n">sin Electron</span></div>
          </div>
        </div>
      </div>
    </div>

    <div class="suggestions" data-suggestions hidden>
      <div class="sug-row sel"><span class="sug-kind">${icon('globe')}</span><span class="sug-text">nort://monochrome</span><span class="sug-hint">Página interna</span></div>
      <div class="sug-row"><span class="sug-kind">${icon('search')}</span><span class="sug-text">nort monochrome design system</span><span class="sug-hint">Buscar</span></div>
      <div class="sug-row"><span class="sug-kind">${icon('star')}</span><span class="sug-text">NORT Design System</span><span class="sug-hint">Favorito</span></div>
    </div>

    <div class="tip" data-tip-el hidden></div>
    <div class="findbar" data-findbar hidden>
      <span class="find-icon">${icon('find')}</span>
      <input class="find-input" placeholder="Buscar en la página" aria-label="Buscar en la página" />
      <span class="find-count">3 de 12</span>
      <button class="ghost-btn small" aria-label="Anterior">${icon('back')}</button>
      <button class="ghost-btn small" aria-label="Siguiente">${icon('forward')}</button>
      <button class="ghost-btn small" aria-label="Cerrar">${icon('close')}</button>
    </div>`;
  }

  /* ---------------------------------------------------------------- behaviour */
  function mount(root) {
    root.innerHTML = chromeHTML();

    // Pointer-tracked light: the wash follows the cursor, so a wide control
    // reads as a surface with a light source instead of a switching rectangle.
    root.addEventListener('pointermove', (e) => {
      const el = e.target.closest('button, .tab, .field');
      if (!el) return;
      const r = el.getBoundingClientRect();
      el.style.setProperty('--light', ((e.clientX - r.left) / r.width).toFixed(3));
    });

    // Tabs: selection moves the plate, the plate is a material, not a border.
    const tabs = $('[data-tabs]', root);
    tabs.addEventListener('click', (e) => {
      const tab = e.target.closest('.tab');
      if (!tab) return;
      if (e.target.closest('.tab-close')) {
        tab.classList.add('leaving');
        setTimeout(() => tab.remove(), 160);
        return;
      }
      $$('.tab', tabs).forEach((t) => {
        t.classList.remove('active');
        t.classList.add('idle');
        t.setAttribute('aria-selected', 'false');
      });
      tab.classList.add('active');
      tab.classList.remove('idle');
      tab.setAttribute('aria-selected', 'true');
      $('[data-status]', root).textContent = tab.querySelector('.tab-title').textContent;
    });

    // Drag to reorder: rows slide, the rail shows where the tab will land.
    let drag = null;
    tabs.addEventListener('pointerdown', (e) => {
      const tab = e.target.closest('.tab');
      if (!tab || e.target.closest('.tab-close')) return;
      drag = { tab, x: e.clientX, moved: false };
      tab.setPointerCapture(e.pointerId);
    });
    tabs.addEventListener('pointermove', (e) => {
      if (!drag) return;
      if (!drag.moved && Math.abs(e.clientX - drag.x) < 4) return;
      drag.moved = true;
      drag.tab.classList.add('dragging');
      const over = document.elementFromPoint(e.clientX, e.clientY)?.closest('.tab');
      $$('.tab', tabs).forEach((t) => t.classList.remove('drop-before', 'drop-after'));
      if (over && over !== drag.tab) {
        const r = over.getBoundingClientRect();
        over.classList.add(e.clientX < r.left + r.width / 2 ? 'drop-before' : 'drop-after');
      }
    });
    tabs.addEventListener('pointerup', (e) => {
      if (!drag) return;
      if (drag.moved) {
        const target = $('.drop-before, .drop-after', tabs);
        if (target) {
          if (target.classList.contains('drop-before')) tabs.insertBefore(drag.tab, target);
          else tabs.insertBefore(drag.tab, target.nextSibling);
        }
        drag.tab.classList.remove('dragging');
      }
      $$('.tab', tabs).forEach((t) => t.classList.remove('drop-before', 'drop-after'));
      drag = null;
    });

    // Field focus reveals suggestions, Escape closes them.
    const field = $('[data-field]', root);
    const input = $('.field-input', root);
    const suggestions = $('[data-suggestions]', root);
    input.addEventListener('focus', () => {
      field.classList.add('focused');
      suggestions.hidden = false;
      input.select();
    });
    input.addEventListener('blur', () => {
      field.classList.remove('focused');
      setTimeout(() => { suggestions.hidden = true; }, 120);
    });
    input.addEventListener('keydown', (e) => {
      if (e.key === 'Escape') { suggestions.hidden = true; input.blur(); }
    });

    // Tooltips: one element, positioned from the control it describes.
    const tip = $('[data-tip-el]', root);
    root.addEventListener('pointerenter', (e) => {
      const target = e.target.closest('[data-tip]');
      if (!target) return;
      const r = target.getBoundingClientRect();
      tip.textContent = target.dataset.tip;
      tip.style.left = `${r.left + r.width / 2}px`;
      tip.style.top = `${r.bottom + 8}px`;
      tip.hidden = false;
      requestAnimationFrame(() => tip.classList.add('on'));
    }, true);
    root.addEventListener('pointerleave', () => {
      tip.classList.remove('on');
      tip.hidden = true;
    }, true);

    // Ctrl+F opens the find bar; Escape closes it.
    document.addEventListener('keydown', (e) => {
      const bar = $('[data-findbar]', root);
      if ((e.ctrlKey || e.metaKey) && e.key.toLowerCase() === 'f') {
        e.preventDefault();
        bar.hidden = false;
        $('.find-input', bar).focus();
      }
      if (e.key === 'Escape' && !bar.hidden) bar.hidden = true;
    });

    // Caption buttons answer under the pointer only.
    $$('[data-caption]', root).forEach((b) =>
      b.addEventListener('click', () => {
        if (b.dataset.caption === 'max') {
          const w = $('[data-window]', root);
          w.classList.toggle('maximised');
        }
      }));
  }

  /* ------------------------------------------------------------------ switch */
  function apply(key) {
    const m = MATERIALS[key];
    const rootEl = document.documentElement;
    // The material belongs to the stage, not to the document: the lab's own
    // chrome stays neutral so the two are never confused.
    const stage = $('[data-stage]');
    Object.entries(m.vars).forEach(([k, v]) => stage.style.setProperty(k, v));
    rootEl.dataset.material = key;
    stage.style.setProperty('--grain', m.grain);
    $$('[data-material-btn]').forEach((b) =>
      b.setAttribute('aria-pressed', String(b.dataset.materialBtn === key)));
    $$('[data-stage]').forEach((stage) => {
      if (stage.dataset.mounted) return;
      mount(stage);
      stage.dataset.mounted = '1';
    });
    $('[data-material-name]').textContent = m.name;
    $('[data-material-note]').textContent = m.note;
  }

  $$('[data-material-btn]').forEach((b) =>
    b.addEventListener('click', () => apply(b.dataset.materialBtn)));

  // A capture state, so the screenshots show the chrome and not the lab's own
  // demos: `?clean=1` keeps every overlay closed.
  if (new URLSearchParams(location.search).has('clean')) {
    document.documentElement.dataset.clean = '1';
  }

  // Hidden overlays are hidden by their own rule, not by the attribute: an
  // element that sets `display:flex` would otherwise win against [hidden].
  $$('[hidden]').forEach((el) => el.setAttribute('aria-hidden', 'true'));

  // `?m=pearl` opens on that proposal, so a capture needs no clicking.
  const wanted = new URLSearchParams(location.search).get('m');
  apply(MATERIALS[wanted] ? wanted : 'pearl');
})();
