| Cola del blitter por interrupciones y conversion de una celda de 16x16 a planos
	.cpu 68020
	.equ CUSTOM,0xdff000
	.text
	.globl	bq_kick,int3,c2p16
| Cada entrada (BQSIZE bytes): con0/1.l afwm/alwm.l C.l B.l A.l D.l modC/B.l modA/D.l tamano.w; tamano 0: imagen terminada (C.w = cual)
	.equ	BQSIZE,36
int3:	movem.l	%d0-%d1/%a0-%a1,-(%sp)
	lea	CUSTOM,%a1
	move.w	0x1e(%a1),%d0
	and.w	#0x60,%d0
	btst	#6,%d0
	beq.s	1f
	move.w	#0x40,0x9c(%a1)
	tst.b	bq_run
	beq.s	1f
	bsr.s	bqnext
	move.w	0x1e(%a1),%d0
1:	btst	#5,%d0
	beq.s	2f
	jsr	vblank_int
2:	movem.l	(%sp)+,%d0-%d1/%a0-%a1
	rte
| lanza la siguiente entrada; a1 = CUSTOM. Gasta d0/a0
bqnext:	move.l	bq_rd,%a0
	cmp.l	bq_wr,%a0
	beq.s	9f
	move.w	32(%a0),%d0
	beq.s	5f
	lea	0x40(%a1),%a1
	move.l	(%a0)+,(%a1)+			| con0,con1
	move.l	(%a0)+,(%a1)+			| afwm,alwm
	move.l	(%a0)+,(%a1)+			| C
	move.l	(%a0)+,(%a1)+			| B
	move.l	(%a0)+,(%a1)+			| A
	move.l	(%a0)+,(%a1)+			| D
	move.l	(%a0)+,0x60-0x58(%a1)		| mods C,B
	move.l	(%a0)+,0x64-0x58(%a1)		| mods A,D
	move.w	%d0,(%a1)
	addq.l	#4,%a0
	move.l	%a0,bq_rd
	lea	CUSTOM,%a1
	rts
5:	moveq	#0,%d0
	move.w	8(%a0),%d0
	move.l	%d0,ready
	lea	BQSIZE(%a0),%a0
	move.l	%a0,bq_rd
	bra.s	bqnext
9:	clr.b	bq_run
	rts
| arranca la cola si estaba parada
bq_kick:lea	CUSTOM,%a1
	move.w	#0x40,0x9a(%a1)
	tst.b	bq_run
	bne.s	1f
	st	bq_run
	move.w	#0x40,0x9c(%a1)
	bsr.s	bqnext
1:	move.w	#0x8040,0x9a(%a1)
	rts

	.macro	MERGE a,b,s,m
	move.l	\b,%d6
	lsr.l	#\s,%d6
	eor.l	\a,%d6
	and.l	\m,%d6
	eor.l	%d6,\a
	lsl.l	#\s,%d6
	eor.l	%d6,\b
	.endm
	.macro	DSW a
	move.l	\a,%d6
	lsr.l	%d7,%d6
	eor.l	\a,%d6
	and.l	#0xcccc,%d6
	eor.l	%d6,\a
	lsl.l	%d7,%d6
	eor.l	%d6,\a
	.endm
| void c2p16(u8 *puntos, u8 *destino, u32 paso entre planos, u32 paso entre filas, u16 *mascara): 16x16
c2p16:	movem.l	%d2-%d7/%a2-%a6,-(%sp)
	movem.l	48(%sp),%a0-%a1
	movem.l	56(%sp),%d4-%d5/%a6
	lea	(%a1,%d4.l*2),%a3
	add.l	%d4,%a3				| plano 3
	lea	(%a3,%d4.l*2),%a4
	add.l	%d4,%a4				| plano 6
	move.l	%d5,%a5
	move.l	%d4,%a2
	moveq	#14,%d7
	moveq	#15,%d5
	move.l	%d5,-(%sp)
	.balignw 4,0x4e71
1:	movem.l	(%a0)+,%d0-%d3
	move.l	%d0,%d5
	or.l	%d1,%d5
	or.l	%d2,%d5
	or.l	%d3,%d5
	bne.s	3f
	clr.w	(%a6)+				| fila vacia
	exg	%a2,%d5
	clr.w	(%a1)
	clr.w	(%a1,%d5.l)
	clr.w	(%a1,%d5.l*2)
	clr.w	(%a3)
	clr.w	(%a1,%d5.l*4)
	clr.w	(%a3,%d5.l*2)
	clr.w	(%a4)
	clr.w	(%a3,%d5.l*4)
	exg	%a2,%d5
	bra	4f
3:	move.l	#0x00ff00ff,%d5
	MERGE	%d0,%d2,8,%d5
	MERGE	%d1,%d3,8,%d5
	move.l	#0x0f0f0f0f,%d5
	MERGE	%d0,%d1,4,%d5
	MERGE	%d2,%d3,4,%d5
	move.l	#0x55555555,%d5
	MERGE	%d0,%d2,1,%d5
	MERGE	%d1,%d3,1,%d5
	DSW	%d0
	DSW	%d1
	DSW	%d2
	DSW	%d3
	move.l	%d0,%d6
	or.l	%d1,%d6
	or.l	%d2,%d6
	or.l	%d3,%d6
	move.l	%d6,%d5
	swap	%d5
	or.w	%d5,%d6
	move.w	%d6,(%a6)+
	move.l	%a2,%d5
	move.w	%d0,(%a3,%d5.l*2)		| 5
	move.w	%d1,(%a1,%d5.l)			| 1
	move.w	%d2,(%a1,%d5.l*4)		| 4
	move.w	%d3,(%a1)			| 0
	swap	%d0
	swap	%d1
	swap	%d2
	swap	%d3
	move.w	%d0,(%a3,%d5.l*4)		| 7
	move.w	%d1,(%a3)			| 3
	move.w	%d2,(%a4)			| 6
	move.w	%d3,(%a1,%d5.l*2)		| 2
4:	add.l	%a5,%a1
	add.l	%a5,%a3
	add.l	%a5,%a4
	subq.l	#1,(%sp)
	bpl	1b
	addq.l	#4,%sp
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts
	.data
	.globl	bq_rd,bq_wr,bq_run
bq_rd:	.long	bqbuf
bq_wr:	.long	bqbuf
bq_run:	.byte	0
	.align	2
	.bss
	.globl	bqbuf
	.align	4
bqbuf:	.space	BQSIZE*3000
