| Entrada del motor, interrupciones y puentes con el programa original
	.cpu 68030
	.equ CUSTOM,0xdff000
#include "mem.h"
	.section .start,"ax"
	.globl _start
_start:	bra.w	1f				| +0
	.globl	chipbase,machine
chipbase:.long	0x10000				| +4: bloque de chip (lo pone el cargador)
machine:.long	0				| +8: opciones
1:	move.w	#0x2700,%sr
	lea	CUSTOM,%a5
	move.w	#0x7fff,0x9a(%a5)
	move.w	#0x7fff,0x9c(%a5)
	move.w	#0x7fff,0x96(%a5)
	move.b	#0x7f,0xbfed01
	move.b	#0x7f,0xbfdd00
	tst.b	0xbfed01
	tst.b	0xbfdd00
	lea	__bss,%a0
	lea	__ebss,%a1
2:	clr.l	(%a0)+
	cmp.l	%a1,%a0
	bcs.s	2b
	lea	estack,%sp
	lea	vectors,%a0
	move.w	#255,%d0
	move.l	#crash,%d1
1:	move.l	%d1,(%a0)+
	dbra	%d0,1b
	lea	vectors,%a0
	move.l	#linef,0x2c(%a0)
	move.l	#int1,0x64(%a0)
	move.l	#int2,0x68(%a0)
	move.l	#int3,0x6c(%a0)
	move.l	#int4,0x70(%a0)
	move.l	#int6,0x78(%a0)
	move.l	#trap0,0x80(%a0)
	move.l	#trap1,0x84(%a0)
	move.l	#trapz,0x88(%a0)
	move.l	#trapz,0x8c(%a0)
	move.l	#trapz,0x90(%a0)
	move.l	#t_copy,0x94(%a0)
	move.l	#t_dot,0x98(%a0)
	move.l	#t_undot,0x9c(%a0)
	move.l	#trap15,0xbc(%a0)
	movec	%a0,%vbr
	move.l	#0x3111,%d0			| 68030: caches y rafagas; el 68020 ignora los bits de mas
	movec	%d0,%cacr
	movec	%cacr,%d0
	and.w	#0x101,%d0
	bne.s	1f
	move.l	#0x80008000,%d0			| 68040/060
	movec	%d0,%cacr
1:	jsr	engine_init
	| tabla IOCS del juego: cada entrada salta a un bsr de iotab
	lea	FB+S_IOCS,%a0
	lea	iotab,%a1
	move.w	#255,%d0
1:	move.l	%a1,(%a0)+
	addq.l	#4,%a1
	dbra	%d0,1b
	lea	FB-0x100,%a0			| entorno que da Human68k: A0 = bloque de memoria, A1 = fin del programa
	lea	FB+PROGEND,%a1
	lea	FB+PROGEND,%sp
	move.w	#0x2000,%sr
	jmp	FB
	.text
iotab:	.rept 256
	bsr.w	iocom
	.endr
iocom:	sub.l	#iotab+4,(%sp)			| numero de la llamada * 4
	movem.l	%d0-%d7/%a0-%a6,-(%sp)
	move.l	%sp,-(%sp)
	move.l	64(%sp),%d0
	lsr.l	#2,%d0
	move.l	%d0,-(%sp)
	jsr	iocs
	addq.l	#8,%sp
	move.l	%d0,(%sp)
	movem.l	(%sp)+,%d0-%d7/%a0-%a6
	addq.l	#4,%sp
	rts
trap15:	movem.l	%d0-%d7/%a0-%a6,-(%sp)
	move.l	%sp,-(%sp)
	and.l	#255,%d0
	move.l	%d0,-(%sp)
	jsr	iocs
	addq.l	#8,%sp
	move.l	%d0,(%sp)
	movem.l	(%sp)+,%d0-%d7/%a0-%a6
	rte
linef:	movem.l	%d0-%d7/%a0-%a6,-(%sp)		| DOS: $FFnn con los argumentos en la pila
	move.l	62(%sp),%a0
	addq.l	#2,62(%sp)
	moveq	#0,%d0
	move.w	(%a0),%d0
	cmp.w	#0xff00,%d0
	bcs	crash
	pea	68(%sp)
	and.w	#255,%d0
	move.l	%d0,-(%sp)
	jsr	dos
	addq.l	#8,%sp
	move.l	%d0,(%sp)
	movem.l	(%sp)+,%d0-%d7/%a0-%a6
	rte
