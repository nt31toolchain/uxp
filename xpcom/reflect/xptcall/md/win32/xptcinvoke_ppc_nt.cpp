/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Platform specific code to invoke XPCOM methods on native objects:
 * PowerPC with Windows NT (Microsoft C++ ABI; argument placement in
 * xptcppc_nt.h). The call itself is in xptcinvoke_asm_ppc_nt.s.
 */

#include "xptcprivate.h"
#include "xptcppc_nt.h"

#include <stdint.h>
#include <string.h>

extern "C" nsresult
XPTC__InvokebyIndex(const uint32_t* aGpr, const uint64_t* aFpr,
                     const uint8_t* aStackArgs, uint32_t aStackArgBytes,
                     const void* aDescriptor);

namespace {

/* Maximum bytes of the arguments on the stack. */
const uint32_t kMaxOverflowBytes = 256;

struct Builder {
  uint32_t gpr[nt31_ppc_cc::kNumGPRs] = {0};
  uint64_t fpr[nt31_ppc_cc::kNumFPRs] = {0};
  uint8_t stack[kMaxOverflowBytes] = {0};
  uint32_t stackBytes = 0;
  bool overflowed = false;

  void PutWord(const nt31_ppc_cc::ArgSlot& aSlot, uint32_t aValue) {
    if (aSlot.gprIndex >= 0) {
      gpr[aSlot.gprIndex] = aValue;
      return;
    }
    uint32_t rel = (uint32_t)aSlot.stackOffset - nt31_ppc_cc::kStackArgBase;
    if (rel + 4 > kMaxOverflowBytes) {
      overflowed = true;
      return;
    }
    memcpy(&stack[rel], &aValue, 4);
    if (rel + 4 > stackBytes) {
      stackBytes = rel + 4;
    }
  }

  void PutFloat(const nt31_ppc_cc::ArgSlot& aSlot, double aValue,
                uint32_t aSize) {
    if (aSlot.fprIndex >= 0) {
      memcpy(&fpr[aSlot.fprIndex], &aValue, 8);
    }
    if (aSlot.stackOffset >= 0) {
      uint32_t rel = (uint32_t)aSlot.stackOffset - nt31_ppc_cc::kStackArgBase;
      if (rel + aSize > kMaxOverflowBytes) {
        overflowed = true;
        return;
      }
      if (aSize == 8) {
        memcpy(&stack[rel], &aValue, 8);
      } else {
        float f = (float)aValue;
        memcpy(&stack[rel], &f, 4);
      }
      if (rel + aSize > stackBytes) {
        stackBytes = rel + aSize;
      }
    }
  }
};

} // namespace

EXPORT_XPCOM_API(nsresult)
NS_InvokeByIndex(nsISupports* that, uint32_t methodIndex,
                 uint32_t paramCount, nsXPTCVariant* params)
{
  Builder b;
  nt31_ppc_cc::Cursor cursor;

  b.PutWord(cursor.Word(), (uint32_t)(uintptr_t)that);

  for (uint32_t i = 0; i < paramCount; i++) {
    nsXPTCVariant* s = &params[i];
    if (s->IsPtrData()) {
      b.PutWord(cursor.Word(), (uint32_t)(uintptr_t)s->ptr);
      continue;
    }
    switch (s->type) {
      case nsXPTType::T_I8:
        b.PutWord(cursor.Word(), (uint32_t)s->val.i8);
        break;
      case nsXPTType::T_I16:
        b.PutWord(cursor.Word(), (uint32_t)s->val.i16);
        break;
      case nsXPTType::T_I32:
        b.PutWord(cursor.Word(), (uint32_t)s->val.i32);
        break;
      case nsXPTType::T_U8:
        b.PutWord(cursor.Word(), (uint32_t)s->val.u8);
        break;
      case nsXPTType::T_U16:
        b.PutWord(cursor.Word(), (uint32_t)s->val.u16);
        break;
      case nsXPTType::T_U32:
        b.PutWord(cursor.Word(), (uint32_t)s->val.u32);
        break;
      case nsXPTType::T_BOOL:
        b.PutWord(cursor.Word(), (uint32_t)s->val.b);
        break;
      case nsXPTType::T_CHAR:
        b.PutWord(cursor.Word(), (uint32_t)s->val.c);
        break;
      case nsXPTType::T_WCHAR:
        b.PutWord(cursor.Word(), (uint32_t)s->val.wc);
        break;
      case nsXPTType::T_I64: {
        nt31_ppc_cc::ArgSlot lo, hi;
        cursor.Int64(lo, hi);
        uint64_t v = (uint64_t)s->val.i64;
        b.PutWord(lo, (uint32_t)v);
        b.PutWord(hi, (uint32_t)(v >> 32));
        break;
      }
      case nsXPTType::T_U64: {
        nt31_ppc_cc::ArgSlot lo, hi;
        cursor.Int64(lo, hi);
        b.PutWord(lo, (uint32_t)s->val.u64);
        b.PutWord(hi, (uint32_t)(s->val.u64 >> 32));
        break;
      }
      case nsXPTType::T_FLOAT:
        b.PutFloat(cursor.Float(false), (double)s->val.f, 4);
        break;
      case nsXPTType::T_DOUBLE:
        b.PutFloat(cursor.Float(true), s->val.d, 8);
        break;
      default:
        // all the others are plain pointer types
        b.PutWord(cursor.Word(), (uint32_t)(uintptr_t)s->val.p);
        break;
    }
  }

  if (b.overflowed) {
    NS_ERROR("too many arguments for NS_InvokeByIndex");
    return NS_ERROR_FAILURE;
  }

  void* const* vtable = *reinterpret_cast<void* const* const*>(that);
  const void* descriptor = vtable[methodIndex];
  return XPTC__InvokebyIndex(b.gpr, b.fpr, b.stack, b.stackBytes, descriptor);
}
