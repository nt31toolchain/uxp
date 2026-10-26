/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Implement shared vtbl methods: MIPS with Windows NT (o32 argument rules,
 * Microsoft C++ ABI). See xptcinvoke_mips_nt.cpp for the argument rules. */

#include "xptcprivate.h"
#include "xptiprivate.h"

#include <stdint.h>

/*
 * aArgs is the argument list of the stub as words: aArgs[0] is the object,
 * aArgs[1] the first parameter. A 64-bit value is at an even position.
 */
extern "C" nsresult
PrepareAndDispatch(nsXPTCStubBase* self, uint32_t methodIndex, uint32_t* aArgs)
{
#define PARAM_BUFFER_COUNT 16

  nsXPTCMiniVariant paramBuffer[PARAM_BUFFER_COUNT];
  nsXPTCMiniVariant* dispatchParams = nullptr;
  const nsXPTMethodInfo* info = nullptr;
  nsresult result = NS_ERROR_FAILURE;

  NS_ASSERTION(self, "no self");

  self->mEntry->GetMethodInfo(uint16_t(methodIndex), &info);
  NS_ASSERTION(info, "no method info");
  if (!info) {
    return NS_ERROR_UNEXPECTED;
  }

  uint8_t paramCount = info->GetParamCount();

  // setup variant array pointer
  if (paramCount > PARAM_BUFFER_COUNT) {
    dispatchParams = new nsXPTCMiniVariant[paramCount];
  } else {
    dispatchParams = paramBuffer;
  }
  NS_ASSERTION(dispatchParams, "no place for params");
  if (!dispatchParams) {
    return NS_ERROR_OUT_OF_MEMORY;
  }

  uint32_t position = 1;
  for (uint8_t i = 0; i < paramCount; i++) {
    const nsXPTParamInfo& param = info->GetParam(i);
    const nsXPTType& type = param.GetType();
    nsXPTCMiniVariant* dp = &dispatchParams[i];

    if (param.IsOut() || !type.IsArithmetic()) {
      dp->val.p = (void*)(uintptr_t)aArgs[position++];
      continue;
    }

    switch (type) {
      case nsXPTType::T_I64:
      case nsXPTType::T_U64:
      case nsXPTType::T_DOUBLE:
        position += position & 1;
        memcpy(&dp->val.u64, &aArgs[position], sizeof(uint64_t));
        position += 2;
        break;
      default:
        // Little-endian: each smaller type is at the start of its word.
        dp->val.p = (void*)(uintptr_t)aArgs[position++];
        break;
    }
  }

  result = self->mOuter->CallMethod((uint16_t)methodIndex, info, dispatchParams);

  if (dispatchParams != paramBuffer) {
    delete [] dispatchParams;
  }

  return result;
}

/*
 * The shared entry of the stubs, with the method index in $24. The caller
 * of the stub has four words above the stack pointer for the register
 * arguments; with them there, the arguments are one list of words.
 */
__asm__(
  ".text\n"
  ".p2align 2\n"
  ".globl nt3_xptc_shared_stub\n"
  ".ent nt3_xptc_shared_stub\n"
  "nt3_xptc_shared_stub:\n"
  ".set noreorder\n"
  ".set noat\n"
  "  addiu $sp, $sp, -24\n"
  "  sw $ra, 20($sp)\n"
  "$nt3_xptc_prolog_end:\n"
  "  sw $4, 24($sp)\n"
  "  sw $5, 28($sp)\n"
  "  sw $6, 32($sp)\n"
  "  sw $7, 36($sp)\n"
  "  move $5, $24\n"
  "  jal PrepareAndDispatch\n"
  "  addiu $6, $sp, 24\n"
  "  lw $ra, 20($sp)\n"
  "  jr $ra\n"
  "  addiu $sp, $sp, 24\n"
  ".set at\n"
  ".set reorder\n"
  ".end nt3_xptc_shared_stub\n"
  "$nt3_xptc_end:\n"
  // Function table entry: begin, end, handler, handler data, prologue end.
  ".section .pdata,\"dr\"\n"
  ".p2align 2\n"
  ".long nt3_xptc_shared_stub\n"
  ".long $nt3_xptc_end\n"
  ".long 0\n"
  ".long 0\n"
  ".long $nt3_xptc_prolog_end\n"
  ".text\n"
);

// A stub has no frame: it gives its index to the shared entry, which
// returns to the caller of the stub.
#define STUB_ENTRY(n) \
__attribute__((naked)) nsresult nsXPTCStubBase::Stub##n() \
{ \
  __asm__(".set noreorder\n" \
          "  j nt3_xptc_shared_stub\n" \
          "  addiu $24, $zero, " #n "\n" \
          ".set reorder\n"); \
}

#define SENTINEL_ENTRY(n) \
nsresult nsXPTCStubBase::Sentinel##n() \
{ \
  NS_ERROR("nsXPTCStubBase::Sentinel called"); \
  return NS_ERROR_NOT_IMPLEMENTED; \
}

#include "xptcstubsdef.inc"
