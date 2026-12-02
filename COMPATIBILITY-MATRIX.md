# NORT Preview · matriz de compatibilidad

Checkpoint M014, 29 de noviembre de 2026. «Implementado» no equivale a «validado
para uso diario». Las pruebas con cuenta requieren intervención autorizada del
propietario; nunca se solicitan contraseñas a través de NORT.

| Capacidad | Evidencia disponible | Pendiente |
|---|---|---|
| HTTP/HTTPS, navegación, pestañas | Windows CI 46293811553 / 2e47510: temporal, persistente y portable aprobados | Comprobar el binario entregado cuando se desbloqueen artefactos |
| Persistencia SQLite y perfiles | MSVC, favoritos/sesiones, actualización 0.12 y desinstalación aprobados en CI 46293811553 | Actualización desde 0.13 y hacia la futura Beta |
| Sandbox de red | AppContainer comprobado en pruebas previas; flags de aislamiento conservados | Revalidar en cada binario de entrega; no sustituir la comprobación real por flags |
| Google Accounts / Gmail | Procedimiento manual en GOOGLE-ECOSYSTEM.md | Autenticación, redirecciones y persistencia legítimas con cuenta de prueba |
| Drive / Maps | Navegación pública observada en M012 | Cuenta, edición, permisos y persistencia |
| Docs / Sheets / Calendar / Meet | Sin validación autenticada | Cuenta de prueba, permisos por sitio, ventanas emergentes, edición y llamada |
| YouTube / HTML5 | AV1/VP9 disponibles en sondeo M012; reproducciones puntuales conservadas allí | Comparativa controlada 1080p60/4K60, códec, GPU y CPU |
| H.264/AAC / DRM | No se anuncia soporte probado | Distribución compatible, autorización/licencias y prueba real; no copiar componentes ajenos |
| Extensiones MV3 | Adapter actual Alloy; no administrador integrado ni prueba de compatibilidad | Evaluación aislada Chrome style y extensión local benigna; sin prometer Web Store |
| PDF, impresión, búsqueda, zoom y demás navegación diaria | Capacidades del motor no equivalen a integración de producto | Inventario y pruebas por función antes de etiquetar disponible |
| Navegación privada / permisos por sitio | No se declara integración completa | Contextos separados, UI explícita y pruebas de aislamiento |
| Contraseñas / autocompletado / NORT Sync | No disponibles | Arquitectura protegida, revisión de seguridad y pruebas sintéticas; mantener deshabilitados |

Iniciar sesión en un servicio de Google, conservar cookies localmente, importar
favoritos y sincronizar mediante Chrome Sync son capacidades distintas. Ninguna
validación de una de ellas demuestra las otras.


---

## Evidencia histórica conservada · Misión 009

Las limitaciones de esta sección corresponden a aquella versión; para el estado actual véase el checkpoint anterior.

# Compatibilidad de NORT · Misión 009

A = comprobada en el alcance indicado, B = desarrollo adicional, C = soporte parcial, D = restricción externa, E = ausente en la arquitectura entregada, F = pendiente de prueba.

| Función | Clase | Evidencia y límite |
| --- | --- | --- |
| HTTPS y pestañas | A | Ocho ciclos del commit c5c79b5 comprobaron navegación, favoritos, pestañas, cierre y AppContainer del servicio de red en Windows CI. |
| Cookies y localStorage | A para persistencia sintética | Una página loopback comprobó ambos almacenes en Windows CI. Cinco arranques en Windows 11 confirmaron persistencia y aislamiento entre los perfiles A y B, incluida la vuelta a A. |
| Google Search | C | Windows 11, 8b259cf: cargó la portada de Google y su aviso de consentimiento en español. Búsqueda completa pendiente. |
| Google Maps | F | Falta probar mapas interactivos y aceleración. |
| Google Accounts | C | Se alcanzó la pantalla de acceso. Inicio de sesión, MFA y persistencia de una cuenta real quedan para una prueba voluntaria. |
| Gmail, Calendar y Photos | F | Falta validar flujo y contenido con cuenta de prueba. |
| Drive, Docs y Sheets | F | Faltan edición, guardado y selector de archivos. Descargas bloqueadas por el adaptador de 008. |
| YouTube | F | Probar reproducción real y registrar códec, resolución y disponibilidad de aceleración. DRM requiere validación independiente. |
| Meet | F | Faltan consentimiento por origen, cámara, micrófono y llamada entre dos dispositivos de prueba. |
| Chrome Sync | D | Google restringe las API privadas. OAuth permite solicitar los ámbitos públicos autorizados. |
| Favoritos HTML | C | Selección y duplicados, carpetas de enlaces admitidos y límites documentados. Formato Chrome exportado. |
| Historial, preferencias, cookies y contraseñas de Chrome | E | La importación disponible se limita al HTML de favoritos. |
| Extensión local Manifest V3 | A en el cliente oficial Chrome-style | El cliente oficial Windows de la misma distribución mostró «NORT local compatibility probe» activada en chrome://extensions con un perfil sintético. El manifiesto incluido en tests/extension-fixture declara una acción local sin permisos. |
| Extensiones en NORT Alloy | C/F | CEF distingue las funciones de contexto de las que requieren interfaz Chrome. NORT usa Alloy. Faltan pruebas específicas de service workers, acciones, permisos, content scripts, storage y actualizaciones. Chrome Web Store sin validar. |
| Autocompletado, gestor de claves y NORT Sync | B | Diseño futuro, sin servicio desplegado. |

### Prueba voluntaria de Google

Crear un perfil NORT de prueba. Abrir el servicio por su dirección HTTPS, observar el origen, iniciar sesión de forma interactiva si se desea y completar MFA en el sitio. Crear un documento sintético, cerrar todas las ventanas y volver a abrir el mismo perfil. Verificar el documento y que otro perfil muestra su propia sesión. Registrar servicio, versión, resultado y mensaje de error sin nombres, URL privadas, cookies, códigos MFA ni capturas de cuentas. Para Meet, conceder permisos solo al sitio en la prueba y revocarlos al terminar. No dar por verificado el acceso a datos privados por una carga correcta de la portada.
