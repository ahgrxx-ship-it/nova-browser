# NORT Preview · problemas pendientes

Actualizado: 29 de noviembre de 2026. M014 / PR #16. No es una Beta validada.

| Prioridad | Problema y evidencia | Condición de cierre |
|---|---|---|
| Bloqueante | Reapertura persistente/portable: CI 46291694269 conservó la dirección sintética pero no recibió la segunda petición HTTP. No demuestra pérdida de cookies. | Navegación y persistencia verificadas tras reapertura con el cambio de envío de mensajes; no basta un reintento favorable. |
| Alta | Restaurar HTTP 404 dejaba la pestaña restaurándose en 6690d91. Corrección y prueba 404/503 en 8127d71, pendientes de Windows CI. | Cargar error, cambiar de pestaña, volver y conservar URL/orden/selección. |
| Bloqueante de entrega | GitHub rechazó artefactos por cuota. Los commits sí pueden subirse. No se han borrado paquetes ni habilitado pagos. | Paquetes descargables y hashes comprobados; no anunciar un instalador nuevo mientras falte. |
| Alta | Falta certificar el estado de parches del CEF fijado frente al upstream vigente. | Revisión de seguridad de la versión que se distribuirá y proceso de actualización definido. |
| Alta | Google autenticado, edición de documentos y Meet no validados con cuenta autorizada. Ventanas emergentes bloqueadas y permisos sin panel por sitio. | Procedimiento de GOOGLE-ECOSYSTEM.md y matriz con evidencia; sin suplantar UA ni extraer credenciales. |
| Alta | CreateBrowserSync se ejecuta en el hilo UI; RestoreIdle puede crear varias exclusiones consecutivamente. | Restauración de fondo acotada, con prioridad de navegación e interacción y prueba reproducible. |
| Media | El antiguo 0xc0000005 del sondeo GNU SQLite separado sigue sin causa establecida. Las pruebas MSVC no lo dan por resuelto. | Reproducción mínima con herramienta/ABI identificados y diagnóstico; conservar ambos resultados. |
| Media | H.264/AAC no anunciados por la distribución probada; no hay comparativa de vídeo completa frente a Chrome. | Soporte real, condiciones legales y mediciones equivalentes documentados. |

Contraseñas, autocompletado personal, extensiones y Sync siguen deshabilitados/no
implementados. Tampoco se ofrece protección antiphishing propia verificada ni
actualización automática autenticada. Los paquetes existentes no tienen firma
Authenticode. No utilizar cuentas personales para las pruebas automatizadas.
