/* -*- Mode: C++; tab-width: 2; indent-tabs-mode: nil; c-basic-offset: 2 -*- */
/* This Source Code Form is subject to the terms of the Mozilla Public
 * License, v. 2.0. If a copy of the MPL was not distributed with this
 * file, You can obtain one at http://mozilla.org/MPL/2.0/. */

#ifndef xptcppc_nt_h
#define xptcppc_nt_h

#include <stdint.h>

/* Argument placement of Windows NT on PowerPC, for xptcinvoke_ppc_nt.cpp
 * and xptcstubs_ppc_nt.cpp:
 * - 8 GPRs (R3-R10) and 13 FPRs (F1-F13).
 * - Each word of a float or double uses a GPR slot, also with an FPR.
 * - A 64-bit integer starts at an even GPR (R3, R5, R7 or R9).
 * - The other arguments go to the parameter save area at r1 + 56.
 */

namespace nt31_ppc_cc {

const uint32_t kNumGPRs = 8;
const uint32_t kNumFPRs = 13;
const uint32_t kLinkageAreaSize = 24;
const uint32_t kStackArgBase = kLinkageAreaSize + kNumGPRs * 4; /* 56 */

/* Registers (R3 + gprIndex, F1 + fprIndex) and stack offset of one
 * argument; -1 means none. A float or double with an FPR also gets a stack
 * offset when its GPR slots run out. */
struct ArgSlot {
  int32_t gprIndex = -1;
  int32_t fprIndex = -1;
  int32_t stackOffset = -1;
};

class Cursor {
 public:
  /* A plain 4-byte word: a pointer, or any integer type up to 32 bits. */
  ArgSlot Word() {
    ArgSlot slot;
    uint32_t offset = mStackOffset;
    mStackOffset += 4;
    if (mGprIndex < kNumGPRs) {
      slot.gprIndex = (int32_t)mGprIndex++;
    } else {
      slot.stackOffset = (int32_t)offset;
    }
    return slot;
  }

  /* The low and the high half of a 64-bit integer; the low half starts at
   * an even word. */
  void Int64(ArgSlot& aLo, ArgSlot& aHi) {
    if (mStackOffset & 4) {
      mStackOffset += 4;
    }
    uint32_t wordIndex = (mStackOffset - kLinkageAreaSize) / 4;
    if (mGprIndex < wordIndex) {
      mGprIndex = wordIndex;
    }
    aLo = Word();
    aHi = Word();
  }

  /* A float (4 bytes) or a double (8 bytes, 8-byte aligned). Each word
   * uses a GPR slot; the value also goes to the stack when the GPR slots
   * run out. */
  ArgSlot Float(bool aIsDouble) {
    uint32_t size = aIsDouble ? 8 : 4;
    if (aIsDouble && (mStackOffset & 4)) {
      mStackOffset += 4;
    }
    uint32_t offset = mStackOffset;
    mStackOffset += size;

    uint32_t wordIndex = (offset - kLinkageAreaSize) / 4;
    if (mGprIndex < wordIndex) {
      mGprIndex = wordIndex;
    }
    bool allWordsGotGpr = true;
    for (uint32_t i = 0; i < size; i += 4) {
      if (mGprIndex < kNumGPRs) {
        mGprIndex++;
      } else {
        allWordsGotGpr = false;
      }
    }

    ArgSlot slot;
    if (!allWordsGotGpr) {
      slot.stackOffset = (int32_t)offset;
    }
    if (mFprIndex < kNumFPRs) {
      slot.fprIndex = (int32_t)mFprIndex++;
    }
    return slot;
  }

 private:
  uint32_t mGprIndex = 0;
  uint32_t mFprIndex = 0;
  uint32_t mStackOffset = kLinkageAreaSize;
};

} /* namespace nt31_ppc_cc */

#endif /* xptcppc_nt_h */
