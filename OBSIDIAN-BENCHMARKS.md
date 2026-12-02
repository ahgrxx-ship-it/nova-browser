# OBSIDIAN — Benchmarks (CPU)

## Método
Microbench `active_cpu_bench` (ops SQLite del worker) + `smoke.ps1` real.

## Resultado
- Build con menú/glyphs nuevos no añade timers ni invalidate en bucle.
- Rust 58/58, CTest 5/5, smoke ciclo 1 OK (sin regresión funcional).
- CPU: glyphs `thread_local` (sin recrear recursos por pintado); repintado on-demand.

## Pendiente (sin datos)
- CPU media/P95/P99 por proceso/hilo (ETW/WPR) con menú abierto vs cerrado.
- Comparativa NORT vs Chrome con idéntica carga.

## Baseline SQLite previo (referencia)
suggest 420µs · visit 1.08ms · list 40µs · bookmarked 3µs.