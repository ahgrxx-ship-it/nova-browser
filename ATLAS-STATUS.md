# ATLAS — estado recuperable

## Integración

- Rama `mission-028/atlas`, copia independiente `<Desktop>/NORT-Atlas`.
- Base Ascension `84e2650`, con CORE-X `bfa70c9`, Titan `eb3c54e`
  y Connected `0ebb6f9` comprobados como antecesores.
- Integración selectiva de Fortress `ffa83c8` como `5ec364d`: SQLite
  WAL/FULL, claves externas, rechazo de corrupción y tres regresiones nuevas.
- Eclipse remoto sigue en `eb3c54e`, ya incluido. Phantom conserva cinco
  commits locales de medición; revisados sin atribuirlos al ejecutable ATLAS.
- Original `nova-browser` conserva sus cambios locales. Ninguna carpeta de
  otro agente ni `main` ha sido modificada. PR privada #20 en borrador.

## Código ATLAS

- `cef_page_commands.h` ofrece a Eclipse `ExecutePageCommand` y `FindInPage`,
  exclusivamente nativos y en el hilo UI de CEF. No existe puente web.
- Ctrl+F/P/S, F3/Shift+F3 se resuelven desde contenido. Impresión usa CEF;
  búsqueda/guardado con interfaz requieren Chrome Runtime y capacidad real.
  Alloy dispone del backend de búsqueda para los controles de Eclipse.
  La interacción visual con estos comandos sigue pendiente.
- Apertura en segundo plano conserva la selección. Disposiciones privadas
  no se convierten silenciosamente en pestañas persistentes normales.
- Las redirecciones válidas de pestaña actual continúan en el navegador de
  origen, incluso sin gesto, conservando el manejo de Chromium.
- Identificadores FFI recuperados de M0017: registro de tokens no reutilizados,
  propiedad de hilo, stop repetido inocuo, sin dereferenciar handles ajenos.
- Rutas de detalles/errores del gestor oficial de extensiones admitidas con
  consulta acotada; otras páginas internas continúan fuera de la lista.
  Esto no demuestra instalación o persistencia real de extensiones.

## Evidencia local

- Release Windows x64 MSVC compilada con CEF binario local fijado.
- Núcleo Rust: fmt/check y 24 pruebas aprobadas.
- Puente: check, 48 pruebas aprobadas, formato del archivo FFI modificado OK.
- CTest: 5/5. Dos ciclos finales Alloy persistente aprobados, incluidos HTTPS,
  AppContainer del servicio de red, favoritos, restauración, pestañas, cierre
  sin procesos propios residuales y conservación de la base persistente.
- Redirección HTTP + JavaScript del mismo origen: recorrido completo aprobado.
- Instalación aislada, actualización desde binarios 0.12, datos/preferencias/
  segundo perfil/cookies, desinstalación y portable: aprobados en el arnés local.
  El intento con preview.5 falló arrancando el binario ANTIGUO, antes de actualizar.
- 239 archivos de Application registrados en PACKAGE-SHA256SUMS.txt. Setup,
  ZIP, EXE y DLL en SHA256SUMS.txt. Paquetes sin Authenticode.

## Limitaciones y siguiente paso

- Connected supera el anterior bloqueo de navegación del ensayo, pero falla
  cerrando una pestaña. No se elige como runtime principal.
- `smoke.ps1 -Persistent -CrossOriginRedirects` no completa 127.0.0.1 a localhost;
  el diario sintético solo muestra la primera petición. Causa sin determinar.
- Formato global del puente corregido en un commit separado de rustfmt,
  sin cambios de comportamiento. Check mantiene 83 advertencias heredadas.
  Se preservan las implementaciones visuales de Eclipse y sus carpetas.
- Google autenticado, Meet, ChatGPT, MV3 tras reinicio, Jump Lists y asociaciones
  en el perfil del propietario siguen pendientes de validación.
- Revisión automática rechazó abrir manualmente ATLAS con perfil de prueba,
  con motivo genérico blocked by policy. No hay captura ni apertura manual
  final verificadas. Los ensayos automatizados existentes sí se ejecutaron.
- El escritorio conserva únicamente `NORT Browser.lnk`, apuntando a
  `<Desktop>/NORT-Builds/M0028-Atlas/Application/NORT.exe`, WindowStyle 3.
  Los accesos anteriores están archivados en `PreviousShortcuts`; ejecutables
  y perfiles originales intactos. NORT.portable conserva la ubicación previa
  LocalAppData/NORT Portable. No ejecutar dos versiones sobre ese perfil.

Paquete final d3d34ad actualizado, con checkpoint 5ec364d conservado. Release,
CTest y un ciclo persistente sobre el paquete final aprobaron tras el cambio
de rutas de extensiones. SHA256 de los artefactos y 239 archivos registrados.
La prueba completa de instalación/actualización corresponde a 5ec364d, anterior
al ajuste de rutas internas. No se repitió esa instalación por ese ajuste.

Siguiente paso exacto: comprobar la nueva CI tras el formato, resolver el cierre
Connected y aislar la redirección entre orígenes con Fortress. Después validar
Google/MV3 con intervención manual autorizada y revisar los comandos visuales.
La misión completa permanece abierta.


## Continuaci�n PRODUCT INTEGRATION / OMEGA

- Base com�n e interfaces publicadas en AGENTS.md y ATLAS-BUILD.md, con rutas
  reales de Rust MSVC, CMake, CEF cacheado e Inno y separaci�n de builds.
- CORE-X CI 46832997911: todos los jobs verdes, incluida auditor�a RustSec.
  Las aserciones de memoria ahora excluyen asignaciones de libtest de otros
  hilos; control positivo prueba que se detectan 4096 bytes retenidos.
- Rust CI 46834757380: aprobado. Windows CEF sigue pendiente de su gate
  Connected. Se corrigen selecci�n de ventanas auxiliares y metadatos de
  licencias offline; no se deshabilita ninguna prueba.
- Restauraci�n de 20 pendientes aprobada tras seleccionar la clase de ventana
  real en todas las rutas del ensayo. No se atribuye mejora de rendimiento.
- Horizon dc92504/cd962bb integrado y compilado en MSVC, CTest 5/5. Dos ciclos
  aprueban b�squeda nativa con coincidencias CEF reales, zoom, reapertura,
  HTTPS, favoritos, sesiones y salida limpia. Candidato 0.28.0-atlas.2.
- Un experimento de cierre diferido Connected se retir� al no pasar de forma
  consistente. Un ensayo produjo c0000005 en libcef.dll, offset 0257b0a9;
  no se confunde con el antiguo sondeo SQLite GNU. Connected sigue pendiente.
- El acceso definitivo sigue apuntando a la entrega anterior d3d34ad hasta
  verificar y empaquetar este bloque. No se han tocado perfiles personales.

Bloque actual terminado en c�digo y pruebas nativas. Siguiente paso exacto:
empaquetar 0.28.0-atlas.2 en carpeta nueva, verificar instalaci�n/portable con
fixtures, revisar commits nuevos y continuar OMEGA con Connected y redirecciones.
No se declara Beta ni completa la misi�n.
