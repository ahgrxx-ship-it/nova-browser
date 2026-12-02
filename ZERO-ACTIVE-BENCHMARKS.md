# ZERO ACTIVE — Benchmarks (solo datos reales)

## SQLite ops activas (medido)
`active_cpu_bench`, 2000 iteraciones, perfil sintético, release MSVC:

| op | total | por-op |
|---|---|---|
| visit | 2.156 s | 1.078 ms |
| bookmarked | 6.19 ms | 3.10 µs |
| list | 80.8 ms | 40.4 µs |
| suggest | 841.6 ms | 420.8 µs |

Lectura:
- `visit` lo domina el fsync FULL (durabilidad). No reducir sin pruebas de recuperación.
- `suggest` es el mayor coste evitable (escaneo con instr sobre 256+512 filas).
- `bookmarked`/`list` son baratos (índices/PK).

## Pendiente (sin datos, no inventar)
- CPU media/P95/P99 por proceso y hilo (ETW/WPR/Perfetto).
- FPS y fotogramas perdidos (YouTube 720p→4K60).
- ChatGPT/Docs/Gmail (JS pesado).
- Comparativa NORT vs Chrome/Edge con idéntica carga.

## Método
Mismo perfil sintético, misma versión, sin builds simultáneos; CPU normalizada a
todos los procesadores lógicos; separar pestañas cargadas de pendientes.