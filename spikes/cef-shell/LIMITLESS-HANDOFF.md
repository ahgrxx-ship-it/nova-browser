# LIMITLESS — handoff

## Estado

- Rama: `mission-062/project-limitless`, base `518af0b` de
  `mission-050/project-unity`. Publicada en el remoto autorizado
  `ahgrxx-ship-it/nova-browser`. `main` sin tocar, sin force push.
- Esquema SQLite: **v10**. FFI: **32** operaciones (sin cambios).
- Tests policy: **64/64**. Contratos: `ffi_operations` 32/32,
  `privacy_panel_contract` OK.
- Medido: inventario 20k filas **112,7 → 2,26 ms**; borrado selectivo 10k filas
  **80,3 → 17,2 ms** (este host, mismo fixture).

## Qué está hecho y dónde

| Archivo | Cambio |
|---|---|
| `policy/src/privacy.rs` | `migrate_hosts`, inventario por `GROUP BY host`, `clear_site(&mut, …)` en una transacción, test de escala |
| `policy/src/storage.rs` | esquema v10, `visit`/`toggle`/`bookmark` escriben `host` |
| `policy/src/migration.rs` | el import de favoritos escribe `host`; fixtures de test con la columna |
| `policy/src/storage_ffi.rs` | `PrivacyClear` pasa `&mut store.0`; nada más |

## Siguiente acción recomendada

1. **L-10**: medir `privacy::all` con 5.000 sitios. Si pesa en arranque,
   resolver permisos por host bajo demanda sin perder la caché actual.
   (Empezar por un test con 5.000 filas y `Instant`, como el de inventario.)
2. **L-11**: medir `sessions::save` con 50 pestañas y evitar escrituras cuando
   solo cambia el índice activo.
3. **L-12**: medir `Store::open` con 100 MB de base (`quick_check` incluido).
4. En Windows: `build.ps1`, `ctest`, Sentinel y perfilado real (L-20/L-23).

## Comandos

```bash
export PATH="$HOME/.cargo/bin:$PATH"
cd spikes/cef-shell/policy && cargo fmt --check && cargo test --locked
cd .. && python3 tests/ffi_operations_test.py . && python3 tests/privacy_panel_contract_test.py .

# Compilación de traducción Windows sin MSVC (Zig + cabeceras CEF 156):
ZIG=/tmp/zig-x86_64-linux-0.17.1/zig
CEF=/tmp/cefext/cef_binary_156.0.32+g3d1f4ab+chromium-156.0.8078.109_windows64_minimal
$ZIG c++ -target x86_64-windows-gnu -std=c++20 -c -DNOMINMAX -DUNICODE -D_UNICODE \
  -I "$CEF" -I /tmp/gen -I src -I resources src/cef_host.cpp -o /tmp/cef_host.obj
```

Push autorizado (nunca a `main`): `cloud_git push` con
`branch: mission-062/project-limitless`.

## Limitaciones que no se deben olvidar

- Nada de este bloque se ha ejecutado en Windows: no hay MSVC, SDK, `rc.exe` ni
  enlace. Las cifras son de Rust/SQLite en Linux, no del navegador.
- Sin token de GitHub no se puede ver ni corregir CI.
- Revertir a un binario v9 sobre una base v10 está bloqueado a propósito: no hay
  downgrade de esquema; restaurar copia o perfil nuevo.
- `native_shell`, `cef_host`, `main_menu`, `TabManager`, Home y Feather quedaron
  intactos en esta rama para no interferir con Verde. Los avances de UI y grupos
  de UNITY (`mission-050/project-unity` hasta `518af0b`) siguen ahí y esta rama
  los contiene.
