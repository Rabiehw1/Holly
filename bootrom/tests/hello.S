/* Test boot file: prints over the serial port, then asks the boot ROM's
 * MISC/GDROM vector for MISC_INIT so the syscall path is exercised. */
	.text
	.global _start
_start:
	mova	msg, r0
	mov	r0, r4
	mov.l	scftdr2, r1
	mov.l	scfsr2, r2
1:	mov.b	@r4+, r5
	tst	r5, r5
	bt	3f
2:	mov.w	@r2, r0
	tst	#0x20, r0		/* TDFE: room in the FIFO */
	bt	2b
	mov.b	r5, @r1
	mov.w	@r2, r0
	and	#0x9F, r0		/* clear TDFE and TEND */
	mov.w	r0, @r2
	bra	1b
	nop
3:	/* syscall: MISC_INIT is vector 0x8C0000BC with r6 = -1, r7 = 0 */
	mov.l	vec_bc, r0
	mov.l	@r0, r0
	mov	#-1, r6
	mov	#0, r7
	jsr	@r0
	nop
4:	bra	4b
	nop
	.align 2
scftdr2:	.long	0xFFE8000C
scfsr2:		.long	0xFFE80010
vec_bc:		.long	0x8C0000BC
	.align 2
msg:	.asciz	"HELLO FROM 1ST_READ.BIN\r\n"
	.section .note.GNU-stack,"",@progbits
