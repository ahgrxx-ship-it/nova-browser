# MONOCHROME INTERFACE — Inventory (M0085)

Inventory of every menu, dialog, popup and panel in `spikes/cef-shell`, with the
remodeling proposal. Base: `mission-082/project-unification` (ef663c0).

## Design language

One neutral ramp, no hue: obsidian `#0C0C0E`, graphite `#18181B`, smoke `#26262A`,
silver `#D6D6D8`, pearl `#F5F5F5`, muted silver `#A7A7AB`, graphite edge `#3A3A3E`.
Accent = silver (light), never blue. The compass/feather stays the product mark.
Windows high-contrast always wins. Repaint on demand; no animation engine.

## Shared styling engine (single point of change)

| File | Role |
| --- | --- |
| `src/slate_tokens.h` | Palette mirrors for every owner-drawn dialog/panel. **Was blue `#5268D9`; now silver.** |
| `src/slate_dialog.h` | `Theme`: background/surface/selection/ink/border, owner-draw buttons, list rows, focus. Drives all dialogs. |
| `src/liquid_tokens.h` | D2D monochrome ramp (obsidian→silver) for the native chrome and flyouts. Already hue-free. |
| `src/liquid_paint.h` / `liquid_material.h` | Static gradient surfaces, Acrylic/Mica, rounded corners. |
| `src/vector_icons.h` | 30 original vector glyphs, one stroke weight, DPI-aware. |

Changing `slate_tokens.h` + the two stray blues re-skins Settings, Profiles,
Library, Privacy, Downloads, Feather, Text prompt and Bookmark import at once.

## Block 1 — Full inventory

### Main menu (Block 2)
- **Location:** `src/main_menu.cpp` (`ShowNortMenu`), invoked from `cef_host.cpp:336`.
- **Function:** floating command panel (popup, Acrylic, keyboard+pointer, DPI, scroll).
- **Current visual:** Liquid dark glass, silver accent, sections NAVIGATION/TABS/ZOOM/
  WORKSPACES/PERFORMANCE/ACCOUNT/SYSTEM/HELP, vector glyphs, hints, hover/pressed.
- **Problems:** light-mode glyph was blue (fixed); otherwise already monochrome.
- **Implementation:** owner-drawn popup `NortLiquidMenu`, `menu_layout.h` geometry.
- **Dependencies:** liquid_tokens/paint/material, vector_icons, profiles.
- **Proposal:** keep structure; guarantee monochrome in both modes; verify all ids map
  to real handlers; add disabled/pressed/focus states audit.

### Context menus (Block 3)
- **Link/image/text/selection/page:** `src/link_context_menu.cpp` (`LinkMenu::Show`),
  rows built by `link_menu.h::BuildLinkMenu` (pure, tested). Native `TrackPopupMenu`
  with a 16 ms CEF pump timer to avoid reentrancy.
- **Tab menu:** `cef_host.cpp:526` (`CreatePopupMenu` + `AppendMenuW`, ids 1–14).
- **Top bar / workspace menu:** `native_shell.cpp:490` (profile/workspace switch, checked).
- **History/favorites flyout:** `cef_host.cpp:2426` (nested submenus Open/Remove).
- **Current visual:** native Win32 menus (system drawn).
- **Problems:** native menus cannot be recolored without owner-draw; risk of reentrancy.
- **Proposal:** investigate `WM_MEASUREITEM`/`WM_DRAWITEM` owner-draw on the popup, or a
  custom popup window like the main menu, WITHOUT breaking keyboard/accessibility or the
  CEF pump. Keep Genesis functionality and command ids. Do not touch Codex-owned
  `cef_host.cpp` close/async paths.

### Settings (Block 4)
- **Location:** `profiles.cpp` `SettingsDialog` (resource 160), category listbox 161 +
  content listbox 162 + Profiles button.
- **Current visual:** slate dark, blue accent (now silver).
- **Problems:** categories are General/Buscador/Descargas/Perfiles/Idioma/Acerca (real).
- **Proposal:** re-skin via slate tokens (done); verify only real options shown; group
  by category with the existing listbox navigation; premium switches/cards where the
  owner-draw theme already supports rows.

### Permission dialogs (Block 5)
- **Location:** `cef_host.cpp` permission prompts + `permission_policy.h` (pure policy).
- **Current visual:** `MessageBoxW` / slate.
- **Problems:** native MessageBox is generic.
- **Proposal:** route through a slate `Theme` dialog where feasible; keep origin clear;
  do NOT change permission policy.

### Popups / panels (Block 6)
- **Downloads:** `download_manager.cpp` (resource 240).
- **Feather:** `feather_engine.cpp` (resources 270/290).
- **Library:** `library_panel.cpp` (IDD_LIBRARY + edit bookmark).
- **Privacy:** `privacy_panel.cpp` (IDD_PRIVACY).
- **Text prompt:** `text_prompt.cpp` (IDD_TEXT_PROMPT).
- **Bookmark import:** `bookmark_import.cpp` (resources 370/120).
- **Find bar:** `find_bar.cpp`.
- **Current visual:** slate dark, blue accent (now silver).
- **Proposal:** all inherit the monochrome slate theme; verify shadows/radius/positioning
  and multi-monitor clamping.

### Microinteractions (Block 7)
- Hover/pressed/focus/disabled already implemented in `slate_dialog.h`
  (`TrackButton`, `Button`, `Row`) and `main_menu.cpp` (active/pressed/hover).
- **Proposal:** audit each control for the full state set; keep static (no engine).

## Shared-file coordination
- `cef_host.cpp`, `native_shell.cpp`, `storage_ffi.rs`, `liquid/*`, `CMakeLists.txt`:
  coordinate with Agent 4 / Abacus before editing. This mission avoids their close/async
  and storage internals; only additive UI/token changes are made here.