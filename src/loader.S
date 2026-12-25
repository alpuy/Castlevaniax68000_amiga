| Cargador (ejecutable de AmigaDOS): busca un bloque de memoria fast, lee dracula.dat, lo reubica, apaga el sistema y arranca
| el motor. Vale desde el Shell y con doble clic. Independiente de posicion: un solo hunk sin reubicaciones.
| Con el sistema vivo solo se reserva la parte central del bloque; el resto puede estar ocupado, se pisa despues.
	.cpu 68030
#include "mem.h"
	.equ CUSTOM,0xdff000
	.equ TPROG,0x3b0000			| el programa espera aqui (BSS del motor) hasta que no haya sistema
	.equ TREL,0x5a0000			| tabla de reubicacion
	.equ LOW,ENG
	.equ SIZE,CAPAS-ENG
	.equ SAVE,0x1e8000			| chip: partida que deja el motor; sobrevive a un reinicio en caliente
	.equ CODE,0x1e6000
	.text
	.globl _start
_start:	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	lea	vars(%pc),%a4			| a4 = variables
	move.l	4.w,%a6
	move.l	276(%a6),%a2
	tst.l	172(%a2)			| pr_CLI
	bne.s	1f
	lea	92(%a2),%a2
	move.l	%a2,%a0
	jsr	-384(%a6)			| WaitPort
	move.l	%a2,%a0
	jsr	-372(%a6)			| GetMsg
	move.l	%d0,WBM(%a4)
1:	lea	dosn(%pc),%a1
	moveq	#37,%d0
	jsr	-552(%a6)
	move.l	%d0,DOS(%a4)
	beq	quit
	lea	mcpu(%pc),%a3
	btst	#1,297(%a6)
	beq	fail
	lea	maga(%pc),%a3
	move.w	CUSTOM+0x7c,%d0
	cmp.b	#0xf8,%d0
	bne	fail
	lea	gfxn(%pc),%a1
	moveq	#39,%d0
	jsr	-552(%a6)
	move.l	%d0,GFX(%a4)
	beq	fail
	lea	mram(%pc),%a3
	cmp.l	#0x200000,62(%a6)
	bcs	fail
| bloque de MEMFIN bytes alineado a 512 KB en cualquier zona de fast
	jsr	-132(%a6)			| Forbid
	move.l	322(%a6),%a2
2:	tst.l	(%a2)
	beq.s	5f
	btst	#2,15(%a2)
	beq.s	4f
	move.l	20(%a2),%d2			| la cabecera de la zona ocupa sus primeros bytes
	and.l	#0xffff0000,%d2
	move.l	24(%a2),%d3
	addq.l	#7,%d3
	sub.l	#MEMFIN,%d3
	bcs.s	4f
	and.l	#0xfff80000,%d3
3:	cmp.l	%d2,%d3
	bcs.s	4f
	move.l	%d3,%a1
	add.l	#LOW,%a1
	move.l	#SIZE,%d0
	jsr	-204(%a6)			| AllocAbs
	tst.l	%d0
	bne.s	6f
	sub.l	#0x80000,%d3
	bcc.s	3b
4:	move.l	(%a2),%a2
	bra.s	2b
5:	jsr	-138(%a6)
	lea	mfas(%pc),%a3
	bra	fail
6:	jsr	-138(%a6)			| Permit
	move.l	%d3,BASEV(%a4)
	move.l	%d3,%a5				| a5 = bloque
	lea	mload(%pc),%a3
	bsr	print
| lectura: cabecera y cinco trozos
	move.l	DOS(%a4),%a6
	lea	datn(%pc),%a0
	move.l	%a0,%d1
	move.l	#1005,%d2
	jsr	-30(%a6)
	move.l	%d0,%d6
	beq	bad
	move.l	%d6,%d1
	move.l	%a4,%d2
	add.l	#HEAD,%d2
	moveq	#32,%d3
	jsr	-42(%a6)
	moveq	#32,%d1
	cmp.l	%d1,%d0
	bne	badc
	cmp.l	#0x44524131,HEAD(%a4)		| 'DRA1'
	bne	badc
	lea	HEAD+4(%a4),%a2
	lea	where(%pc),%a3
	moveq	#4,%d7
7:	move.l	%d6,%d1
	move.l	(%a3)+,%d2
	add.l	%a5,%d2
	move.l	(%a2)+,%d3
	jsr	-42(%a6)
	cmp.l	%d3,%d0
	bne	badc
	dbra	%d7,7b
	move.l	%d6,%d1
	jsr	-36(%a6)
| reubicacion: distancias/2 en un byte; 0: sigue un long; long 0: fin
	lea	(%a5),%a0
	add.l	#TREL,%a0
	moveq	#0,%d1
