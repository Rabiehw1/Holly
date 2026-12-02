/* System call entry points. A game calls through the vectors at
 * 0x8C0000B0-0x8C0000E0 with arguments in r4-r7 (r7 selects the function;
 * the font vector uses r1 instead) - calling convention documented by
 * KallistiOS, kernel/arch/dreamcast/hardware/syscalls.c and syscall_font.s.
 * Each stub passes the vector number in r0's place as a fifth argument
 * (on the stack, SH C ABI) and r1 as a sixth, then calls syscall_dispatch. */
	.text
	.macro ENTRY name, num
	.global \name
\name:
	sts.l	pr, @-r15
	mov.l	r1, @-r15		/* 6th argument: r1 */
	mov	#\num, r0
	mov.l	r0, @-r15		/* 5th argument: vector number */
	mov.l	.Ldispatch_\num, r0
	jsr	@r0
	nop
	add	#8, r15
	lds.l	@r15+, pr
	rts
	nop
	.align 2
.Ldispatch_\num:	.long	syscall_dispatch
	.endm

	ENTRY	sc_sysinfo, 0
	ENTRY	sc_romfont, 1
	ENTRY	sc_flashrom, 2
	ENTRY	sc_misc_gdrom, 3
	ENTRY	sc_gdrom2, 4
	ENTRY	sc_system, 5

	.section .note.GNU-stack,"",@progbits
