// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// Single writer in the existing gated AWDL RX path. No allocation, payload
// capture, packet modification, filtering or BA state changes.
struct Legacy8265Stats {
    struct Stream {
        uint64_t stamp, seen;
        uint8_t ta[6], tid, span;
        uint16_t high;
    };
    Stream streams[16];
    uint32_t frames, skipped, retries, duplicates, retryDuplicates;
    uint32_t jumps, missing, recovered, expired, pending, resets, evictions;
    uint32_t lastSn, lastTid, contiguous, ambiguous, large;
    static unsigned holes(const Stream &s) {
        unsigned n=s.span;
        for (uint64_t bits=s.seen; bits; bits &= bits-1) --n;
        return n;
    }
    void observe(const uint8_t *p, unsigned len, uint64_t now) {
        // Only direct unicast data. Do not conflate fragments with duplicates.
        if (len < 24 || (p[0]&15)!=8 || (p[1]&7) || (p[4]&1) ||
            (p[22]&15) || ((p[0]&128) && len<26)) { ++skipped; return; }
        const unsigned tid = (p[0]&128) ? (p[24]&15) : 16;
        const unsigned sn = (p[22]>>4) | (unsigned(p[23])<<4);
        const bool retry = (p[1]&8)!=0;
        ++frames;
        if (len >= 500) ++large;
        if (retry) ++retries;
        lastSn=sn; lastTid=tid;
        Stream *slot=&streams[0];
        bool match=false;
        for (auto &v:streams) {
            if (v.span && v.tid==tid && !__builtin_memcmp(v.ta,p+10,6)) {
                slot=&v; match=true; break;
            }
            if (!v.span || v.stamp < slot->stamp) slot=&v;
        }
        Stream &s=*slot;
        const unsigned delta=(sn+4096-s.high)&4095;
        // Start a new epoch on inactivity or a large, ambiguous forward jump.
        if (!match || now-s.stamp>5000000000ULL || (delta>256 && delta<=2048)) {
            if (s.span) {
                if (match) ++resets; else ++evictions;
                unsigned n=holes(s); pending-=n; expired+=n;
            }
            __builtin_memcpy(s.ta,p+10,6);
            s.tid=tid; s.high=sn; s.seen=1; s.span=1; s.stamp=now;
            return;
        }
        s.stamp=now;
        if (delta && delta<2048) {
            const unsigned old=holes(s);
            if (delta==1) ++contiguous; else ++jumps;
            missing+=delta-1;
            s.seen=delta>=64 ? 1ULL : ((s.seen<<delta)|1ULL);
            s.span=(s.span+delta>=64) ? 64 : s.span+delta;
            s.high=sn;
            const unsigned left=holes(s);
            expired+=old+delta-1-left;
            pending=pending-old+left;
            return;
        }
        const unsigned back=(4096-delta)&4095;
        if (back>=s.span) { ++ambiguous; return; }
        const uint64_t bit=1ULL<<back;
        if (s.seen & bit) {
            ++duplicates;
            if (retry) ++retryDuplicates;
        } else {
            s.seen|=bit; ++recovered; --pending;
        }
    }
};
