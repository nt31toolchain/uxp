# Implement shared vtbl methods: PowerPC with Windows NT (Microsoft C++
# ABI). PrepareAndDispatch is in xptcstubs_ppc_nt.cpp.
#
# Each stub sets the method index in r11 and branches here, so R3-R10 and
# F1-F13 hold the arguments of the caller.
# Frame (208 bytes): 56-87 saved R3-R10, 88-191 saved F1-F13, 204 saved lr.
# Arguments beyond R10/F13 are at (old r1) + 56.

	.text
	.p2align	2
	.globl	nt31_ppc_xptc_shared_stub
nt31_ppc_xptc_shared_stub:
	mflr	0
	stw	0, -4(1)
	stwu	1, -208(1)
.L_stub_prologue_end:
	stw	3, 56(1)
	stw	4, 60(1)
	stw	5, 64(1)
	stw	6, 68(1)
	stw	7, 72(1)
	stw	8, 76(1)
	stw	9, 80(1)
	stw	10, 84(1)

	stfd	1, 88(1)
	stfd	2, 96(1)
	stfd	3, 104(1)
	stfd	4, 112(1)
	stfd	5, 120(1)
	stfd	6, 128(1)
	stfd	7, 136(1)
	stfd	8, 144(1)
	stfd	9, 152(1)
	stfd	10, 160(1)
	stfd	11, 168(1)
	stfd	12, 176(1)
	stfd	13, 184(1)

	mr	4, 11			# r4 = methodIndex (from r11)
	addi	5, 1, 56		# r5 = &gprBuf
	addi	6, 1, 88		# r6 = &fprBuf
	addi	7, 1, 264		# r7 = (old r1)+56 == (new r1)+208+56
	# r3 already holds self, untouched above.
	bl	..PrepareAndDispatch

	addi	1, 1, 208
	lwz	0, -4(1)
	mtlr	0
	blr
.L_stub_end:

# Function table entry: begin, end, handler, handler data, prologue end.
	.section	.pdata,"dr"
	.p2align	2
	.long	nt31_ppc_xptc_shared_stub
	.long	.L_stub_end
	.long	0
	.long	0
	.long	.L_stub_prologue_end
	.text
