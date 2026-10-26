/*
 * libffi for Windows NT on MIPS: the two assembly functions of o32.S,
 * written for this system. o32.S is for ELF and position-independent
 * code. Here the functions have the prologue form and the function table
 * entries (.pdata) that the exception handling of Windows NT needs to
 * unwind through them.
 *
 * The contract with ffi.c is unchanged.
 */

/* Type codes of ffi.h; they are part of libffi's binary interface. */
#define FFI_TYPE_INT 1
#define FFI_TYPE_FLOAT 2
#define FFI_TYPE_DOUBLE 3
#define FFI_TYPE_UINT64 11
/* The floating-point arguments in $f12 and $f14: two bits for each. */
#define FFI_ARGS_D FFI_TYPE_DOUBLE
#define FFI_ARGS_F FFI_TYPE_FLOAT
#define FFI_ARGS_DD (FFI_TYPE_DOUBLE | (FFI_TYPE_DOUBLE << 2))
#define FFI_ARGS_FF (FFI_TYPE_FLOAT | (FFI_TYPE_FLOAT << 2))
#define FFI_ARGS_FD (FFI_TYPE_FLOAT | (FFI_TYPE_DOUBLE << 2))
#define FFI_ARGS_DF (FFI_TYPE_DOUBLE | (FFI_TYPE_FLOAT << 2))

	.text
	.set	noreorder
	.set	nomacro
	.set	noat

/*
 * int ffi_call_O32(void (*prepare)(char *stack, extended_cif *, int bytes,
 *                                  int flags),
 *                  extended_cif *ecif, unsigned bytes, unsigned flags,
 *                  unsigned *rvalue, void (*function)(void));
 *
 * Makes the argument area on the stack, lets prepare() fill it, loads the
 * argument registers from its first words, and calls the function.
 */
#define CALL_FRAME 32
#define ECIF (CALL_FRAME + 4)
#define BYTES (CALL_FRAME + 8)
#define FLAGS (CALL_FRAME + 12)
#define RVALUE (CALL_FRAME + 16)
#define FUNCTION (CALL_FRAME + 20)

	.globl	ffi_call_O32
	.p2align	2
	.ent	ffi_call_O32
ffi_call_O32:
	addiu	$sp, $sp, -CALL_FRAME
	sw	$ra, 28($sp)
	sw	$fp, 24($sp)
	sw	$17, 20($sp)
	sw	$16, 16($sp)
	move	$fp, $sp
$ffi_call_prolog_end:
	sw	$5, ECIF($fp)
	sw	$6, BYTES($fp)
	sw	$7, FLAGS($fp)
	move	$16, $4

	/* The area: at least the four register words, a multiple of 8. */
	addiu	$17, $6, 7
	addiu	$1, $zero, -8
	and	$17, $17, $1
	slti	$1, $17, 16
	beqz	$1, 1f
	nop
	addiu	$17, $zero, 16
1:
	/* The system routine touches the new stack pages; size in $24. */
	addiu	$sp, $sp, -16
	jal	_RtlCheckStack
	move	$24, $17
	addiu	$sp, $sp, 16
	subu	$sp, $sp, $17

	move	$4, $sp
	lw	$5, ECIF($fp)
	lw	$6, BYTES($fp)
	lw	$7, FLAGS($fp)
	move	$25, $16
	jalr	$25
	addiu	$sp, $sp, -16
	addiu	$sp, $sp, 16

	lw	$8, FLAGS($fp)
	lw	$4, 0($sp)
	lw	$5, 4($sp)
	lw	$6, 8($sp)
	lw	$7, 12($sp)
	andi	$9, $8, 15
	beqz	$9, $call
	addiu	$1, $zero, FFI_ARGS_D
	beq	$9, $1, $first_double
	addiu	$1, $zero, FFI_ARGS_DD
	beq	$9, $1, $first_double
	addiu	$1, $zero, FFI_ARGS_DF
	beq	$9, $1, $first_double
	nop
	b	$second
	lwc1	$f12, 0($sp)
$first_double:
	ldc1	$f12, 0($sp)
