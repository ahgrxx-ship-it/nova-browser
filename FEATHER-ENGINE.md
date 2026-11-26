# Feather Engine 1.0 · Contrato de implementación

## Estado

Misión 012 en curso. P0 pasó Windows y actualización real desde 0.9.
El siguiente bloque implementa restauración progresiva, monitor asíncrono y
Control Center nativo. Compilación Windows y CI pasaron en [45862841730](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45862841730).
También pasaron tres ciclos locales por sesión de 5/10/20 y guardado de
perfil/exclusión desde la UI con lectura posterior de SQLite.
No hay suspensión automática segura implementada.

## Límites del adaptador CEF

Distribución fijada: CEF 156.0.30 / Chromium 156.0.8078.96, Windows x64, Alloy.
Los contratos se comprobaron en sus cabeceras oficiales locales:
`include/cef_browser.h`, `cef_task_manager.h`, `cef_keyboard_handler.h`, `cef_values.h`.

- `WasHidden` corresponde al renderizado sin ventana. NORT utiliza ventanas
  nativas: no invocarlo como si liberase memoria o congelase una pestaña.
- Ocultar el contenedor Win32 conserva estado; no equivale a descarte.
- `CefTaskManager` permite consultar tareas/procesos en el hilo UI. No matar tareas
  para simular ahorro. Varias pestañas/subframes pueden compartir procesos.
- No cambiar Blink/V8 ni introducir flags que debiliten sandbox, TLS, GPU o sitios.

## Primer ahorro verificable

Restaurar primero la seleccionada. Las otras pestañas serán metadatos locales
(título, URL y orden) sin crear todavía navegadores ni renderizadores CEF.
Al seleccionarlas se materializa su navegador independiente, una sola vez.
Conservar en SQLite también las pendientes y la selección al volver a cerrar.
Un fallo de creación debe dejar la pendiente recuperable. La pestaña cargada no
se recarga al alternar. Solo se recuperan URLs, no formularios ni historial
back/forward completo de Chromium.

## Política Rust

Estados previstos: activa, visible, fondo, inactiva y pendiente de carga. Candidata
a suspensión es solo un resultado de evaluación, nunca una operación de descarte.
Sin evidencia fiable de ausencia de trabajo, toda pestaña cargada permanece
protegida. Multimedia, llamadas, descargas, edición, formularios, fijadas y
exclusiones de usuario impiden cualquier futuro descarte automático.

Equilibrado, ahorro y fluidez no deben mostrar ahorro inventado. Sus efectos
reales se documentarán junto al código y las mediciones. Una exclusión no debe
convertirse en permiso para descartar otros sitios cuya actividad es desconocida.

## Observación

Una tarea asíncrona dentro del proceso consultará el árbol propio mediante APIs
Windows, sin procesos decorativos ni scraping de Administrador de tareas.
PrivateUsage es compromiso privado; working sets sumados duplican páginas
compartidas. CPU por delta y fecha de creación para evitar reutilización de PID.
Registrar contadores incompletos como tales, sin convertir errores en cero real.
Muestreo adaptativo de baja frecuencia, con espera interrumpible al cerrar.
Nunca usar EmptyWorkingSet ni forzar paginación. La presión del sistema se observa;
no se provoca en el ordenador del propietario.

## Validación

Sesiones sintéticas de 5/10/20, tres repeticiones, perfil aislado, recuento de
páginas realmente solicitadas y árbol completo. Comparar arranque/restauración
con carga diferida frente a carga completa indicando que el trabajo realizado
no es el mismo; medir también la latencia al activar una pendiente. Probar cierre
con pendientes, último navegador cargado, persistencia, errores y seguridad.
Ver `BENCHMARKS-012.md`. GPU, vídeo y cuentas Google requieren evidencia adicional.

## Efectos reales de los perfiles

Equilibrado: seleccionada al restaurar, muestreo de 15 s y una precarga solo
con al menos 12 GiB totales y más de la mitad libre.
Ahorro: misma restauración conservadora y muestreo de 10 s en equipos de hasta
8 GiB para observar presión. Fluidez: muestreo de 30 s y precarga de una pendiente
tras terminar la seleccionada, solo con más de 512 MiB y un octavo de RAM libre.
Bajo presión (<10 % disponible) o con el panel abierto se observa cada 5 s.
No se promete que un perfil reduzca RAM de páginas ya cargadas.

Hasta 32 exclusiones de dominio exacto, sin subdominios implícitos, se conservan
en SQLite mediante el trabajador Rust. Esas pestañas pendientes se abren después
de cargar la seleccionada. Los perfiles y exclusiones se aplican a la próxima
restauración; ninguna preferencia provoca descarte de una página cargada.

El monitor consulta únicamente descendientes del proceso con la misma ruta de
NORT.exe. Procesos externos abiertos desde el shell no forman parte del navegador.
CPU normalizada por procesadores lógicos, aproximada por deltas entre muestras;
la CPU de procesos terminados entre muestras puede faltar. La UI indica contadores
incompletos, fecha relativa y valores no disponibles. Las tareas renderer de CEF
no equivalen al número de procesos y no se suman sus memorias.

El título de ventana permanece en Restaurando hasta recibir el fin de carga real;
no se usa el título guardado para aparentar una primera navegación disponible.


El Control Center ofrece también una lista de procesos propios por PID con
compromiso privado, working set y CPU normalizada a una décima. No atribuye esa
memoria a pestañas individuales ni ofrece una acción para matar procesos.
La lista solo se repinta cuando cambia y se conserva su posición de scroll.

El bloque 15cb039 pasó [Windows completo](https://github.com/ahgrxx-ship-it/nova-browser/actions/runs/45897818168), incluida restauración de veinte pendientes. La exportación y la lista por PID se comprobaron en el PC con datos aislados; el anillo de foco compacto de la primera fila necesita refinamiento visual.
