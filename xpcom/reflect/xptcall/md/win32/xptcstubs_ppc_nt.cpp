/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Implement shared vtbl methods: PowerPC with Windows NT (Microsoft C++
 * ABI; argument placement in xptcppc_nt.h).
 *
 * The shared entry in xptcstubs_asm_ppc_nt.s gives the saved R3-R10 and
 * F1-F13, and a pointer to the stack arguments of the caller (its r1 + 56).
 */

#include "xptcprivate.h"
#include "xptiprivate.h"
#include "xptcppc_nt.h"

#include <stdint.h>
#include <string.h>

namespace {

uint32_t
ReadWord(const nt31_ppc_cc::ArgSlot& aSlot, const uint32_t* aGpr,
         const uint8_t* aStackArgs)
{
  if (aSlot.gprIndex >= 0) {
    return aGpr[aSlot.gprIndex];
  }
  uint32_t rel = (uint32_t)aSlot.stackOffset - nt31_ppc_cc::kStackArgBase;
  uint32_t value;
  memcpy(&value, &aStackArgs[rel], 4);
  return value;
}

double
ReadFloat(const nt31_ppc_cc::ArgSlot& aSlot, const uint64_t* aFpr,
          const uint8_t* aStackArgs, uint32_t aSize)
{
  if (aSlot.fprIndex >= 0) {
    double d;
    memcpy(&d, &aFpr[aSlot.fprIndex], 8);
    return d;
  }
  uint32_t rel = (uint32_t)aSlot.stackOffset - nt31_ppc_cc::kStackArgBase;
  if (aSize == 8) {
    double d;
    memcpy(&d, &aStackArgs[rel], 8);
    return d;
  }
  float f;
  memcpy(&f, &aStackArgs[rel], 4);
  return (double)f;
}

} // namespace

extern "C" nsresult
PrepareAndDispatch(nsXPTCStubBase* self, uint32_t methodIndex,
                    const uint32_t* aGpr, const uint64_t* aFpr,
                    const uint8_t* aStackArgs)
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

  if (paramCount > PARAM_BUFFER_COUNT) {
    dispatchParams = new nsXPTCMiniVariant[paramCount];
  } else {
    dispatchParams = paramBuffer;
  }
  NS_ASSERTION(dispatchParams, "no place for params");
  if (!dispatchParams) {
    return NS_ERROR_OUT_OF_MEMORY;
  }

  nt31_ppc_cc::Cursor cursor;
  cursor.Word(); // the object pointer (self): already consumed by the caller

  for (uint8_t i = 0; i < paramCount; i++) {
    const nsXPTParamInfo& param = info->GetParam(i);
    const nsXPTType& type = param.GetType();
    nsXPTCMiniVariant* dp = &dispatchParams[i];

    if (param.IsOut() || !type.IsArithmetic()) {
      nt31_ppc_cc::ArgSlot slot = cursor.Word();
      dp->val.p = (void*)(uintptr_t)ReadWord(slot, aGpr, aStackArgs);
      continue;
    }

    switch (type) {
      case nsXPTType::T_I64:
      case nsXPTType::T_U64: {
        nt31_ppc_cc::ArgSlot lo, hi;
        cursor.Int64(lo, hi);
        uint64_t v = (uint64_t)ReadWord(lo, aGpr, aStackArgs) |
                     ((uint64_t)ReadWord(hi, aGpr, aStackArgs) << 32);
        memcpy(&dp->val.u64, &v, sizeof(v));
        break;
      }
      case nsXPTType::T_FLOAT: {
        nt31_ppc_cc::ArgSlot slot = cursor.Float(false);
        dp->val.f = (float)ReadFloat(slot, aFpr, aStackArgs, 4);
        break;
      }
      case nsXPTType::T_DOUBLE: {
        nt31_ppc_cc::ArgSlot slot = cursor.Float(true);
        dp->val.d = ReadFloat(slot, aFpr, aStackArgs, 8);
        break;
      }
      default: {
        // Every other arithmetic type (I8/I16/I32/U8/U16/U32/BOOL/CHAR/
        // WCHAR) is passed in register width, like any plain pointer.
        nt31_ppc_cc::ArgSlot slot = cursor.Word();
        dp->val.p = (void*)(uintptr_t)ReadWord(slot, aGpr, aStackArgs);
        break;
      }
    }
  }

  result = self->mOuter->CallMethod((uint16_t)methodIndex, info, dispatchParams);

  if (dispatchParams != paramBuffer) {
    delete [] dispatchParams;
  }

  return result;
}

// A stub has no frame: it gives its index to the shared entry, which
// returns to the caller of the stub.
#define STUB_ENTRY(n) \
__attribute__((naked)) nsresult nsXPTCStubBase::Stub##n() \
{ \
  __asm__("li 11, " #n "\n" \
          "b nt31_ppc_xptc_shared_stub\n"); \
}

#define SENTINEL_ENTRY(n) \
nsresult nsXPTCStubBase::Sentinel##n() \
{ \
  NS_ERROR("nsXPTCStubBase::Sentinel called"); \
  return NS_ERROR_NOT_IMPLEMENTED; \
}

#include "xptcstubsdef.inc"
