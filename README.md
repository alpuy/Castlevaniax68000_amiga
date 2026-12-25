# Akumajou Dracula (X68000) para Amiga 1200

Conversión de *Akumajou Dracula* (Sharp X68000, Konami, 1993) a Amiga AGA. Se ejecuta la lógica original del
juego, que ya es código 68000, y también su controlador de música. Se sustituyen vídeo, sonido, mandos, ficheros
y arranque.

Este repositorio no contiene el juego ni ficheros ya convertidos. Hacen falta tus dos disquetes de X68000 en
imágenes `.DIM` (sueltas o en ZIP).

## Convertir tus discos

Descarga [html/parcheador.html](html/parcheador.html), ábrelo en el navegador y elige los dos discos. Todo se hace
en tu equipo. Sale `dracula_amiga.zip`, con la carpeta que hay que copiar al disco duro de la Amiga.

También con Python:

```bash
python3 tools/aplicar_parche.py disco1.zip disco2.zip Dracula
```

## Requisitos

- Chipset AGA, 2 MB de chip RAM y Kickstart 3.0 o posterior.
- 8 MB de memoria fast en una pieza y casi libres (usa 7,3 MB). Sirve cualquier dirección.
- 68020 como mínimo; recomendado un 68030 o mejor.
- Disco duro. No hay versión en disquete: los datos no caben en uno.

En FS-UAE: modelo A1200, 8 MB de fast (`fast_memory = 8192`) y la carpeta como disco duro.

## Controles

| Acción | Joystick (puerto 2) | Mando de CD32 | Teclado |
|---|---|---|---|
| Mover | Palanca | Cruceta | Cursores |
| Látigo; aceptar en los menús | Botón 1 | Rojo | Ctrl o Alt izquierda |
| Salto | Botón 2 | Azul | Espacio o Alt derecha |
| Pausa | Botón 3 | Play | Esc, P o Intro |

El programa apaga el sistema; se sale reiniciando. La partida (`SAVE` en GAME OVER) queda en memoria y pasa a
`SAVEDATA.DRA` la próxima vez que se arranca el juego tras un reinicio en caliente (Ctrl-Amiga-Amiga). Si apagas la
máquina antes, se pierde.

## Estado

Probado solo en emulador (PUAE con precisión de ciclos y FS-UAE), nunca en una máquina real.

- Las 31 fases arrancan y aguantan mandos al azar sin colgarse, con la memoria en direcciones bajas y altas.
  No se ha jugado la partida completa de principio a fin.
- Introducción, título, menús, *sound mode*, demo, mapa, GAME OVER y comienzo del final, comprobados.
- La velocidad del juego es la original (55 pasos por segundo) en un 68030 a 28 MHz. Lo que baja son las imágenes
  por segundo, sobre todo en las fases con varias capas y transparencias:

| Fase (número interno) | 68030 a 28 MHz | 68020 a 14 MHz |
|---|---|---|
| 0 | 21 | 16 |
| 1 | 35 | 8 |
| 3 | 14 | 8 |
| 4 | 8 | 3, y a cámara lenta |
| 6 | 24 | 14 |
| 12 | 10 | 2,5, y a cámara lenta |
| 14 | 10 | 2, y a cámara lenta |
| 22 | 50 | 34 |

- Fallo conocido: en FS-UAE con `cpu = 68030` (núcleo con MMU) **y** memoria Zorro III, el arranque se cuelga casi
  siempre en el logotipo. Con `68030-NOMMU`, 68020 o 68040 y la misma memoria, o con 68030 y 8 MB de fast normal, no
  pasa. No se sabe aún si es del emulador o del port, así que una 68030 real con MMU está por confirmar.
- Título y menús van a unas 4 imágenes por segundo en el 68030.
- La música FM de ocho voces se sintetiza en la CPU con ondas de un ciclo: se parece, no es idéntica al YM2151.

## Construir

Python 3 y un GCC cruzado para 68000 (en Debian o Ubuntu, `gcc-m68k-linux-gnu`).

```bash
python3 build.py disco1.zip disco2.zip --parche
```

Rehace `parche/` y `html/`. `build/` contiene material del juego y está excluido en `.gitignore`.

| Carpeta | Contenido |
|---|---|
| `src/` | Cargador (`loader.S`), sistema y mandos (`sys.c`), vídeo (`video.c`, `nativo.c`, `blit.S`, `c2p.S`), sonido (`opm.c`, `snd.S`) |
| `tools/` | Adaptación del programa original, parche y parcheadores |
| `test/` | Comparación con una X68000 emulada, velocidad, sonido, mandos y estabilidad |

`src/nativo.c` dibuja las fases con desplazamiento por hardware y blitter, y deja a la CPU las celdas translúcidas y pocas
más. Hay triple búfer: una imagen se ve, otra la termina el blitter y la tercera la prepara la CPU mientras tanto.
`src/video.c` compone cualquier otra pantalla línea a línea. `test/blits.py` muestra en qué se va el tiempo del blitter.
