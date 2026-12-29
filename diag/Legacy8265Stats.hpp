// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
// Single writer in the existing gated AWDL RX path. No allocation, payload
// capture, packet modification, filtering or BA state changes.
struct Legacy8265Stats {
    struct Stream {
        uint64_t stamp, seen, linked;
        uint8_t future[64]; // reason for rejected SN 1..64 ahead of high
        uint8_t ta[6], tid, span;
        uint16_t high;
    };
    Stream streams[16];
    uint32_t frames, skipped, retries, duplicates, retryDuplicates;
    uint32_t jumps, missing, recovered, expired, pending, resets, evictions;
    uint32_t lastSn, lastTid, contiguous, ambiguous, large;
    // D2 only observes the original parser's rejection path. Indices are
    // private to these counters. Never retain packet contents or publish peers.
    enum BadReason : uint8_t { BadNone, BadShortHeader, BadAction, BadOtherType, BadFragment, BadProtected, BadOrdered, BadAmsdu, BadShortPayload, BadOuterLength, BadOuterPadCandidate, BadLlc, BadAwdlHeader, BadIpShort, BadIpOversize, BadIpVersion, BadIpTruncated, BadIpExtra, BadIpPadCandidate, BadUnclassified, ReasonCount };
    uint32_t bad[ReasonCount], byGap[ReasonCount];
    uint32_t malTotal, malIneligible, malNoStream, malOutside, malRepeat, malAlreadyValid, malQueued, malSuperseded, malDiscarded, malMatched, malBefore, malAfter, malPending, malRecovered, malExpired, malLastSn, malLastTid;
    static bool tailZeros(const uint8_t *p, unsigned n, unsigned expected) {
        if (expected>=n || n-expected>3) return false;
        for (unsigned i=expected;i<n;++i) if (p[i]) return false;
        return true;
    }
    static BadReason ipReason(const uint8_t *p,unsigned n) {
        if (n<40) return BadIpShort;
        if (n>1500) return BadIpOversize;
        if ((p[0]>>4)!=6) return BadIpVersion;
        unsigned need=40u+unsigned(p[4])*256u+p[5];
        if (need>n) return BadIpTruncated;
        if (need<n) return tailZeros(p,n,need)?BadIpPadCandidate:BadIpExtra;
        return BadUnclassified;
    }
    static BadReason reason(const uint8_t *p,unsigned n) {
        // inspectIwmRx already checked addresses, DS bits and BSSID.
        if (n<24) return BadShortHeader;
        if (p[0]==0xd0) return BadAction;
        if (p[0]!=8 && p[0]!=0x88) return BadOtherType;
        if ((p[1]&4)||(p[22]&15)) return BadFragment;
        if (p[1]&64) return BadProtected;
        if (p[1]&128) return BadOrdered;
        unsigned h=p[0]==8 ? 24u : 26u;
        if (n<h) return BadShortHeader;
        if (h==26 && (p[24]&128)) return BadAmsdu;
        p+=h; n-=h;
        if (n<8) return BadShortPayload;
        const uint8_t outer[]={0xaa,0xaa,3,0,0,0};
        if (!__builtin_memcmp(p,outer,6)) {
            unsigned field=unsigned(p[6])*256u+p[7];
            p+=8; n-=8;
            if (field==0x86dd) return ipReason(p,n);
            if (field!=n) return tailZeros(p,n,field)?BadOuterPadCandidate:BadOuterLength;
        }
        if (n<16) return BadShortPayload;
        const uint8_t llc[]={0xaa,0xaa,3,0,0x17,0xf2,8,0};
        if (__builtin_memcmp(p,llc,8)) return BadLlc;
        if (p[12]||p[13]||p[14]!=0x86||p[15]!=0xdd) return BadAwdlHeader;
        return ipReason(p+16,n-16);
    }
    void mark(Stream &s, unsigned back, unsigned why, bool early) {
        ++malMatched; ++byGap[why];
        if (early) ++malBefore; else ++malAfter;
        if (back>=64) { ++malExpired; return; }
        s.linked |= 1ULL<<back; ++malPending;
    }
    void reject(const uint8_t *p, unsigned n, uint64_t now) {
        const auto why=reason(p,n);
        ++malTotal; ++bad[why];
        if (n<24 || (p[0]!=8 && p[0]!=0x88) || (p[4]&1) || (p[1]&7) ||
            (p[22]&15) || (p[0]==0x88 && n<26)) { ++malIneligible; return; }
        unsigned tid=p[0]==8?16:p[24]&15;
        unsigned sn=(p[22]>>4)|(unsigned(p[23])<<4);
        malLastSn=sn; malLastTid=tid;
        for (auto &s:streams) {
            if (!s.span || s.tid!=tid || __builtin_memcmp(s.ta,p+10,6) ||
                now-s.stamp>5000000000ULL) continue;
            unsigned ahead=(sn+4096-s.high)&4095;
            if (ahead && ahead<=64) {
                auto &entry=s.future[sn&63];
                if (entry) ++malRepeat;
                else { entry=why; ++malQueued; }
                return;
            }
            unsigned back=(4096-ahead)&4095;
            if (back>=s.span) { ++malOutside; return; }
            uint64_t bit=1ULL<<back;
            if (s.seen&bit) ++malAlreadyValid;
            else if (s.linked&bit) ++malRepeat;
            else mark(s,back,why,false);
            return;
        }
        ++malNoStream;
    }
    void shift(Stream &s, unsigned delta, bool resetEpoch) {
        uint64_t keep=(resetEpoch || delta>=64)?0:(s.linked<<delta);
        uint64_t removed=s.linked ^ ((resetEpoch || delta>=64)?0:(keep>>delta));
        for (;removed;removed&=removed-1) { --malPending; ++malExpired; }
        s.linked=keep;
        for (unsigned i=1;i<=64 && (resetEpoch || i<=delta);++i) {
            auto &why=s.future[(s.high+i)&63];
            if (!why) continue;
            --malQueued;
            if (resetEpoch) ++malDiscarded;
            else if (i==delta) ++malSuperseded;
            else mark(s,delta-i,why,true);
            why=0;
        }
    }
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
                shift(s,0,true);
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
            shift(s,delta,false);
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
            if (s.linked&bit) { ++malRecovered; --malPending; s.linked&=~bit; }
            s.seen|=bit; ++recovered; --pending;
        }
    }
};
