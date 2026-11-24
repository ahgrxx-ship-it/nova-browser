# Compatibilidad de NORT · Misión 009

A = comprobada en el alcance indicado, B = desarrollo adicional, C = soporte parcial, D = restricción externa, E = ausente en la arquitectura entregada, F = pendiente de prueba.

| Función | Clase | Evidencia y límite |
| --- | --- | --- |
| HTTPS y pestañas | A en la base 008 | Dos ciclos de Windows CI probaron Example Domain, favoritos, restauración y cierre. |
| Cookies y localStorage | B/F inicial | El contexto permanente utiliza las rutas oficiales de CEF. La prueba de la rama 009 usa un servidor loopback y datos sintéticos. |
| Google Search y Maps | F | Probar navegación, búsqueda, mapas interactivos y aceleración en el paquete final. |
| Google Accounts, Gmail, Calendar y Photos | F | Falta login voluntario con una cuenta de prueba, MFA y reapertura. |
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
