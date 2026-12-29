// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <AWDLIwmReceive.hpp>
#include <AWDLAmsdu.hpp>
#include "Legacy8265Stats.hpp"
#include "Discovery8265Stats.hpp"

struct Amsdu8265Stats {
    uint32_t single, multi, subframes, maxCount;
    uint32_t shortHeader, zeroLength, truncated, tail, limit;
    uint32_t addressMismatch, badPayload, plain, wrapped, candidate, direct;
    uint32_t split, handedOff, failed;

    // Local to one gated RX call. Publish the count only after full validation.
    struct Plan {
        uint16_t sizes[64];
        unsigned count = 0, largest = 0, mdns = 0;
    };

    void observe(const uint8_t *frame, unsigned length, Plan *plan = nullptr, bool discovery = false) {
        if (plan) plan->count = plan->largest = plan->mdns = 0;
        if (Legacy8265Stats::reason(frame, length) != Legacy8265Stats::BadAmsdu) return;
        const uint8_t *p = frame + 26;
        unsigned left = length - 26;
        ItlAWDL::IPv6PayloadView ip;
        // Independent probe for payloads already stripped of the subframe header.
        if (ItlAWDL::parseIPv6DataPayload(p, left, &ip) == ItlAWDL::ParseResult::Valid)
            ++direct;

        unsigned count = 0;
        bool mismatch = false, invalid = false, hasPlain = false, hasWrapper = false;
        for (;;) {
            if (count == 64) { ++limit; return; }
            if (left < 14) { ++shortHeader; return; }
            const unsigned size = (unsigned(p[12]) << 8) | p[13];
            if (!size) { ++zeroLength; return; }
            if (size > left - 14) { ++truncated; return; }
            if (plan) {
                plan->sizes[count] = uint16_t(size);
                if (size > plan->largest) plan->largest = size;
            }
            if (__builtin_memcmp(p, frame + 4, 12)) mismatch = true;
            if (ItlAWDL::parseIPv6DataPayload(p + 14, size, &ip) != ItlAWDL::ParseResult::Valid)
                invalid = true;
            else {
                if (discovery && plan && Discovery8265Stats::mdns(ip)) ++plan->mdns;
                if (ip.lowLatency) hasPlain = true;
                else if (ItlAWDL::hasOuterDataHeader(p + 14, size)) hasWrapper = true;
            }
            ++count;
            const unsigned used = 14 + size;
            left -= used;
            if (!left) break;
            // Only non-final subframes have padding, relative to their own start.
            const unsigned pad = ItlAWDL::amsduPad(used);
            if (left <= pad) { ++tail; return; }
            p += used + pad;
            left -= pad;
        }
        if (count == 1) ++single; else ++multi;
        subframes += count;
        if (count > maxCount) maxCount = count;
        if (mismatch) ++addressMismatch;
        if (invalid) ++badPayload;
        if (hasPlain) ++plain;
        if (hasWrapper) ++wrapped;
        if (mismatch || invalid || hasPlain || (frame[4] & 1)) return;
        ++candidate;
        if (plan) plan->count = count;
    }

    // The native observer borrows each frame synchronously. Check the largest
    // output before the first submission and reuse one contiguous buffer.
    template<class Submit>
    bool deliver(const Plan &plan, const uint8_t *frame, uint8_t *out, size_t capacity, Submit submit) {
        if (!plan.count || !out || capacity < 26 + plan.largest + ItlAWDL::kIwmRxFcsBytes) {
            ++failed;
            return false;
        }
        __builtin_memcpy(out, frame, 26);
        out[24] &= 0x7f;
        unsigned offset = 26;
        for (unsigned i = 0; i < plan.count; ++i) {
            const unsigned size = plan.sizes[i];
            __builtin_memcpy(out + 26, frame + offset + 14, size);
            __builtin_memset(out + 26 + size, 0, ItlAWDL::kIwmRxFcsBytes);
            submit(out, 26 + size + ItlAWDL::kIwmRxFcsBytes);
            ++handedOff;
            offset += 14 + size + ItlAWDL::amsduPad(14 + size);
        }
        ++split;
        return true;
    }
};
