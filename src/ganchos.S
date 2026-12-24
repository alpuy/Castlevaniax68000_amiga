| Ganchos en las rutinas del juego que escriben en la VRAM grafica: apuntan que celdas de 16x16 han cambiado
	.cpu 68020
#include "mem.h"
	.text
	.globl	gdirty,mark1
| marca la celda del punto a0 (gdirty: 2 paginas de 32x32 celdas); conserva todo
mark1:	movem.l	%d0-%d1,-(%sp)
	move.l	%a0,%d0
	sub.l	#FB+S_GV,%d0
	cmp.l	#0x100000,%d0
	bcc.s	1f
	bfextu	%d0{#12:#6},%d1			| pagina y fila
	lsl.w	#5,%d1
	lsr.w	#5,%d0
	and.w	#31,%d0
	or.w	%d0,%d1
	st	(gdirty,%d1.w)
1:	movem.l	(%sp)+,%d0-%d1
	rts
| cuadrado de 16x16 en a0 (alineado o no)
mark16:	bsr.s	mark1
	lea	15*1024+30(%a0),%a0
	bra.s	mark1
	.macro	SQ r
	move.l	%a0,-(%sp)
	move.l	\r,%a0
	bsr.w	mark16
	move.l	(%sp)+,%a0
	.endm
	.globl	g_cell,g_cell8,g_clr,g_rot,g_rotc,g_rot64,g_col,g_38d2,g_all0,g_all1,g_all2,t_copy,t_dot,t_undot,g_snow0,g_snow1
g_cell:	SQ	%a5				| 2860e: move.w d0,d1; bmi 2868e; asl.w #1,d0
	move.w	%d0,%d1
	bmi.s	1f
	asl.w	#1,%d0
	rts
1:	addq.l	#4,%sp
	jmp	FB+0x2868e
g_cell8:SQ	%a5				| 28af4
	and.l	#0x7ff,%d0
	rts
g_clr:	SQ	%a6				| 1800e
	moveq	#0,%d0
	movep.l	%d0,0(%a6)
	rts
g_rot:	move.l	%a0,-(%sp)			| 3e86e: una fila de 128 puntos en a5
	lea	(%a5),%a0
	.rept 8
	bsr	mark1
	lea	32(%a0),%a0
	.endr
	subq.l	#2,%a0
	bsr	mark1
	move.l	(%sp)+,%a0
	move.l	%d0,%d4
	move.l	%d1,%d5
	swap	%d4
	rts
g_rot64:move.l	%a0,-(%sp)			| 3ec88: fila de 64
	lea	(%a5),%a0
	.rept 4
	bsr	mark1
	lea	32(%a0),%a0
	.endr
	subq.l	#2,%a0
	bsr	mark1
	move.l	(%sp)+,%a0
	move.l	%d0,%d4
	move.l	%d1,%d5
	swap	%d4
	rts
g_rotc:	movem.l	%d6-%d7/%a0-%a1,-(%sp)		| 3eb88: borra d5 filas de 128 por encima de a5
	moveq	#0,%d7
	move.w	%d5,%d7
	lsl.l	#8,%d7
	lsl.l	#2,%d7
	move.l	%a5,%a1
	sub.l	%d7,%a1
	moveq	#0,%d7
	move.w	%d5,%d7
	add.w	#31,%d7
	lsr.w	#4,%d7
	bra.s	3f
2:	move.l	%a1,%a0
	moveq	#8,%d6
4:	bsr	mark1
	lea	32(%a0),%a0
	dbra	%d6,4b
	lea	0x4000(%a1),%a1
3:	dbra	%d7,2b
	movem.l	(%sp)+,%d6-%d7/%a0-%a1
	move.w	%d5,%d4
	asl.w	#8,%d4
	asl.w	#2,%d4
	rts
g_col:	movem.l	%d3/%a0,-(%sp)			| 1a3a8: columna de (d3+1)*4 puntos en a2
	move.l	%a2,%a0
	lsr.w	#2,%d3
2:	bsr	mark1
	lea	0x4000(%a0),%a0
	dbra	%d3,2b
	movem.l	(%sp)+,%d3/%a0
	asr.l	#6,%d0
	move.w	#0xfc00,%d4
	rts
g_38d2:	move.l	%a0,-(%sp)			| 38d2: 128 bytes a cero en a1
	move.l	%a1,%a0
	bsr	mark1
	lea	32(%a0),%a0
	bsr	mark1
	lea	32(%a0),%a0
	bsr	mark1
	lea	32(%a0),%a0
	bsr	mark1
	move.l	(%sp)+,%a0
	move.l	%d0,(%a1)+
	move.l	%d0,(%a1)+
	move.l	%d0,(%a1)+
	rts
	.macro	ALL n,a
\n:	bsr.w	markall
	lea	FB+\a,%a0
	rts
	.endm
	ALL	g_all0,S_GV+1
	ALL	g_all1,S_GV+0x80001
	.globl	markall
markall:movem.l	%d0/%a0,-(%sp)
	lea	gdirty,%a0
	move.w	#511,%d0
1:	move.l	#-1,(%a0)+
	dbra	%d0,1b
	movem.l	(%sp)+,%d0/%a0
	rts
t_copy:	SQ	%a6				| 18112: move.w #15,d1
	moveq	#15,%d1
	rte
t_dot:	move.w	%d0,(%a2)			| 1a8fe
	move.l	%a0,-(%sp)
	move.l	%a2,%a0
	bsr	mark1
	move.l	(%sp)+,%a0
	rte
t_undot:move.w	(%a2,%d2.l),(%a2)		| 1a92e...
	move.l	%a0,-(%sp)
	move.l	%a2,%a0
	bsr	mark1
	move.l	(%sp)+,%a0
	rte
g_snow0:bclr	#4,(%a6,%d2.l)			| 60a0 (6 bytes)
	bra.s	1f
g_snow1:bset	#4,(%a6,%d2.l)			| 60c0
1:	move.l	%a0,-(%sp)
	lea	(%a6,%d2.l),%a0
	bsr	mark1
	move.l	(%sp)+,%a0
	rts
	.data
	.align	2
gdirty:	.space	2048,255
