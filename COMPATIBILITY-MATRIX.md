# Compatibilidad de NORT Â· MisiÃ³n 009

A = comprobada en el alcance indicado, B = desarrollo adicional, C = soporte parcial, D = restricciÃ³n externa, E = ausente en la arquitectura entregada, F = pendiente de prueba.

| FunciÃ³n | Clase | Evidencia y lÃ­mite |
| --- | --- | --- |
| HTTPS y pestaÃ±as | A en la base 008 | Dos ciclos de Windows CI probaron Example Domain, favoritos, restauraciÃ³n y cierre. |
| Cookies y localStorage | B/F inicial | El contexto permanente utiliza las rutas oficiales de CEF. La prueba de la rama 009 usa un servidor loopback y datos sintÃ©ticos. |
| Google Search y Maps | F | Probar navegaciÃ³n, bÃºsqueda, mapas interactivos y aceleraciÃ³n en el paquete final. |
| Google Accounts, Gmail, Calendar y Photos | F | Falta login voluntario con una cuenta de prueba, MFA y reapertura. |
| Drive, Docs y Sheets | F | Faltan ediciÃ³n, guardado y selector de archivos. Descargas bloqueadas por el adaptador de 008. |
| YouTube | F | Probar reproducciÃ³n real y registrar cÃ³dec, resoluciÃ³n y disponibilidad de aceleraciÃ³n. DRM requiere validaciÃ³n independiente. |
| Meet | F | Faltan consentimiento por origen, cÃ¡mara, micrÃ³fono y llamada entre dos dispositivos de prueba. |
| Chrome Sync | D | Google restringe las API privadas. OAuth permite solicitar los Ã¡mbitos pÃºblicos autorizados. |
| Favoritos HTML | C | SelecciÃ³n y duplicados, carpetas de enlaces admitidos y lÃ­mites documentados. Formato Chrome exportado. |
| Historial, preferencias, cookies y contraseÃ±as de Chrome | E | La importaciÃ³n disponible se limita al HTML de favoritos. |
| ExtensiÃ³n local Manifest V3 | A en el cliente oficial Chrome-style | El cliente oficial Windows de la misma distribuciÃ³n mostrÃ³ Â«NORT local compatibility probeÂ» activada en chrome://extensions con un perfil sintÃ©tico. El manifiesto incluido en tests/extension-fixture declara una acciÃ³n local sin permisos. | 
| Extensiones en NORT Alloy | C/F | CEF distingue las funciones de contexto de las que requieren interfaz Chrome. NORT usa Alloy. Faltan pruebas especÃ­ficas de service workers, acciones, permisos, content scripts, storage y actualizaciones. Chrome Web Store sin validar. |
| Autocompletado, gestor de claves y NORT Sync | B | DiseÃ±o futuro, sin servicio desplegado. |

### Prueba voluntaria de Google

Crear un perfil NORT de prueba. Abrir el servicio por su direcciÃ³n HTTPS, observar el origen, iniciar sesiÃ³n de forma interactiva si se desea y completar MFA en el sitio. Crear un documento sintÃ©tico, cerrar todas las ventanas y volver a abrir el mismo perfil. Verificar el documento y que otro perfil muestra su propia sesiÃ³n. Registrar servicio, versiÃ³n, resultado y mensaje de error sin nombres, URL privadas, cookies, cÃ³digos MFA ni capturas de cuentas. Para Meet, conceder permisos solo al sitio en la prueba y revocarlos al terminar. No dar por verificado el acceso a datos privados por una carga correcta de la portada.