trapz:	moveq	#0,%d0
trap1:	rte
trap0:	movem.l	%d0-%d2/%a0-%a2,-(%sp)
	move.l	%d0,-(%sp)
	jsr	snd_cmd
	addq.l	#4,%sp
	movem.l	(%sp)+,%d0-%d2/%a0-%a2
	rte

| ---- ganchos del juego ----
	.globl	h_vwait,h_idle,h_txt0,h_txt4,h_txtscr,sync_i
h_vwait:tst.b	nowait				| pruebas: sin esperas
	bne.s	3f
	not.b	vwt				| una de cada dos lecturas espera al siguiente tic: el juego busca los dos flancos
	beq.s	1f
	tst.b	vwt				| Z=0
	rts
1:	move.l	%d0,-(%sp)
	move.l	ticks,%d0
2:	cmp.l	ticks,%d0
	beq.s	2b
	move.l	(%sp)+,%d0
	tst.b	vwt				| Z=1
	rts
3:	not.b	vwt
	rts
h_idle:	movem.l	%d0-%d7/%a0-%a6,-(%sp)		| el bucle principal del juego no tiene nada que hacer: toca dibujar
	move.w	#0x2100,%sr
	move.l	%sp,idlesp
	lea	rstack,%sp
	jsr	idle
	move.l	idlesp,%sp
	move.w	#0x2000,%sr
	movem.l	(%sp)+,%d0-%d7/%a0-%a6
	move.w	FB+0x4731e,%d0			| suceso pendiente (Z para el salto que sigue)
	rts
	.macro	CC f
	movem.l	%d0-%d2/%a0-%a2,-(%sp)
	jsr	\f
	movem.l	(%sp)+,%d0-%d2/%a0-%a2
	rts
	.endm
	.globl	h_flash
h_flash:movem.l	%d0-%d2/%a0-%a2,-(%sp)
	jsr	flash_wait
	movem.l	(%sp)+,%d0-%d2/%a0-%a2
	tst.b	FB+0x47fab
	rts
h_txt0:	CC	txt0
h_txt4:	CC	txt4
h_txtscr:CC	txtscr

| void call_isr(void *h): ejecuta un manejador original; vuelve con su rte
	.globl	call_isr
call_isr:move.l	4(%sp),%a0
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	clr.w	-(%sp)
	pea	1f
	move.w	%sr,-(%sp)
	jmp	(%a0)
1:	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts

| ---- interrupciones de la Amiga ----
int1:	move.w	#0x0004,CUSTOM+0x9c
	movem.l	%d0-%d7/%a0-%a6,-(%sp)
	jsr	tick_run
	movem.l	(%sp)+,%d0-%d7/%a0-%a6
	rte
int2:	movem.l	%d0-%d1/%a0-%a1,-(%sp)
	jsr	ports_int
	movem.l	(%sp)+,%d0-%d1/%a0-%a1
	rte
int4:	movem.l	%d0-%d1/%a0-%a1,-(%sp)
	jsr	audio_int
	movem.l	(%sp)+,%d0-%d1/%a0-%a1
	rte
int6:	tst.b	0xbfdd00			| 55,46 veces por segundo: un tic del juego
	move.w	#0x2000,CUSTOM+0x9c
	tst.w	lock				| marcha acompasada de las pruebas: solo los tics concedidos
	beq.s	1f
	bmi.s	2f
	subq.w	#1,lock
	bne.s	1f
	subq.w	#1,lock
1:	addq.l	#1,ticks
	move.w	#0x8004,CUSTOM+0x9c		| el juego, al nivel 1
2:	rte
crash:	move.w	#0x2700,%sr
	movem.l	%d0-%d7/%a0-%a7,crashregs
	move.l	2(%sp),crashpc
	move.w	6(%sp),crashvec
1:	move.w	#0x0c00,0xdff106
	move.w	#0xf00,0xdff180
	move.w	#0x00f,0xdff180
	bra.s	1b
	.data
	.globl	vwt,lock,nowait
lock:	.word	0
vwt:	.byte	0
nowait:	.byte	0
	.bss
	.globl	crashregs,crashpc,crashvec,ticks
	.align	4
ticks:	.long	0
crashregs:.space 64
crashpc:.long	0
crashvec:.long	0
idlesp:	.long	0
vectors:.space	1024
	.space	8192
rstack:	.space	4096
estack:	.long	0
