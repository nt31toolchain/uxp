/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Platform specific code to invoke XPCOM methods on native objects:
 * Alpha with Windows NT (32-bit pointers, Microsoft C++ ABI).
 *
 * Each argument takes a 64-bit slot. The first six slots go in a0 to a5,
 * or in f16 to f21 for a floating-point value; the others are on the stack.
 * An integer is sign-extended to 64 bits, also an unsigned one, and a float
 * in a register has the form of a double.
 */

#include "xptcprivate.h"

#include <stdint.h>

// Slot 0 is the object; the parameters start at slot 1.
extern "C" void
nt3_xptc_copy_to_slots(uint64_t* aSlots, uint32_t aCount, nsXPTCVariant* aParams)
{
  const uint32_t kRegisterParams = 5;

  for (uint32_t i = 0; i < aCount; i++) {
    nsXPTCVariant* s = &aParams[i];
    uint64_t* d = &aSlots[i];
    if (s->IsPtrData()) {
      *d = (uint64_t)(int64_t)(intptr_t)s->ptr;
      continue;
    }
    switch (s->type) {
      case nsXPTType::T_I8:     *d = (uint64_t)(int64_t)s->val.i8;              break;
      case nsXPTType::T_I16:    *d = (uint64_t)(int64_t)s->val.i16;             break;
      case nsXPTType::T_I32:    *d = (uint64_t)(int64_t)s->val.i32;             break;
      case nsXPTType::T_I64:    *d = (uint64_t)s->val.i64;                      break;
      case nsXPTType::T_U8:     *d = (uint64_t)(int64_t)(int32_t)s->val.u8;     break;
      case nsXPTType::T_U16:    *d = (uint64_t)(int64_t)(int32_t)s->val.u16;    break;
      case nsXPTType::T_U32:    *d = (uint64_t)(int64_t)(int32_t)s->val.u32;    break;
      case nsXPTType::T_U64:    *d = s->val.u64;                                break;
      case nsXPTType::T_BOOL:   *d = (uint64_t)(int64_t)(int32_t)s->val.b;      break;
      case nsXPTType::T_CHAR:   *d = (uint64_t)(int64_t)s->val.c;               break;
      case nsXPTType::T_WCHAR:  *d = (uint64_t)(int64_t)(int32_t)s->val.wc;     break;
      case nsXPTType::T_DOUBLE: memcpy(d, &s->val.d, sizeof(double));           break;
      case nsXPTType::T_FLOAT:
        if (i < kRegisterParams) {
          double value = s->val.f;
          memcpy(d, &value, sizeof(double));
        } else {
          *d = 0;
          memcpy(d, &s->val.f, sizeof(float));
        }
        break;
      default:
        // all the others are plain pointer types
        *d = (uint64_t)(int64_t)(intptr_t)s->val.p;
        break;
    }
  }
}

/*
 * nsresult NS_InvokeByIndex(nsISupports* that, uint32_t methodIndex,
 *                           uint32_t paramCount, nsXPTCVariant* params)
 *
 * The slots are on the stack: the first six go into both register sets, so
 * that the method finds each value in the register of its type; the rest
 * stay at 0(sp) for the call.
 */
__asm__(
  ".text\n"
  ".set noat\n"
  ".globl NS_InvokeByIndex\n"
  ".p2align 4\n"
  "NS_InvokeByIndex:\n"
  "  lda $30,-32($30)\n"
  "  stq $26,0($30)\n"
  "  stq $15,8($30)\n"
  "  bis $30,$30,$15\n"
  "$nt3_xptc_invoke_body:\n"
  "  stl $17,16($15)\n"            // methodIndex
  "  bis $31,5,$2\n"               // slots = max(5, paramCount) + 1
  "  cmplt $2,$18,$1\n"
  "  cmovne $1,$18,$2\n"
  "  s8addq $2,23,$1\n"
  "  bic $1,15,$1\n"
  "  subq $30,$1,$30\n"
  "  stq $16,0($30)\n"             // the object in slot 0
  "  lda $16,8($30)\n"
  "  bis $18,$18,$17\n"
  "  bis $19,$19,$18\n"
  "  bsr $26,nt3_xptc_copy_to_slots\n"
  "  ldq $16,0($30)\n"
  "  ldq $17,8($30)\n"
  "  ldq $18,16($30)\n"
  "  ldq $19,24($30)\n"
  "  ldq $20,32($30)\n"
  "  ldq $21,40($30)\n"
  "  ldt $f17,8($30)\n"
  "  ldt $f18,16($30)\n"
  "  ldt $f19,24($30)\n"
  "  ldt $f20,32($30)\n"
  "  ldt $f21,40($30)\n"
  "  lda $30,48($30)\n"
  "  ldl $1,0($16)\n"              // vtable
  "  ldl $2,16($15)\n"
  "  s4addl $2,$1,$1\n"
  "  ldl $27,0($1)\n"
  "  jsr $26,($27),0\n"
  "  bis $15,$15,$30\n"
  "  ldq $26,0($30)\n"
  "  ldq $15,8($30)\n"
  "  lda $30,32($30)\n"
  "  ret $31,($26),1\n"
  "$nt3_xptc_invoke_end:\n"
  ".set at\n"
  // Function table entry: begin, end, handler, handler data, prologue end.
  ".section .pdata,\"dr\"\n"
  ".p2align 2\n"
  ".long NS_InvokeByIndex\n"
  ".long $nt3_xptc_invoke_end\n"
  ".long 0\n"
  ".long 0\n"
  ".long $nt3_xptc_invoke_body\n"
  ".text\n"
);
