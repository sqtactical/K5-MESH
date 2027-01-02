/* SPDX-License-Identifier: AGPL-3.0-only */
/* Division entera pequena. El Cortex-M0 no divide y la de libgcc, pensada para ir rapido, ocupa 726 bytes.
 * Esta da un bit por vuelta: unos 7 us a 48 MHz. */

	.cpu cortex-m0
	.syntax unified
	.thumb

	.macro FUNC name
	.global \name
	.type \name, %function
	.thumb_func
\name:
	.endm

	.section .text.div, "ax", %progbits
	.align 1

/* r0 / r1: cociente en r0 y resto en r1 */
FUNC __aeabi_uidiv
FUNC __aeabi_uidivmod
FUNC __udivsi3
	movs	r2, #0
	movs	r3, #32
1:	adds	r0, r0, r0
	adcs	r2, r2
	cmp	r2, r1
	blo	2f
	subs	r2, r2, r1
	adds	r0, r0, #1
2:	subs	r3, r3, #1
	bne	1b
	movs	r1, r2
	bx	lr

/* con signo: el resto lleva el del dividendo */
FUNC __aeabi_idiv
FUNC __aeabi_idivmod
FUNC __divsi3
	push	{r3, r4, r5, lr}	/* r3 solo alinea la pila */
	asrs	r4, r0, #31
	asrs	r5, r1, #31
	eors	r0, r4
	subs	r0, r0, r4
	eors	r1, r5
	subs	r1, r1, r5
	eors	r5, r4
	bl	__aeabi_uidivmod
	eors	r0, r5
	subs	r0, r0, r5
	eors	r1, r4
	subs	r1, r1, r4
	pop	{r3, r4, r5, pc}
