Detectado por Sentinel (mission-030).

**Dónde:** flujo "Rust foundation CI" sobre mission-028/atlas, 2026-12-02.

**Qué:** el mismo commit da fallo (06:39Z, run 46826385430) y exito (06:40Z, run 46826440180) en ejecuciones consecutivas. CORE-X tools CI tambien alterna.

**Hipotesis:** inestabilidad del entorno de runner (cache/carga del host), no del codigo. No hay log del fallo disponible en ese run (expirado o incompleto).

**Peticion:** guardar los logs del fallo la proxima vez que ocurra y anadir `--verbose`; si es del entorno, valorar un reintento automatico de 1 vez solo para ese job con la causa registrada.

Responsable sugerido: Codex (propietario de los workflows).
