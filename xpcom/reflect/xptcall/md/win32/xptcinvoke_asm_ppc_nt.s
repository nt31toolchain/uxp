# Platform specific code to invoke XPCOM methods on native objects: the
# call sequence of PowerPC with Windows NT.
#
# nsresult XPTC__InvokebyIndex(const uint32_t *gpr, const uint64_t *fpr,
#                               const uint8_t *stackArgs,
#                               uint32_t stackArgBytes,
#                               const void *descriptor);
#   r3: 8 words for R3-R10 (gpr[0] is the object).
#   r4: 13 doubles for F1-F13.
#   r5, r6: the stack arguments, copied to (new r1) + 56.
#   r7: function descriptor { code, toc } of the method.
#
# Frame (320 bytes): 0-55 linkage area of the call, 56-311 stack
# arguments, 312-319 saved r2 and lr.

	.text
	.p2align	2
	.globl	..XPTC__InvokebyIndex
..XPTC__InvokebyIndex:
	mflr	0
	stw	0, -4(1)
	stw	2, -8(1)
	stwu	1, -320(1)
.L_invoke_prologue_end:
	mr	11, 7			# r11 = descriptor (frees r7)
	mr	12, 6			# r12 = stackArgBytes (frees r6)

	cmpwi	12, 0
	beq	.L_invoke_copy_done
	li	6, 0
.L_invoke_copy_loop:
	lbzx	0, 5, 6
	addi	9, 1, 56
	stbx	0, 9, 6
	addi	6, 6, 1
	cmpw	6, 12
	blt	.L_invoke_copy_loop
.L_invoke_copy_done:

	lfd	1, 0(4)
	lfd	2, 8(4)
	lfd	3, 16(4)
	lfd	4, 24(4)
	lfd	5, 32(4)
	lfd	6, 40(4)
	lfd	7, 48(4)
	lfd	8, 56(4)
	lfd	9, 64(4)
	lfd	10, 72(4)
	lfd	11, 80(4)
	lfd	12, 88(4)
	lfd	13, 96(4)

	# Highest offset first, so r3 (our own gpr-array base pointer) is
	# only overwritten once nothing more is read through it.
	lwz	10, 28(3)
	lwz	9, 24(3)
	lwz	8, 20(3)
	lwz	7, 16(3)
	lwz	6, 12(3)
	lwz	5, 8(3)
	lwz	4, 4(3)
	lwz	3, 0(3)

	lwz	0, 0(11)
	mtctr	0
	lwz	2, 4(11)
	bctrl

	lwz	2, 312(1)
	lwz	0, 316(1)
	addi	1, 1, 320
	mtlr	0
	blr
.L_invoke_end:

# Function table entry: begin, end, handler, handler data, prologue end.
# No language-specific unwind handler; this is just enough for the OS
# unwinder to walk past this frame if it ever needs to.
	.section	.pdata,"dr"
	.p2align	2
	.long	..XPTC__InvokebyIndex
	.long	.L_invoke_end
	.long	0
	.long	0
	.long	.L_invoke_prologue_end
	.text
