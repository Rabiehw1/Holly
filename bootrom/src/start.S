/* Reset entry and exception vectors.
 *
 * Sources: SH-4 reset state and SR/VBR layout, and the VBR offsets
 * 0x100/0x400/0x600 - Renesas SH-4 Software Manual and SH7750 Hardware
 * Manual (public). Nothing here is taken from any Dreamcast firmware.
 */
	.section .text.reset, "ax"
	.global _reset
_reset:
	/* Running from the P2 alias of the ROM. Jump to the P1 (cached) copy
	 * that everything is linked at. */
	mov.l	.Lp1_entry, r0
	jmp	@r0
	nop
	.align 2
.Lp1_entry:	.long	p1_entry

	.text
p1_entry:
	/* Privileged, register bank 1, exceptions blocked, all interrupts
	 * masked until the vector table is in place. */
	mov.l	.Lsr_boot, r0
	ldc	r0, sr
	mov.l	.Lstack_top, r15
	mov.l	.Lvectors, r0
	ldc	r0, vbr

	/* Copy .data from ROM to RAM and clear .bss. */
	mov.l	.Ldata_load, r1
	mov.l	.Ldata_start, r2
	mov.l	.Ldata_end, r3
1:	cmp/hs	r3, r2
	bt	2f
	mov.l	@r1+, r0
	mov.l	r0, @r2
	bra	1b
	add	#4, r2
2:	mov.l	.Lbss_start, r2
	mov.l	.Lbss_end, r3
	mov	#0, r0
3:	cmp/hs	r3, r2
	bt	4f
	mov.l	r0, @r2
	bra	3b
	add	#4, r2
4:
	/* Exceptions can now be taken (BL=0); interrupts stay masked. */
	mov.l	.Lsr_run, r0
	ldc	r0, sr
	mov.l	.Lmain, r0
	jsr	@r0
	nop
5:	bra	5b
	nop

	.align 2
.Lsr_boot:	.long	0x700000F0	/* MD=1 RB=1 BL=1 IMASK=15 */
.Lsr_run:	.long	0x600000F0	/* MD=1 RB=1 BL=0 IMASK=15 */
.Lstack_top:	.long	0x8C004000
.Lvectors:	.long	vectors
.Ldata_load:	.long	_data_load
.Ldata_start:	.long	_data_start
.Ldata_end:	.long	_data_end
.Lbss_start:	.long	_bss_start
.Lbss_end:	.long	_bss_end
.Lmain:		.long	bootrom_main

/* Exception vector table. The boot ROM never expects an exception, so each
 * entry reports what happened over the serial port and stops. */
	.balign 1024
vectors:
	.org	vectors + 0x100
	mov	#1, r4			/* general exception */
	bra	trap_common
	nop
	.org	vectors + 0x400
	mov	#2, r4			/* TLB miss */
	bra	trap_common
	nop
	.org	vectors + 0x600
	mov	#3, r4			/* interrupt */
	bra	trap_common
	nop

trap_common:
	mov.l	.Lexc_stack, r15
	stc	spc, r5
	mov.l	.Lexpevt, r0
	mov.l	@r0, r6
	mov.l	.Lintevt, r0
	mov.l	@r0, r7
	mov.l	.Lfatal, r0
	jsr	@r0
	nop
6:	bra	6b
	nop
	.align 2
.Lexc_stack:	.long	0x8C003C00
.Lexpevt:	.long	0xFF000024
.Lintevt:	.long	0xFF000028
.Lfatal:	.long	bootrom_exception

/* void boot_jump(u32 entry, u32 stack) - hand the CPU to IP.BIN. */
	.global boot_jump
boot_jump:
	mov.l	.Lsr_game, r0
	ldc	r0, sr
	mov	r5, r15
	jmp	@r4
	nop
	.align 2
.Lsr_game:	.long	0x600000F0	/* MD=1 RB=1 BL=0 IMASK=15 */

	.section .note.GNU-stack,"",@progbits
