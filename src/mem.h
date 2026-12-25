/* Mapa del bloque de memoria fast (desplazamientos desde su principio, alineado a 512 KB).
 * Los registros y memorias de video del X68000 pasan a ser RAM corriente ("sombra"). */
#define BSS0    0x04664a        /* variables del juego */
#define PROGEND 0x08a1dc        /* fin de texto+datos+bss del juego (su pila) */
#define S_CRTC  0x090000        /* E80000 */
#define S_PAL   0x092000        /* E82000: paletas, E82400/500/600 control de video */
#define S_MFP   0x094000        /* E88000 */
#define S_RTC   0x094800        /* E8A000 */
#define S_IOCS  0x095000        /* tabla de vectores IOCS ($400) */
#define S_VEC   0x096000        /* vectores que toca el juego ($13c) */
#define S_PCG   0x0a0000        /* EB0000 */
#define S_GV    0x100000        /* C00000: 2 MB */
#define S_TV    0x300000        /* E00000: 512 KB */
#define ENG     0x380000        /* motor */
#define KMD     0x408000        /* KMDRV.X, el controlador de sonido del juego */
#define S_SND   0x40f000        /* sombra de los registros de sonido y DMA que toca */
#define FILES   0x410000        /* ficheros del juego; detras, los ADPCM ya descomprimidos */
#define CAPAS   0x5d0000        /* capas en plumas, un byte por punto: frente, texto, fondos de fichas 0 y 1 y la pagina de detras (256 KB cada una) */
#define MEMFIN  0x750000
