! SATURNET - Copyright (C) 2026 shurBAYO - SPDX-License-Identifier: GPL-3.0-only
	.section .inicio, "ax"
	.global _inicio
_inicio:
	mov	#-1, r0		! sin interrupciones (SR.I = 15)
	extu.b	r0, r0
	ldc	r0, sr
	mov.l	pila, r15
	mov.l	bss0, r1
	mov.l	bss1, r2
	mov	#0, r0
1:	cmp/hs	r2, r1
	bt	2f
	mov.l	r0, @r1
	bra	1b
	add	#4, r1
2:	mov.l	va, r1
	jmp	@r1
	nop
	.align 2
pila:	.long 0x060FF000
bss0:	.long __bss0
bss1:	.long __bss1
va:	.long _programa
