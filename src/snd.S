| Sonido: KMDRV (el controlador del juego) escribe registros del YM2151; opm.c los convierte en ondas para Paula.
| Todo lo marca la voz 3: su interrupcion (122,4 Hz) son dos pasos de KMDRV y uno del sintetizador.
	.cpu 68030
#include "mem.h"
	.text
	.globl	h_fm,h_fm2,trap3,int4,k_call
| registro d1, dato d2
h_fm:	movem.l	%d0-%d1/%a0-%a1,-(%sp)
	and.w	#255,%d1
	cmp.w	#8,%d1
	beq.s	3f
	lea	opm,%a0
	cmp.w	#0x20,%d1
	bcs.s	1f
	cmp.b	(%a0,%d1.w),%d2
	beq.s	2f
	moveq	#7,%d0
	and.w	%d1,%d0
	lea	ochg,%a1
	add.w	%d0,%a1
	move.w	%d1,%d0
	lsr.w	#3,%d0
	move.b	kinds(%pc,%d0.w),%d0
	or.b	%d0,(%a1)
1:	move.b	%d2,(%a0,%d1.w)
2:	movem.l	(%sp)+,%d0-%d1/%a0-%a1
	rts
3:	moveq	#7,%d0				| teclas: bits 3-6 = M1 C1 M2 C2
	and.w	%d2,%d0
	lea	okey,%a0
	add.w	%d0,%a0
	move.b	%d2,%d1
	lsr.b	#3,%d1
	and.w	#15,%d1
	move.b	(%a0),%d0
	not.b	%d0
	and.b	%d1,%d0				| las que suben
	or.b	%d0,8(%a0)
	move.b	%d1,(%a0)
	bra.s	2b
| 1 tono, 2 parametros, 4 onda nueva; por grupos de 8 registros
kinds:	.byte	0,0,0,0, 6,1,1,0, 6,6,6,6, 2,2,2,2, 2,2,2,2, 2,2,2,2, 2,2,2,2, 2,2,2,2
	.balign	2
h_fm2:	move.w	%d2,-(%sp)
	move.b	(%a1)+,%d2
	bsr.w	h_fm
	move.w	(%sp)+,%d2
	rts
| cambia el banco de ADPCM de la fase (d0)
trap3:	tst.l	%d0
	beq.s	1f
	jmp	FB+KMD+0x2152
1:	rte
| k_call(funcion, d0)
k_call:	move.l	4(%sp),%a0
	move.l	8(%sp),%d0
	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	lea	FB+KMD+0x7e4,%a2
	jsr	(%a0)
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts
int4:	move.w	#0x0780,0xdff09c
	tst.b	sbusy
	bne.s	9f
	st	sbusy
	btst	#2,(%sp)			| si interrumpio al nivel 3 o mas no se le deja reentrar
	bne.s	1f
	move.b	(%sp),-(%sp)
	and.b	#3,(%sp)
	cmp.b	#3,(%sp)+
	beq.s	1f
	move.w	#0x2200,%sr
	bra.s	2f
1:	move.w	#0x2300,%sr
2:	movem.l	%d0-%d7/%a0-%a6,-(%sp)
	jsr	snd_step
	movem.l	(%sp)+,%d0-%d7/%a0-%a6
	clr.b	sbusy
9:	rte
	.bss
	.globl	sbusy
sbusy:	.ds.b	2
	.text
| ------------------------------------------------ nucleos del sintetizador
	.globl	opgen,opfb,mixv
| opgen(dst, mod|0, n, paso, amp, sumar, fase): seno modulado en fase
opgen:	movem.l	%d2-%d7/%a2-%a3,-(%sp)
	movea.l	36(%sp),%a0
	movea.l	40(%sp),%a1
	move.l	44(%sp),%d7
	move.l	48(%sp),%d6
	move.l	52(%sp),%d5
	lea	sint_sin,%a2
	move.l	60(%sp),%d0		| fase: 65536 por ciclo
	move.w	#1023,%d4
	moveq	#15,%d3
	subq.w	#1,%d7
	tst.l	56(%sp)
	jbne	5f
	move.l	%a1,%d1
	jbeq	3f
