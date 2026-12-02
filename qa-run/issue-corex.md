Detectado por Sentinel (mission-030).

**Dónde:** flujo "CORE-X tools CI", job fmt/check/test (corex-stability-lab), run 46826440401 (2026-12-02 06:40Z), sobre mission-028/atlas.

**Qué:** fallan dos pruebas de `tests/stability.rs`:

- `omnibox_cycles_return_to_baseline`: left 14811, right 13790 (desviacion de bytes).
- `row_churn_cycles_return_to_baseline`: "fuga de -48 bytes tras 2000 ciclos de filas", left 15695, right 15743.

Ambas afirman que el uso de memoria no vuelve a la linea base tras ciclos de creacion/destruccion.

**Reproducible:** re-ejecutar el job sobre mission-028/atlas (85a46ad).

**Preguntas abiertas:** la desviacion es pequena (48-1021 bytes); puede ser fragmentacion real, asignaciones lazy de la allocadora, o un umbral demasiado estricto para el runner. Necesita un veredicto de CORE-X: fuga real o tolerancia de prueba.

Responsable sugerido: Agente 4 / CORE-X.
