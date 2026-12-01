# NORT Preview · problemas pendientes

Actualizado: 30 de noviembre de 2026. M014 / PR #16. No es una Beta validada.

| Prioridad | Problema y evidencia | Condición de cierre |
|---|---|---|
| Bloqueante Beta · reaparecido | 2e47510 pasó reapertura en CI, pero 19a758a volvió a fallar en Windows 46326957619: modo persistente espera Fixture fresh y segundo ciclo instalado espera Fixture retained; ambos observan Home. LoadURL fue solicitado con Home ready/frame valid. No demuestra pérdida de cookies ni causa exacta. | Reproductor controlado y corrección de la carrera con validación de ambos ciclos; no añadir reintentos arbitrarios de navegación. |
| Corregido en 8127d71 | Restaurar HTTP 404 dejaba la pestaña restaurándose en 6690d91. Corrección 8127d71 y prueba 404/503 aprobadas en Windows CI 46292628137. | Cargar error, cambiar de pestaña, volver y conservar URL/orden/selección. |
| Bloqueante de entrega | GitHub rechazó artefactos por cuota. Los commits sí pueden subirse. No se han borrado paquetes ni habilitado pagos. | Paquetes descargables y hashes comprobados; no anunciar un instalador nuevo mientras falte. |
| Alta | Falta certificar el estado de parches del CEF fijado frente al upstream vigente. | Revisión de seguridad de la versión que se distribuirá y proceso de actualización definido. |
| Alta | Google autenticado, edición de documentos y Meet no validados con cuenta autorizada. Ventanas emergentes bloqueadas y permisos sin panel por sitio. | Procedimiento de GOOGLE-ECOSYSTEM.md y matriz con evidencia; sin suplantar UA ni extraer credenciales. |
| Limitación residual | CreateBrowserSync sigue en el hilo UI, aunque 2e47510 acota el fondo a una vista y pasó la prueba serial de cinco páginas. | Medir latencia real antes de decidir una integración asíncrona; no se promete que crear una vista sea instantáneo. |
| Media | El antiguo 0xc0000005 del sondeo GNU SQLite separado sigue sin causa establecida. Las pruebas MSVC no lo dan por resuelto. | Reproducción mínima con herramienta/ABI identificados y diagnóstico; conservar ambos resultados. |
| Media | H.264/AAC no anunciados por la distribución probada; no hay comparativa de vídeo completa frente a Chrome. | Soporte real, condiciones legales y mediciones equivalentes documentados. |

Contraseñas, autocompletado personal, extensiones y Sync siguen deshabilitados/no
implementados. Tampoco se ofrece protección antiphishing propia verificada ni
actualización automática autenticada. Los paquetes existentes no tienen firma
Authenticode. No utilizar cuentas personales para las pruebas automatizadas.
