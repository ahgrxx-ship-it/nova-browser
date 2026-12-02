Detectado por Sentinel (mission-030), Fase B visual. Captura: B6_maximized.png.

**Gravedad: Alta — fallo visual de maximización.**

**Qué:** Al maximizar NORT Browser (ShowWindow SW_MAXIMIZE / IsZoomed=true),
el contenido del navegador no ocupa la pantalla completa. La vista del browser
queda comprimida en la esquina superior izquierda (~560x510 px del total
2576x1456). La mitad derecha y la parte inferior muestran el fondo del
escritorio de Windows (zona blanca/gris sin pintar por el navegador).

**Consecuencia para el usuario:** un navegador maximizado deja la mayor
parte de la pantalla sin usar. La ventana ESTÁ maximizada a nivel del OS
(IsZoomed=true, el rect es el del monitor), pero el renderer CEF y el
layout del navegador no se adaptan al tamaño completo.

**Reproducible:**
  python test_phaseB_visual.py --exe <NORT.exe> --root <fresh> --out <dir>
El caso B6.maximize_no_oob reporta 24 controles fuera de límites en el
momento de la captura, consistente con el layout sin rellenar.

**Rects medidos (run B-9):**
  Ventana maximizada: (-8, -8, 2568, 1448) — correcto para 2560x1440 con voladizo de 8px.
  Contenido visible (aproximado en captura): 0..560 x 0..510 px.

**No es un fallo de timing:** reproducido con 1 s de espera tras IsZoomed=true.

**Captura:** qa-run/reports/B6_maximized.png

**Responsable sugerido:** Codex/Atlas (geometría del renderer CEF al maximizar).
Coordinar con Eclipse (Liquid Signature) si el problema está en el resize
de la vista nativa.