1:	move.w	(%a1)+,%d1
	asr.w	#1,%d1
	move.w	%d0,%d2
	lsr.w	#6,%d2
	add.w	%d2,%d1
	and.w	%d4,%d1
	move.w	(%a2,%d1.w*2),%d1
	muls.w	%d5,%d1
	add.l	%d1,%d1
	swap	%d1
	add.w	%d6,%d0
	move.w	%d1,(%a0)+
	dbra	%d7,1b
	jbra	9f
3:	move.w	%d0,%d1
	lsr.w	#6,%d1
	move.w	(%a2,%d1.w*2),%d1
	muls.w	%d5,%d1
	add.l	%d1,%d1
	swap	%d1
	add.w	%d6,%d0
	move.w	%d1,(%a0)+
	dbra	%d7,3b
	jbra	9f
5:	cmpi.w	#6,%d5
	jbcs	9f
	move.l	%a1,%d1
	jbeq	7f
6:	move.w	(%a1)+,%d1
	asr.w	#1,%d1
	move.w	%d0,%d2
	lsr.w	#6,%d2
	add.w	%d2,%d1
	and.w	%d4,%d1
	move.w	(%a2,%d1.w*2),%d1
	muls.w	%d5,%d1
	add.l	%d1,%d1
	swap	%d1
	add.w	%d6,%d0
	add.w	%d1,(%a0)+
	dbra	%d7,6b
	jbra	9f
7:	move.w	%d0,%d1
	lsr.w	#6,%d1
	move.w	(%a2,%d1.w*2),%d1
	muls.w	%d5,%d1
	add.l	%d1,%d1
	swap	%d1
	add.w	%d6,%d0
	add.w	%d1,(%a0)+
	dbra	%d7,7b
9:	movem.l	(%sp)+,%d2-%d7/%a2-%a3
	rts
| opfb(dst, ultimas[2], n, paso, amp, desplazamiento, fase): operador 1 con realimentacion
opfb:	movem.l	%d2-%d7/%a2-%a3,-(%sp)
	movea.l	36(%sp),%a0
	movea.l	40(%sp),%a1
	move.l	44(%sp),%d7
	move.l	48(%sp),%d6
	move.l	52(%sp),%d5
	move.l	56(%sp),%d4
	lea	sint_sin,%a2
	move.l	60(%sp),%d0
	movem.w	(%a1),%d2-%d3
	subq.w	#1,%d7
1:	move.l	%d2,%d1
	add.l	%d3,%d1
	asr.l	%d4,%d1
	move.w	%d0,%a3
	exg	%d0,%a3
	lsr.w	#6,%d0
	add.w	%d0,%d1
	move.w	%a3,%d0
	andi.w	#1023,%d1
	move.w	(%a2,%d1.w*2),%d1
	muls.w	%d5,%d1
	add.l	%d1,%d1
	swap	%d1
	ext.l	%d1
	add.w	%d6,%d0
	move.l	%d3,%d2
	move.l	%d1,%d3
	move.w	%d1,(%a0)+
	dbra	%d7,1b
	movem.w	%d2-%d3,(%a1)
	movem.l	(%sp)+,%d2-%d7/%a2-%a3
	rts
| mixv(dst, onda, log2, fase*, inc, n, sumar)
mixv:	movem.l	%d2-%d6/%a2,-(%sp)
	movea.l	28(%sp),%a0
	movea.l	32(%sp),%a1
	move.l	36(%sp),%d4
	movea.l	40(%sp),%a2
	move.l	(%a2),%d0
	move.l	44(%sp),%d1
	move.l	48(%sp),%d5
	lsr.w	#2,%d5
	subq.w	#1,%d5
	tst.l	52(%sp)
	jbne	2f
1:	.rept	4
	add.l	%d1,%d0
	bfextu	%d0{#0:%d4},%d2
	move.b	(%a1,%d2.w),(%a0)+
	.endr
	dbra	%d5,1b
	jbra	3f
2:	.rept	4
	add.l	%d1,%d0
	bfextu	%d0{#0:%d4},%d2
	move.b	(%a1,%d2.w),%d3
	add.b	%d3,(%a0)+
	.endr
	dbra	%d5,2b
3:	move.l	%d0,(%a2)
	movem.l	(%sp)+,%d2-%d6/%a2
	rts
