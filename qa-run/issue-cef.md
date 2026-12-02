Detectado por Sentinel (mission-030).

**Dónde:** flujo "Windows CEF prototype", PR de integración sobre mission-028/atlas, run 46826440229 (2026-12-02 06:53Z).

**Qué:** dos pasos fallan con `RuntimeError: Bootstrap timeout` (benchmark_tree.py:138) en "progressive restore" y "confirmed unload". Después, "Build private Windows distributions" falla: `cargo` no puede descargar `rsqlite-vfs 0.2.0` porque se ejecuta con `--offline`, y `package.ps1` lanza "Could not identify Rust dependency licenses".

**Reproducible:** re-ejecutar el flujo sobre mission-028/atlas (85a46ad).

**Sugerencias:** precachear `rsqlite-vfs` en el paso de setup antes del empaquetado; para el Bootstrap timeout, comparar con la pasada local (la prueba local de arranque pasa en ~8 s contra M0028-Atlas), quizá el runner tarda mas de 35 s en mostrar NORT Home.

Responsable sugerido: Codex (integracion/empaquetado).