1:	moveq	#0,%d0
	move.b	(%a0)+,%d0
	bne.s	2f
	move.l	(%a0)+,%d0
	beq.s	4f
2:	add.l	%d0,%d1
	add.l	%d0,%d1
	lea	(%a5,%d1.l),%a1
	cmp.l	#ENG,%d1
	bcc.s	3f
	add.l	#TPROG,%a1
3:	move.l	%a5,%d0
	add.l	%d0,(%a1)
	bra.s	1b
4:	move.l	%a5,%a0
	add.l	#ENG+4,%a0
	move.l	#0x10000,(%a0)			| bloque de chip
| partida: la que haya quedado en chip va al disco; si no, se lee la del disco
	move.l	HEAD+24(%a4),%d5
	add.l	%a5,%d5				| sitio de SAVEDATA.DRA
	lea	SAVE,%a0
	cmp.l	#0x44525356,(%a0)+		| 'DRSV'
	bne.s	7f
	move.l	(%a0)+,%d1
	move.l	%a0,%a1
	moveq	#11,%d0
	moveq	#0,%d2
5:	add.l	(%a1)+,%d2
	rol.l	#1,%d2
	dbra	%d0,5b
	not.l	%d2
	cmp.l	%d1,%d2
	bne.s	7f
	move.l	%d5,%a1
	moveq	#11,%d0
6:	move.l	(%a0)+,(%a1)+
	dbra	%d0,6b
	clr.l	SAVE
	move.l	#1006,%d2
	bsr.s	opens
	beq.s	9f
	jsr	-48(%a6)			| Write
	bsr.s	closes
	moveq	#125,%d1			| que el sistema de ficheros lo baje al disco
	jsr	-198(%a6)
	bra.s	9f
opens:	lea	savn(%pc),%a0
	move.l	%a0,%d1
	jsr	-30(%a6)
	move.l	%d5,%d2
	moveq	#48,%d3
	move.l	%d0,%d6
	move.l	%d0,%d1
	rts
closes:	move.l	%d6,%d1
	jmp	-36(%a6)
7:	move.l	#1005,%d2
	bsr.s	opens
	beq.s	9f
	jsr	-42(%a6)
	bsr.s	closes
9:	moveq	#25,%d1
	jsr	-198(%a6)			| Delay: discos en reposo
	move.l	GFX(%a4),%a6
	sub.l	%a1,%a1
	jsr	-222(%a6)			| LoadView
	jsr	-270(%a6)
	jsr	-270(%a6)
	move.l	4.w,%a6
	jsr	-132(%a6)
	moveq	#2,%d5				| tipo de CPU
	move.w	296(%a6),%d0
	btst	#2,%d0
	beq.s	1f
	moveq	#3,%d5
1:	btst	#3,%d0
	beq.s	1f
	moveq	#4,%d5
1:	move.l	HEAD+16(%a4),%d7		| tamano de los ficheros
	move.l	HEAD+12(%a4),%d6		| y de KMDRV
	move.l	HEAD+4(%a4),%d4			| y del programa
	jsr	-120(%a6)			| Disable
	jsr	-150(%a6)			| SuperState
	move.w	#0x2700,%sr
	lea	CUSTOM,%a3
	move.w	#0x7fff,%d0
	move.w	%d0,0x9a(%a3)
	move.w	%d0,0x9c(%a3)
	move.w	%d0,0x96(%a3)
	move.w	#0x20,0x1dc(%a3)		| PAL
	move.w	#0,0x180(%a3)
	move.b	#0xff,0xbfd100			| motores de disquete parados
	move.b	#0x87,0xbfd100
	nop
	move.b	#0xff,0xbfd100
	lea	tail(%pc),%a0
	lea	CODE,%a1
	move.w	#(tailend-tail)/4,%d0
2:	move.l	(%a0)+,(%a1)+
	dbra	%d0,2b
| caches y MMU fuera
	moveq	#0,%d0
	lea	zero(%pc),%a0
	cmp.b	#4,%d5
	bcs.s	3f
	.word	0xf4f8				| cpusha bc
	movec	%d0,%cacr
	nop
	.word	0xf4d8				| cinva bc
	move.l	#0x0000c040,%d1			| 16 MB bajos sin cache de datos
	.word	0x4e7b,0x1006
	move.l	#0x0000c000,%d1
	.word	0x4e7b,0x1004
	move.l	#0x00ffc000,%d1
	.word	0x4e7b,0x1007
	.word	0x4e7b,0x1005
	.word	0x4e7b,0x0003			| tc
	.word	0xf518				| pflusha
	bra.s	4f
