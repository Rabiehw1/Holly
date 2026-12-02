/* The test disc's IP.BIN bootstrap at 0x8C008300: go to the boot file. */
	.text
	.global _start
_start:
	mov.l	entry, r0
	jmp	@r0
	nop
	.align 2
entry:	.long	0x8C010000
	.section .note.GNU-stack,"",@progbits