$second:
	addiu	$1, $zero, FFI_ARGS_DD
	beq	$9, $1, $second_double
	addiu	$1, $zero, FFI_ARGS_FD
	beq	$9, $1, $second_double
	addiu	$1, $zero, FFI_ARGS_FF
	beq	$9, $1, $second_float_4
	addiu	$1, $zero, FFI_ARGS_DF
	bne	$9, $1, $call
	nop
	b	$call
	lwc1	$f14, 8($sp)
$second_float_4:
	b	$call
	lwc1	$f14, 4($sp)
$second_double:
	ldc1	$f14, 8($sp)
$call:
	lw	$25, FUNCTION($fp)
	jalr	$25
	nop

	/* Store the result by its type, if the caller wants it. */
	lw	$8, RVALUE($fp)
	lw	$9, FLAGS($fp)
	beqz	$8, $call_done
	srl	$9, $9, 4
	andi	$9, $9, 15
	addiu	$1, $zero, FFI_TYPE_INT
	beq	$9, $1, $call_done
	sw	$2, 0($8)
	addiu	$1, $zero, FFI_TYPE_UINT64
	bne	$9, $1, 2f
	addiu	$1, $zero, FFI_TYPE_FLOAT
	sw	$2, 0($8)
	b	$call_done
	sw	$3, 4($8)
2:
	bne	$9, $1, 3f
	addiu	$1, $zero, FFI_TYPE_DOUBLE
	b	$call_done
	swc1	$f0, 0($8)
3:
	bne	$9, $1, $call_done
	nop
	sdc1	$f0, 0($8)
$call_done:
	move	$sp, $fp
	lw	$16, 16($sp)
	lw	$17, 20($sp)
	lw	$fp, 24($sp)
	lw	$ra, 28($sp)
	jr	$ra
	addiu	$sp, $sp, CALL_FRAME
	.end	ffi_call_O32
$ffi_call_end:

/*
 * ffi_closure_O32: the code that a closure's trampoline jumps to, with the
 * address of the ffi_closure in $12. It saves the register arguments and
 * gives them to ffi_closure_mips_inner_O32(closure, rvalue, arguments,
 * fp_arguments), which returns the type code of the result.
 *
 * Frame: 0 home area of the callee, 24 result, 40 $f12, 48 $f14, 60 $ra.
 * The register arguments go to the home area that the caller has above
 * this frame; the stack arguments follow there.
 */
#define CLOSURE_FRAME 64

	.globl	ffi_closure_O32
	.p2align	2
	.ent	ffi_closure_O32
ffi_closure_O32:
	addiu	$sp, $sp, -CLOSURE_FRAME
	sw	$ra, 60($sp)
$ffi_closure_prolog_end:
	sw	$4, CLOSURE_FRAME + 0($sp)
	sw	$5, CLOSURE_FRAME + 4($sp)
	sw	$6, CLOSURE_FRAME + 8($sp)
	sw	$7, CLOSURE_FRAME + 12($sp)
	sdc1	$f12, 40($sp)
	sdc1	$f14, 48($sp)

	move	$4, $12
	addiu	$5, $sp, 24
	addiu	$6, $sp, CLOSURE_FRAME
	jal	ffi_closure_mips_inner_O32
	addiu	$7, $sp, 40

	move	$8, $2
	lw	$2, 24($sp)
	lw	$3, 28($sp)
	addiu	$1, $zero, FFI_TYPE_FLOAT
	bne	$8, $1, 1f
	addiu	$1, $zero, FFI_TYPE_DOUBLE
	b	2f
	lwc1	$f0, 24($sp)
1:
	bne	$8, $1, 2f
	nop
	ldc1	$f0, 24($sp)
2:
	lw	$ra, 60($sp)
	jr	$ra
	addiu	$sp, $sp, CLOSURE_FRAME
	.end	ffi_closure_O32
$ffi_closure_end:

/* Function table entries: begin, end, handler, handler data, prologue end. */
	.section	.pdata,"dr"
	.p2align	2
	.long	ffi_call_O32
	.long	$ffi_call_end
	.long	0
	.long	0
	.long	$ffi_call_prolog_end
	.long	ffi_closure_O32
	.long	$ffi_closure_end
	.long	0
	.long	0
	.long	$ffi_closure_prolog_end
