| De puntos sueltos (1 byte) a planos: filas de 256 puntos, 8 planos entrelazados de 32 bytes
	.cpu 68020
	.text
	.globl	c2p_rows
	.macro	MERGE a,b,s,m			| intercambia (b>>s) y a bajo la mascara
	move.l	\b,%d6
	lsr.l	#\s,%d6
	eor.l	\a,%d6
	and.l	\m,%d6
	eor.l	%d6,\a
	lsl.l	#\s,%d6
	eor.l	%d6,\b
	.endm
| void c2p_rows(u8 *chunky, u8 *planes, u32 n): n filas de 256
| void c2p_blk(u8 *chunky, u8 *planes, u32 n, u32 g, u32 salto): n filas de g grupos de 32 puntos; salto: puntos entre filas
| 32 puntos: palabras 0-15 -> 8 longs. Mitades: (0,16) (4,20) (8,24) (12,28)
	.globl	c2p_blk
c2p_rows:clr.l	-(%sp)
	pea	8
	move.l	20(%sp),-(%sp)
	move.l	20(%sp),-(%sp)
	move.l	20(%sp),-(%sp)
	bsr.s	c2p_blk
	lea	20(%sp),%sp
	rts
c2p_blk:movem.l %d2-%d7/%a2-%a6,-(%sp)
	move.l	48(%sp),%a0
	move.l	52(%sp),%a1
	move.l	60(%sp),%d0
	lsl.l	#2,%d0
	neg.l	%d0
	lea	640,%a6
	add.l	%d0,%a6				| salto entre filas de planos
	move.l	56(%sp),%d0
	lsl.l	#3,%d0
	move.l	%d0,-(%sp)			| 4(sp) tras la siguiente
	move.l	64(%sp),-(%sp)
	lea	80*4(%a1),%a1
	move.l	#0x0f0f0f0f,%d7
	.balignw 4,0x4e71
1:	movem.l	(%a0)+,%d0-%d3/%a2-%a5		| a..h
	| paso 16: a,e  b,f  c,g  d,h
	move.l	%a2,%d4
	move.w	%d0,%d5
	swap	%d4
	move.w	%d4,%d0
	swap	%d4
	move.w	%d5,%d6
	move.l	%a2,%d4
	swap	%d6
	move.w	%d4,%d6
	move.l	%d6,%a2				| d0=(a.h,e.h) a2=(a.l,e.l)
	move.l	%a3,%d4
	move.w	%d1,%d6
	swap	%d4
	move.w	%d4,%d1
	swap	%d4
	swap	%d6
	move.w	%d4,%d6
	move.l	%d6,%a3
	move.l	%a4,%d4
	move.w	%d2,%d6
	swap	%d4
	move.w	%d4,%d2
	swap	%d4
	swap	%d6
	move.w	%d4,%d6
	move.l	%d6,%a4
	move.l	%a5,%d4
	move.w	%d3,%d6
	swap	%d4
	move.w	%d4,%d3
	swap	%d4
	swap	%d6
	move.w	%d4,%d6
	move.l	%d6,%a5
	| paso 8: (0,2) (1,3); 4: (0,1) (2,3)
	move.l	#0x00ff00ff,%d5
	MERGE	%d0,%d2,8,%d5
	MERGE	%d1,%d3,8,%d5
	MERGE	%d0,%d1,4,%d7
	MERGE	%d2,%d3,4,%d7
	exg	%a2,%d0
	exg	%a3,%d1
	exg	%a4,%d2
	exg	%a5,%d3
	MERGE	%d0,%d2,8,%d5
	MERGE	%d1,%d3,8,%d5
	MERGE	%d0,%d1,4,%d7
	MERGE	%d2,%d3,4,%d7
	| paso 2 entre mitades y 1 dentro
	move.l	#0x33333333,%d5
	move.l	%a2,%d4
	MERGE	%d4,%d0,2,%d5
	move.l	%d4,%a2
	move.l	%a3,%d4
	MERGE	%d4,%d1,2,%d5
	move.l	%d4,%a3
	move.l	%a4,%d4
	MERGE	%d4,%d2,2,%d5
	move.l	%d4,%a4
	move.l	%a5,%d4
	MERGE	%d4,%d3,2,%d5
	move.l	%d4,%a5
	move.l	#0x55555555,%d5
	MERGE	%d0,%d2,1,%d5
	MERGE	%d1,%d3,1,%d5
	move.l	%d0,1*80(%a1)			| planos 5 y 4
	move.l	%d2,0*80(%a1)
	move.l	%a2,%d0
	move.l	%a4,%d2
	MERGE	%d0,%d2,1,%d5
	move.l	%d0,3*80(%a1)			| 7 y 6
	move.l	%d2,2*80(%a1)
	move.l	%a3,%d0
	move.l	%a5,%d2
	MERGE	%d0,%d2,1,%d5
	move.l	%d0,-1*80(%a1)			| 3 y 2
	move.l	%d2,-2*80(%a1)
	move.l	%d1,-3*80(%a1)			| 1 y 0
	move.l	%d3,-4*80(%a1)
	addq.l	#4,%a1
	subq.l	#1,(%sp)
	bne	1b
	move.l	68(%sp),(%sp)
	add.l	72(%sp),%a0
	add.l	%a6,%a1
	subq.l	#8,4(%sp)
	bne	1b
	addq.l	#8,%sp
	movem.l	(%sp)+,%d2-%d7/%a2-%a6
	rts
