/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

/* Platform specific code to invoke XPCOM methods on native objects:
 * MIPS with Windows NT (o32 argument rules, Microsoft C++ ABI).
 *
 * The first argument is the object, an integer word. The rules then pass
 * all other arguments as integer words too, floating-point values
 * included: the first four words in registers, the others on the stack. A
 * call of the method through a function type with a fixed number of words
 * thus gives each method its arguments; the method does not read the words
 * that it does not have. No assembly code is necessary.
 */

#include "xptcprivate.h"

#include <stdint.h>

namespace {

// Words after the object. Each parameter needs two words at most, and one
// more for the alignment of a 64-bit value.
const uint32_t kMaxWords = 48;

typedef nsresult (*Method)(nsISupports*,
  uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
  uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
  uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
  uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
  uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
  uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);

// Stores a 64-bit value at an even word position: position 0 is the object.
template <typename T>
uint32_t
Store64(uint32_t* aWords, uint32_t aCount, T aValue)
{
  if (!(aCount & 1)) {
    aCount++;
  }
  if (aCount + 2 <= kMaxWords) {
    memcpy(&aWords[aCount], &aValue, sizeof(aValue));
  }
  return aCount + 2;
}

} // namespace

EXPORT_XPCOM_API(nsresult)
NS_InvokeByIndex(nsISupports* that, uint32_t methodIndex,
                 uint32_t paramCount, nsXPTCVariant* params)
{
  uint32_t w[kMaxWords] = {0};
  // w[i] is the word at position i + 1 of the argument list.
  uint32_t count = 0;

  for (uint32_t i = 0; i < paramCount; i++) {
    nsXPTCVariant* s = &params[i];
    if (s->IsPtrData()) {
      if (count < kMaxWords) {
        w[count] = (uint32_t)(uintptr_t)s->ptr;
      }
      count++;
      continue;
    }
    uint32_t word = 0;
    switch (s->type) {
      case nsXPTType::T_I8:     word = (uint32_t)s->val.i8;   break;
      case nsXPTType::T_I16:    word = (uint32_t)s->val.i16;  break;
      case nsXPTType::T_I32:    word = (uint32_t)s->val.i32;  break;
      case nsXPTType::T_U8:     word = (uint32_t)s->val.u8;   break;
      case nsXPTType::T_U16:    word = (uint32_t)s->val.u16;  break;
      case nsXPTType::T_U32:    word = (uint32_t)s->val.u32;  break;
      case nsXPTType::T_BOOL:   word = (uint32_t)s->val.b;    break;
      case nsXPTType::T_CHAR:   word = (uint32_t)s->val.c;    break;
      case nsXPTType::T_WCHAR:  word = (uint32_t)s->val.wc;   break;
      case nsXPTType::T_FLOAT:  memcpy(&word, &s->val.f, sizeof(word)); break;
      case nsXPTType::T_I64:
        count = Store64(w, count, s->val.i64);
        continue;
      case nsXPTType::T_U64:
        count = Store64(w, count, s->val.u64);
        continue;
      case nsXPTType::T_DOUBLE:
        count = Store64(w, count, s->val.d);
        continue;
      default:
        // all the others are plain pointer types
        word = (uint32_t)(uintptr_t)s->val.p;
        break;
    }
    if (count < kMaxWords) {
      w[count] = word;
    }
    count++;
  }

  if (count > kMaxWords) {
    NS_ERROR("too many arguments for NS_InvokeByIndex");
    return NS_ERROR_FAILURE;
  }

  Method method = (*reinterpret_cast<Method**>(that))[methodIndex];
  return method(that,
    w[0], w[1], w[2], w[3], w[4], w[5], w[6], w[7],
    w[8], w[9], w[10], w[11], w[12], w[13], w[14], w[15],
    w[16], w[17], w[18], w[19], w[20], w[21], w[22], w[23],
    w[24], w[25], w[26], w[27], w[28], w[29], w[30], w[31],
    w[32], w[33], w[34], w[35], w[36], w[37], w[38], w[39],
    w[40], w[41], w[42], w[43], w[44], w[45], w[46], w[47]);
}
