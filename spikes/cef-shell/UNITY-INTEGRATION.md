# UNITY — integración

## Rama y base

- `mission-050/project-unity` desde `mission-044/project-leviathan`
  (`760bc1b`), que conserva todo LEVIATHAN.
- Sin merges masivos ni force push. Cada aporte se integró por cherry-pick o
  importación de archivos, revisando primero su contenido.
- No se modificó `main` ni ninguna rama de otro agente.

## Aportes y método

| Local | Origen | Método | Resultado |
|---|---|---|---|
| `c34fd57` | Nexus `91454b6` | cherry-pick limpio | privacy + recovery + FFI v6 |
| `5532f23` | Sentinel `eead33d` | checkout de `tests/sentinel` + estado | arnés Windows |
| `41f28da` | Phantom `deed4b4` | cherry-pick limpio | cache de PIDs propios |
| `5e629c8` | Phantom `04777f4` | cherry-pick limpio | backoff del observador |
| `b3fd3ce` | Fortress `0a58595` | cherry-pick limpio | maintenance + docs |
| `cbf4149` | Fortress `7e0e863` | cherry-pick limpio | handoff |
| `1d04d30` | Phantom `618a49e` | cherry-pick limpio | ownership/handoff |
| — | Nexus `7b2702a`, Fortress `08571b9` | checkout de archivos | matriz + bench de integridad |

No hubo conflictos: los commits elegidos tocan Rust, tests o documentación que
no colisionan con la eliminación de sidebar ni con Home. Las ramas completas NO
se fusionaron porque arrastrarían el árbol anterior a M0040.

## Verificación en este host

```bash
# Rust raíz
cargo fmt --check && cargo check --locked && cargo test --locked

# Rust policy
cd spikes/cef-shell/policy
cargo fmt --check
cargo check --locked --examples
cargo test --locked          # 55/55

# C++ puro
cd ..
g++ -std=c++20 -Wall -Wextra -Werror -I src tests/tab_manager_test.cpp src/tab_manager.cpp -o /tmp/tm && /tmp/tm
g++ -std=c++20 -Wall -Wextra -Werror -I src tests/menu_layout_test.cpp -o /tmp/ml && /tmp/ml
g++ -std=c++20 -Wall -Wextra -Werror -I src tests/page_commands_test.cpp -o /tmp/pc && /tmp/pc
node tests/home_settings_test.mjs
cmake -DNORT_ROOT=$PWD -P tests/no_sidebar.cmake
cmake -DNORT_ROOT=$PWD -P tests/home_csp.cmake
```

Resultados: 29/29 raíz, 55/55 policy, C++ OK, guards OK.

## Compilación Windows (integrador)

```powershell
cd spikes/cef-shell
$env:CEF_ROOT = "<CEF Windows x64>"
./build.ps1 -BuildRoot <dir> -RustupHome <rustup> -CargoHome <cargo>
ctest --test-dir <build> -C Release --output-on-failure
python tests/sentinel/run_all.py --help   # revisar args antes de ejecutar
```

No se generó ningún binario, instalador ni SHA256 en esta rama. No se debe
actualizar `NORT Browser.lnk` desde Cloud.

## Riesgos al integrar

- `privacy`, `recovery` y `maintenance` aún no tienen consumidor C++: no
  presentarlos como funciones de producto.
- Phantom cachea PIDs sin `creation_time`: corregir antes de confiar en
  métricas de muchos procesos.
- Sentinel asume el árbol previo a M0040; sus pruebas son de comportamiento,
  no de código, y deben correr contra este candidato.
- El workflow Linux `leviathan-contracts` ejecuta contratos puros; su primera
  ejecución remota no se ha observado.
