# NORT — MONOCHROME DESIGN SYSTEM

Source of truth for every NORT surface. Generated with the **UI/UX Pro Max** skill
(`design-system/nort-browser/MASTER.md`, `tokens.css`, `tokens.json`) and adapted to the
founder's monochrome art direction. Style: **Liquid Glass** (Apple-aligned translucency,
lensing, fluid morph) rendered in a strict pearl→black monochrome ramp. No blue, no neon,
no gold. When a skill recommendation conflicts with this document, **this document wins**.

## 1. Color (dark — default)

| Token | Hex | Role |
|---|---|---|
| `--pearl` | `#F7F7F7` | Primary text / light accent |
| `--silver` | `#D8D8D8` | Secondary text, focus ring, primary button |
| `--smoke` | `#A0A0A0` | Muted text, placeholders |
| `--graphite` | `#252525` | Elevated hover surface |
| `--obsidian` | `#101113` | Base surface / card |
| `--deep` | `#08090A` | App background (darkest) |
| `--card` | `#17181A` | Floating card / search fill |
| `--line` | `#2C2C2E` | Hairline border |
| `--danger` | `#E0555C` | Destructive only |

Light variant (`[data-theme="light"]`): bg `#F7F7F7`, surface/card `#FFFFFF`, text `#08090A`,
muted `#6E6E70`, line `#D8D8D8`, line-strong `#A0A0A0`.

Contrast: body text ≥ 4.5:1 in both themes. Never gray-on-gray. Focus ring = `3px` `--silver` at 18% alpha.

## 2. Typography

- Stack: `"Segoe UI Variable Display", "Segoe UI Variable", "Segoe UI", system-ui, sans-serif` (Windows-native, no web-font dependency).
- Base 15px / line-height 1.5. Caption 12px. Title 20px. Display (Home wordmark) `clamp(40px,8vw,76px)`, weight 200, letter-spacing 0.34em.
- Tabular numerals for the clock. Uppercase + 0.22em tracking for labels/mottos.

## 3. Spacing (4 / 8 / 12 / 16 / 24 / 32)

`--s1..--s6 = 4,8,12,16,24,32`. Use only these. Gutter 8, card padding 16–24, sheet padding 24.

## 4. Radii

Control 10 · Field 14 · Card 18 · Sheet 22 · Pill 999. No toscos rectangles; pills for search/buttons.

## 5. Elevation / Glass

- Surface fill: `linear-gradient(180deg, var(--card), var(--surface))`.
- Hairline: `1px solid var(--line)`; hover → `var(--line-strong)`.
- Shadow: `0 10px 30px -12px rgba(0,0,0,.7)` (rest) → `0 14px 40px -12px rgba(0,0,0,.75)` (hover).
- Backdrop blur 10px on floating islands; static gradients only (no per-frame blur of the page).

## 6. Motion

Durations 120 / 180 / 280 ms; ease `cubic-bezier(.2,.8,.2,1)`. Hover 120ms, focus 180ms, entrance 280ms. `prefers-reduced-motion` disables transforms/animations. Exit faster than enter.

## 7. Iconography

SVG only (Lucide/Heroicons geometry), 1.65 stroke, round caps, `currentColor`. Never emoji. 20px default, 18px in tiles, 22px in search.

## 8. Ownership (no five systems)

| Area | Owner | Files |
|---|---|---|
| Tokens / Home / shell / integration | Director (this branch) | `src/liquid_tokens.h`, `resources/new_tab.html`, `resources/home.js` |
| Reusable components / icons / animation | OpenCode | `src/vector_icons.h`, `src/liquid_*` |
| Tabs / drag / gestures | Abacus | `src/tab_strip_plan.h`, `tab_manager.cpp` |
| Menus / dialogs / popups | Agent 2 | `src/main_menu.cpp`, `slate_dialog.h` |
| Internal screens / library / privacy | Verde | `src/library_panel.cpp`, `privacy_panel.cpp` |

Rule: consume tokens from `liquid_tokens.h` / `tokens.css`; do not hardcode hex in components.

## 9. Pre-delivery checklist (from skill)

- [ ] No emoji icons (SVG only) · [ ] pointer cursor on clickables · [ ] hover 120–300ms
- [ ] text contrast ≥ 4.5:1 (light+dark) · [ ] visible keyboard focus · [ ] reduced-motion respected
- [ ] responsive 375 / 768 / 1024 / 1440 · [ ] no horizontal scroll · [ ] 44px touch targets