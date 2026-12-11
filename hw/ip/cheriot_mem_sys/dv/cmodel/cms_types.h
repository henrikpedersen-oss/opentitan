// Copyright lowRISC contributors.
// Licensed under the Apache License, Version 2.0, see LICENSE for details.
// SPDX-License-Identifier: Apache-2.0

#ifndef CMS_TYPES_H_
#define CMS_TYPES_H_

#include <cstdint>
#include "cms_cap.h"
#include "cms_rules.h"

namespace cms {
// TL-UL A-channel opcodes.
enum Op : uint8_t { kPutFull = 0, kPutPartial = 1, kGet = 4 };
constexpr uint8_t kMuBi4True = 0x6;

// Meta SRAM holds the revocation bitmap, followed by the NVM tags and the main SRAM tags.
// Each bit describes eight bytes, so one 32-bit word describes 256 bytes.
struct Map {
  uint32_t sram_base, sram_top, nvm_base, nvm_top, meta_base;
  // Earl Grey: 192 KiB main SRAM (main and secondary, contiguous), 2 MiB NVM, meta SRAM at
  // 0x1100_0000. Gives bitmap 0x0000 (3 KiB), NVM tags 0x0C00 (32 KiB), SRAM tags 0x8C00 (3 KiB).
  static Map earlgrey() { return {0x10000000, 0x10030000, 0x30000000, 0x30200000, 0x11000000}; }
  // The cms bench's default small map: 16 KiB SRAM, 8 KiB NVM.
  static Map cms_small() { return {0x10000000, 0x10004000, 0x30000000, 0x30002000, 0x11000000}; }
  uint32_t sram_bytes() const { return sram_top - sram_base; }
  uint32_t nvm_bytes() const { return nvm_top - nvm_base; }
  uint32_t revbm_bytes() const { return sram_bytes() / 64; }
  uint32_t nvm_tag_off() const { return revbm_bytes(); }
  uint32_t sram_tag_off() const { return nvm_tag_off() + nvm_bytes() / 64; }
  uint32_t meta_top_off() const { return sram_tag_off() + sram_bytes() / 64; }
  bool in_sram(uint32_t a) const { return cms_addr_in_region(a, sram_base, sram_top); }
  bool in_nvm(uint32_t a) const { return cms_addr_in_region(a, nvm_base, nvm_top); }
  bool tagged(uint32_t a) const { return in_sram(a) || in_nvm(a); }
  uint32_t sram_caps() const { return sram_bytes() / 8; }
  // Granule: the 8-byte capability slot, numbered over the SRAM, then the NVM.
  uint32_t granule(uint32_t a) const {
    return cms_tag_granule(a, sram_base, sram_top, nvm_base, sram_caps());
  }
  uint32_t granule_addr(uint32_t g) const {
    return g < sram_caps() ? sram_base + g * 8 : nvm_base + (g - sram_caps()) * 8;
  }
  // The word offset and bit within meta SRAM holding a granule's tag.
  uint32_t tag_word_off(uint32_t g) const {
    return cms_tag_word_off(g, sram_caps(), sram_tag_off(), nvm_tag_off());
  }
  unsigned tag_bit(uint32_t g) const { return cms_tag_bit(g, sram_caps()); }
};

// A tag that may still be open: bit 0 "may be 0", bit 1 "may be 1".
using TagSet = uint8_t;
constexpr TagSet kTag0 = 1, kTag1 = 2, kTagAny = 3;
inline TagSet tag_exact(bool t) { return t ? kTag1 : kTag0; }

// Decode bounds and sealing permissions for revocation checks.
inline uint32_t cap_base(uint32_t addr, uint32_t meta) { return cms_cap_base(addr, meta); }
inline bool cap_sealing(uint32_t meta) { return cms_cap_sealing(meta) != 0; }

// Memory subsystem register offsets.
enum Csr : uint32_t {
  kIntrState = 0x00, kIntrEnable = 0x04, kIntrTest = 0x08, kAlertTest = 0x0c, kRecovErrCode = 0x10,
  kFatalErrCode = 0x14, kTbreRegwen = 0x18, kTbreBase = 0x1c, kTbreNum = 0x20, kTbreStart = 0x24,
  kTbreStatus = 0x28, kTbreEpoch = 0x2c
};

// A request on the core data port, and what the subsystem's host side answered for it.
struct CoreReq {
  uint8_t op;          // kGet, kPutFull, kPutPartial
  uint32_t addr;
  uint8_t size;        // 0, 1, 2
  uint8_t mask;
  uint32_t wdata;
  bool tag;            // cored_tag_h2d: a store's tag, a load's capability hint
  uint8_t ena;         // cheriot_ena_i
  bool host_err;       // the crossbar answered d_error
  bool meta_err;       // the meta SRAM answered an error or an integrity fault for its tag access
  bool bad_integrity = false;  // observed core A-channel command/data integrity (WTRC contract)
};

// The response the model expects: the error, the data in the bytes it is sure of (rdata_care),
// and the tag values allowed.
struct CoreExp {
  bool err;
  uint32_t rdata, rdata_care;
  TagSet rtag;
};

// The response to a bitmap window access, and to a register read: the value in the bits the model
// is sure of.
struct BitmapExp {
  bool err;
  uint32_t rdata, rdata_care;
};
struct CsrExp {
  uint32_t rdata, rdata_care;
};

// One transaction on the core data port, with what the bench observed.
struct CoreTxn {
  uint8_t op;          // kGet, kPutFull, kPutPartial
  uint32_t addr;
  uint8_t size;        // 0, 1, 2
  uint8_t mask;
  uint32_t wdata;
  bool tag;            // cored_tag_h2d: a store's tag, a load's capability hint
  uint8_t ena;         // cheriot_ena_i
  bool host_err;       // xbar_main answered d_error (on the WTRC's read for a capability store to the NVM)
  bool meta_err;       // the meta path answered an error (a fault the bench injected)
  // the response
  bool err;
  uint32_t rdata;
  bool rtag;
};

}  // namespace cms
#endif  // CMS_TYPES_H_
