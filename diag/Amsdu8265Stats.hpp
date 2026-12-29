// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <AWDLDataPayload.hpp>
#include "Legacy8265Stats.hpp"

// Called only on the legacy rejection path. Never retain or hand off packet views.
struct Amsdu8265Stats {
    uint32_t single, multi, subframes, maxCount;
    uint32_t shortHeader, zeroLength, truncated, tail, limit;
    uint32_t addressMismatch, badPayload, plain, wrapped, candidate, direct;

    void observe(const uint8_t *frame, unsigned length) {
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
            if (__builtin_memcmp(p, frame + 4, 12)) mismatch = true;
            if (ItlAWDL::parseIPv6DataPayload(p + 14, size, &ip) != ItlAWDL::ParseResult::Valid)
                invalid = true;
            else if (ip.lowLatency)
                hasPlain = true;
            else if (ItlAWDL::hasOuterDataHeader(p + 14, size))
                hasWrapper = true;
            ++count;
            const unsigned used = 14 + size;
            left -= used;
            if (!left) break;
            // Only non-final subframes have padding, relative to their own start.
            const unsigned pad = (4 - (used & 3)) & 3;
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
        if (!mismatch && !invalid && !hasPlain && !(frame[4] & 1)) ++candidate;
    }
};
