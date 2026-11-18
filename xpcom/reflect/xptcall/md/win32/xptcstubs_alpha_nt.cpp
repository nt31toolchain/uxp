/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Implement shared vtbl methods: Alpha with Windows NT. See
 * xptcinvoke_alpha_nt.cpp for the argument rules. */

#include "xptcprivate.h"
#include "xptiprivate.h"

#include <stdint.h>

/*
 * aArgs[0] to aArgs[4]: f17 to f21, the floating-point form of the first
 * five parameters. aArgs[5] on: the integer form of all parameters, the
 * first five from a1 to a5, the others from the stack of the caller.
 */
extern "C" nsresult
PrepareAndDispatch(nsXPTCStubBase* self, uint32_t methodIndex, uint64_t* aArgs)
{
  const uint32_t kRegisterParams = 5;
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
  if (paramCount > PARAM_BUFFER_COUNT) {
    dispatchParams = new nsXPTCMiniVariant[paramCount];
  } else {
    dispatchParams = paramBuffer;
  }
  NS_ASSERTION(dispatchParams, "no place for params");
  if (!dispatchParams) {
    return NS_ERROR_OUT_OF_MEMORY;
  }

  for (uint8_t i = 0; i < paramCount; i++) {
    const nsXPTParamInfo& param = info->GetParam(i);
    const nsXPTType& type = param.GetType();
    nsXPTCMiniVariant* dp = &dispatchParams[i];
    uint64_t value = aArgs[kRegisterParams + i];

    if (param.IsOut() || !type.IsArithmetic()) {
      dp->val.p = (void*)(intptr_t)value;
      continue;
    }

    switch (type) {
      case nsXPTType::T_DOUBLE:
        memcpy(&dp->val.d, i < kRegisterParams ? &aArgs[i] : &value, sizeof(double));
        break;
      case nsXPTType::T_FLOAT:
        if (i < kRegisterParams) {
          double d;
          memcpy(&d, &aArgs[i], sizeof(double));
          dp->val.f = (float)d;
        } else {
          memcpy(&dp->val.f, &value, sizeof(float));
        }
        break;
      default:
        // Little-endian: each type is at the start of its slot.
        dp->val.u64 = value;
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
 * The shared entry of the stubs, with the method index in $1. The register
 * arguments go below the stack arguments of the caller, so that the
 * integer forms are one list.
 */
__asm__(
  ".text\n"
  ".set noat\n"
  ".globl nt3_xptc_shared_stub\n"
  ".p2align 4\n"
  "nt3_xptc_shared_stub:\n"
  "  lda $30,-96($30)\n"
  "  stq $26,0($30)\n"
  "$nt3_xptc_stub_body:\n"
  "  stt $f17,16($30)\n"
  "  stt $f18,24($30)\n"
  "  stt $f19,32($30)\n"
  "  stt $f20,40($30)\n"
  "  stt $f21,48($30)\n"
  "  stq $17,56($30)\n"
  "  stq $18,64($30)\n"
  "  stq $19,72($30)\n"
  "  stq $20,80($30)\n"
  "  stq $21,88($30)\n"
  "  bis $1,$1,$17\n"
  "  lda $18,16($30)\n"
  "  bsr $26,PrepareAndDispatch\n"
  "  ldq $26,0($30)\n"
  "  lda $30,96($30)\n"
  "  ret $31,($26),1\n"
  "$nt3_xptc_stub_end:\n"
  ".set at\n"
  // Function table entry: begin, end, handler, handler data, prologue end.
  ".section .pdata,\"dr\"\n"
  ".p2align 2\n"
  ".long nt3_xptc_shared_stub\n"
  ".long $nt3_xptc_stub_end\n"
  ".long 0\n"
  ".long 0\n"
  ".long $nt3_xptc_stub_body\n"
  ".text\n"
);

// A stub has no frame: it gives its index to the shared entry, which
// returns to the caller of the stub.
#define STUB_ENTRY(n) \
__attribute__((naked)) nsresult nsXPTCStubBase::Stub##n() \
{ \
  __asm__("lda $1," #n "($31)\n" \
          "br $31,nt3_xptc_shared_stub\n"); \
}

#define SENTINEL_ENTRY(n) \
nsresult nsXPTCStubBase::Sentinel##n() \
{ \
  NS_ERROR("nsXPTCStubBase::Sentinel called"); \
  return NS_ERROR_NOT_IMPLEMENTED; \
}

#include "xptcstubsdef.inc"
