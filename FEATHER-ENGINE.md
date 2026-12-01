# Feather Engine 1.0 · Contrato de implementación

## M014 · instrumentación CPU aislada · 30-11-2026

`tests/cpu_tree_probe.py --pid <PID-NORT> --seconds 10 --output <archivo-nuevo>`
recoge contadores de procesos e hilos propios sin URLs ni argumentos y sin tocar
otros programas. Las cohortes cambiantes se identifican; las vidas cortas entre
muestras pueden faltar incluso con extremos estables. No equivale a pilas CPU.

`src/trace_probe.cpp` añade captura mediante las APIs oficiales
CefBeginTracing/CefEndTracing, solo si coinciden `NORT_TEST_TRACE=1`, un
`NORT_TEST_STORAGE_ROOT` absoluto y el perfil CEF temporal. No está expuesta a
páginas web. Captura categorías fijas de tareas, GPU/composición y CPU profiler;
solicita detenerse 20 s después de la confirmación de inicio mediante una sola
tarea diferida. Si el hilo UI se bloquea, esa solicitud puede ejecutarse tarde.
No hay temporizador ni captura en el uso normal. El destino es una carpeta GUID
nueva creada exclusivamente bajo el perfil sintético; nunca acepta un nombre de
archivo de salida externo ni sustituye una carpeta existente. Los marcadores
`started`, `complete` y `failed-*` distinguen el resultado; cerrar antes puede
dejar captura incompleta. La limpieza temporal de CEF no borra esta evidencia.

Prueba real: compilación diagnóstica posterior a Preview 2, Home aislado, salida
JSON válida de 11.555.336 bytes con 54.970 eventos y marcador complete; cierre
normal sin procesos de esa compilación residuales. Resumen sin argumentos en
`docs/benchmarks/beta/preview2-cef-trace-summary.json`. La captura completa queda
fuera del repositorio; puede contener metadatos sensibles. No subirla sin revisión.

El coste visible del propio StackSamplingProfiler confirma que la instrumentación
altera el consumo. Los spans inclusivos de WorkerThread/RunTask se solapan y no
se suman como CPU total. Esta captura de Home posterior a inicializar CEF no
establece la causa de MotionMark/4K ni mide todo el arranque. Las distribuciones
Preview 2 existentes no se sustituyeron por este binario de diagnóstico.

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


## Misión 013 · contrato 2.0 en validación

La autorización manual no se guarda por dominio ni habilita descarte automático.
Cada acción revisa otra vez, después de confirmar: pestaña de fondo, 30 segundos
sin interacción/selección, URL HTTP(S) guardable, sin navegación/restauración,
transferencias, exclusión, fijado, cierre ni aviso previo de trabajo sin guardar.
La actividad multimedia/formularios/edición sigue desconocida en este adaptador:
el usuario debe revisar la pestaña y aceptar que solo se conservarán URL/título/orden.
No se presenta como restauración de formularios ni del historial Atrás/Adelante.

CEF no ofrece en las cabeceras fijadas una API nativa windowed para congelar o
descartar conservando toda la página. IsAudioMuted no significa ausencia de audio.
CefAudioHandler redirigiría el audio a callbacks y no se añade solo para espiarlo.
La operación usa CloseBrowser(false), nunca KillTask ni CloseBrowser(true).
OnBeforeUnloadDialog cancela la optimización ante cualquier aviso; OnBeforeClose
es el único punto que convierte la vista cerrada en metadatos optimizados.
Se conserva el perfil compartido; los procesos pueden ser compartidos y no se
promete que cada cierre termine un renderizador independiente.

Solo existe un cierre de optimización en vuelo. Seleccionar una descargada crea
su nueva vista CEF en el mismo puesto, con indicador de restauración y error
recuperable. Las descargadas manualmente no se precargan al quedar inactivas.
El panel de ciclo de vida muestra estados y motivos conocidos; lo desconocido
permanece protegido por defecto. Los controles no están expuestos a JavaScript.

Presión Rust: crítica con menos del 8 % libre o 256 MiB; sale de crítica al
alcanzar 12 % y 512 MiB. Elevada por debajo del 15 %; después de presión no vuelve
a normal hasta 22 %. Contadores inválidos se identifican como desconocidos.
No dispara descartes automáticos. Muestreo de 5 s con panel/crítica, 10 s elevada;
GameSense manual usa 60 s con presión normal y panel cerrado e impide precargas.
Al desactivarlo vuelven los intervalos del perfil, sin modificar páginas cargadas.

EcoQoS se aplica exclusivamente al hilo observador de NORT cuando GameSense está
activo y su panel cerrado. Se restaura el control heurístico del sistema al salir.
No cambia prioridades de procesos, renderizadores, audio, red, descargas, juegos
ni anticheat. El resultado/error de SetThreadInformation se muestra, sin afirmar
ahorro energético o FPS. [Contrato Microsoft](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-setthreadinformation).
[GameBar.Visible](https://learn.microsoft.com/en-us/uwp/api/windows.gaming.ui.gamebar.visible?view=winrt-26100)
solo indica visibilidad de la superposición: no es una prueba de que el usuario
esté jugando. No se implementa detección automática ni escaneo de juegos.


Prueba negativa reproducible: servir `tests/fixtures/protected-form.html` solo
por loopback en un perfil de prueba. Hacer clic y escribir texto sintético (para
activar la protección Chromium), abrir otra pestaña, esperar 30 s y revisar la
descarga manual. El aviso de la página debe cancelar el cierre, el motivo cambiar
a trabajo sin guardar y el input conservar su valor al volver. Verificado en
6690d91; no significa que todas las páginas implementen beforeunload correctamente.
El propietario debe revisar siempre audio, llamadas y trabajo antes de aceptar.


## M014 · restauración de fondo acotada · 2e47510 verificado

El bloque sustituye el bucle que creaba todas las exclusiones por una
selección de una sola candidata. TabManager impide otra restauración de fondo
mientras una vista cargada navega o se restaura; conserva orden y selección. Las
exclusiones tienen prioridad sobre un único vecino especulativo. Las pestañas
manualmente descargadas no se despiertan automáticamente.

La admisión comprueba memoria disponible actual mediante GlobalMemoryStatusEx y
la política Rust con histéresis existente. Con presión desconocida/restringida,
GameSense, texto en edición, navegación explícita o cierre no inicia trabajo de
fondo. No cambia la carga bajo demanda al seleccionar una pestaña. Después de una
navegación explícita, la precarga de esta restauración queda cancelada durante la
ejecución; las pendientes siguen disponibles para selección manual. No introduce
temporizadores ni procesos: continúa mediante eventos de fin de navegación.

Se añaden casos de cola a CTest y restore_serial.py con cinco páginas loopback
retardadas, exclusión explícita y verificación de concurrencia HTTP, selección y
metadatos. La prueba requiere margen real de memoria; localmente se detuvo antes
de crear un perfil por falta de margen. No es un fallo observado del navegador ni
una prueba aprobada. La compilación, CTest y restore_serial.py pasaron en Windows CI 46293811553: cinco páginas restauradas, máximo de una petición HTTP de prueba en vuelo, selección y metadatos conservados. También pasaron la restauración de 20 pendientes, descarga manual/recuperación, reapertura persistente y portable. El fallo final de ese job corresponde solo a la subida de artefactos por cuota.
No se anuncia ahorro de RAM ni mejora de latencia por esta modificación.