3:	move.l	#0x0808,%d1
	movec	%d1,%cacr
	cmp.b	#3,%d5
	bne.s	4f
	.word	0xf010,0x4000			| pmove (a0),tc
4:	movec	%d0,%vbr
	lea	CODE,%sp
	jmp	CODE
| ---- desde la chip: coloca el programa y limpia lo demas
tail:	move.l	%a5,%a0
	add.l	#TPROG,%a0
	move.l	%a5,%a1
	addq.l	#3,%d4
	lsr.l	#2,%d4
1:	move.l	(%a0)+,(%a1)+
	subq.l	#1,%d4
	bne.s	1b
	move.l	%a5,%a0
	add.l	#ENG,%a0			| a1..a0: variables y sombras
	bsr.s	wipe
	move.l	%a5,%a1
	add.l	#KMD+3,%a1
	add.l	%d6,%a1
	move.l	%a5,%a0
	add.l	#FILES,%a0
	bsr.s	wipe
	move.l	%a5,%a1
	add.l	#FILES+3,%a1
	add.l	%d7,%a1
	move.l	%a5,%a0
	add.l	#MEMFIN,%a0
	bsr.s	wipe
	add.l	#ENG,%a5
	cmp.b	#4,%d5
	bcs.s	2f
	.word	0xf4d8
2:	jmp	(%a5)
wipe:	move.l	%a1,%d0
	and.w	#-4,%d0
	move.l	%d0,%a1
	moveq	#0,%d0
1:	move.l	%d0,(%a1)+
	cmp.l	%a0,%a1
	bcs.s	1b
	rts
tailend:.long	0
| ---- salidas con error
badc:	move.l	%d6,%d1
	jsr	-36(%a6)
bad:	move.l	4.w,%a6
	move.l	%a5,%a1
	add.l	#LOW,%a1
	move.l	#SIZE,%d0
	jsr	-210(%a6)			| FreeMem
	lea	mfil(%pc),%a3
fail:	bsr.s	print
	move.l	DOS(%a4),%a6
	move.l	CON(%a4),%d1
	beq.s	1f
	jsr	-36(%a6)
1:	move.l	4.w,%a6
	move.l	DOS(%a4),%a1
	jsr	-414(%a6)
	move.l	GFX(%a4),%d0
	beq.s	quit
	move.l	%d0,%a1
	jsr	-414(%a6)
quit:	move.l	WBM(%a4),%d2
	beq.s	1f
	jsr	-132(%a6)
	move.l	%d2,%a1
	jsr	-378(%a6)			| ReplyMsg
1:	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	moveq	#20,%d0
	rts
print:	movem.l	%d2-%d3/%a6,-(%sp)
	move.l	DOS(%a4),%a6
	tst.l	WBM(%a4)
	beq.s	1f
	move.l	CON(%a4),%d0
	bne.s	2f
	lea	conn(%pc),%a0
	move.l	%a0,%d1
	move.l	#1006,%d2
	jsr	-30(%a6)
	move.l	%d0,CON(%a4)
	bra.s	2f
1:	jsr	-60(%a6)
2:	move.l	%d0,%d1
	beq.s	4f
	move.l	%a3,%d2
	moveq	#-1,%d3
3:	addq.l	#1,%d3
	tst.b	(%a3)+
	bne.s	3b
	jsr	-48(%a6)
4:	movem.l	(%sp)+,%d2-%d3/%a6
	rts
	.balign 4
where:	.long	TPROG,ENG,KMD,FILES,TREL
	.equ WBM,0
	.equ DOS,4
	.equ GFX,8
	.equ CON,12
	.equ BASEV,16
	.equ HEAD,20				| 'DRA1', programa, motor, KMDRV, ficheros, tabla, sitio de la partida
vars:	.space	52
zero:	.long	0
dosn:	.asciz	"dos.library"
gfxn:	.asciz	"graphics.library"
datn:	.asciz	"PROGDIR:dracula.dat"
savn:	.asciz	"PROGDIR:SAVEDATA.DRA"
conn:	.asciz	"CON:20/40/600/80/Dracula/AUTO/CLOSE/WAIT"
mload:	.asciz	"Akumajou Dracula - cargando...\n"
mcpu:	.asciz	"Hace falta un 68020 o superior.\n"
maga:	.asciz	"Hace falta el chipset AGA y Kickstart 3.0 o posterior.\n"
mram:	.asciz	"Hacen falta 2 MB de chip RAM.\n"
mfas:	.asciz	"Hacen falta 8 MB de memoria fast en una pieza, casi libres.\nArranca sin otros programas y prueba otra vez.\n"
mfil:	.asciz	"No se puede leer dracula.dat: tiene que estar junto al programa.\n"
	.balign	4
