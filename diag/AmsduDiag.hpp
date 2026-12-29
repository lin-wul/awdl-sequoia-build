// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <AWDLDataPayload.hpp>
namespace ItlAWDL {
struct AmsduDiag {
    uint32_t total, single, aggregate, ambiguous, invalid, subframes, addressMismatch, oneSubframe;
    void observe(const uint8_t *p, size_t n) {
        if (!p || n<26 || p[0]!=0x88 || (p[1]&0xc7) || (p[22]&15) || !(p[24]&0x80)) return;
        ++total;
        IPv6PayloadView ip;
        const bool plain=parseIPv6DataPayload(p+26,n-26,&ip)==ParseResult::Valid;
        size_t at=26;
        unsigned count=0;
        bool valid=true, mismatch=false;
        while(at<n) {
            if(n-at<14) {valid=false;break;}
            const size_t body=(size_t(p[at+12])<<8)|p[at+13];
            if(!body || body>n-at-14 || parseIPv6DataPayload(p+at+14,body,&ip)!=ParseResult::Valid) {valid=false;break;}
            mismatch |= __builtin_memcmp(p+at,p+4,6)!=0 || __builtin_memcmp(p+at+6,p+10,6)!=0;
            ++count;
            at+=14+body;
            if(at<n) {
                const size_t pad=(4-((14+body)&3))&3;
                if(n-at<=pad) {valid=false;break;}
                at+=pad;
            }
        }
        valid=valid && count && at==n;
        if(plain && valid) ++ambiguous;
        else if(plain) ++single;
        else if(valid) ++aggregate;
        else ++invalid;
        if(valid) {subframes+=count; if(count==1) ++oneSubframe; if(mismatch) ++addressMismatch;}
    }
};
}
