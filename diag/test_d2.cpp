#include <cassert>
#include <cstring>
#include <AWDLIwmReceive.hpp>
#include "Legacy8265Stats.hpp"

using Stats = Legacy8265Stats;
void invariant(const Stats &s) {
    unsigned bad=0, hits=0;
    for(unsigned i=1;i<Stats::ReasonCount;i++){bad+=s.bad[i];hits+=s.byGap[i];}
    assert(bad==s.malTotal && hits==s.malMatched);
    assert(s.missing==s.expired+s.pending+s.recovered);
    assert(s.malMatched==s.malExpired+s.malPending+s.malRecovered);
    assert(s.malMatched==s.malBefore+s.malAfter && s.malMatched<=s.missing);
    assert(s.malExpired<=s.expired && s.malPending<=s.pending && s.malRecovered<=s.recovered);
    assert(s.malTotal==hits+s.malIneligible+s.malNoStream+s.malOutside+s.malRepeat+
           s.malAlreadyValid+s.malQueued+s.malSuperseded+s.malDiscarded);
}

int main() {
    uint8_t p[1600]={0x88};
    p[4]=2; p[10]=4;
    memcpy(p+16,ItlAWDL::kIwmRxAwdlBssid,6);
    const uint8_t llc[]={0xaa,0xaa,3,0,0x17,0xf2,8,0,3,4,0,0,0,0,0x86,0xdd,0x60};
    memcpy(p+26,llc,sizeof(llc));
    auto classify=[&](int n,Stats::BadReason reason) {
        auto view=ItlAWDL::inspectIwmRx(p,n,149,149,p+4);
        assert(view.kind==ItlAWDL::IwmRxKind::Malformed);
        assert(Stats::reason(p,n)==reason);
    };
    assert(ItlAWDL::inspectIwmRx(p,82,149,149,p+4).kind==ItlAWDL::IwmRxKind::Data);
    classify(25,Stats::BadShortHeader);
    classify(28,Stats::BadShortPayload);
    classify(81,Stats::BadIpShort);
    classify(83,Stats::BadIpPadCandidate);
    classify(86,Stats::BadIpExtra);
    classify(1543,Stats::BadIpOversize);
    p[47]=1; classify(82,Stats::BadIpTruncated); p[47]=0;
    p[42]=0x40; classify(82,Stats::BadIpVersion); p[42]=0x60;
    p[26]=0; classify(82,Stats::BadLlc); p[26]=0xaa;
    p[38]=1; classify(82,Stats::BadAwdlHeader); p[38]=0;
    p[30]=p[31]=0; classify(82,Stats::BadOuterLength);
    p[32]=0;p[33]=47; classify(82,Stats::BadOuterPadCandidate);
    p[32]=0x86;p[33]=0xdd;p[34]=0x60;classify(75,Stats::BadIpPadCandidate);
    memcpy(p+26,llc,sizeof(llc));
    p[24]=128;classify(82,Stats::BadAmsdu);p[24]=0;
    p[1]=4;classify(82,Stats::BadFragment);
    p[1]=64;classify(82,Stats::BadProtected);
    p[1]=128;classify(82,Stats::BadOrdered);p[1]=0;
    p[0]=0x48;classify(82,Stats::BadOtherType);p[0]=0x88;
    Stats s{};
    uint64_t now=1;
    auto packet=[&](unsigned sn,bool rejected=false) {
        p[22]=sn<<4;p[23]=sn>>4;p[24]=rejected?128:0;
        if(rejected) s.reject(p,82,now++); else s.observe(p,82,now++);
        invariant(s);
    };
    packet(4094); packet(4095,true); packet(4095,true); packet(1);
    packet(0,true); packet(0,true); packet(0);
    assert(s.malBefore==1 && s.malAfter==1 && s.malRecovered==1 && s.malRepeat==2);
    assert(s.byGap[Stats::BadAmsdu]==2);
    packet(1,true); packet(2,true); packet(2);
    assert(s.malAlreadyValid==1 && s.malSuperseded==1);
    packet(3,true); packet(69); assert(s.malExpired==2);
    packet(5,true); assert(s.malOutside==1);
    p[10]=6; packet(70,true); p[10]=4; packet(71);
    p[24]=129; s.reject(p,82,now++); assert(s.malNoStream==2);
    packet(72,true); now+=6000000000ULL;packet(73);assert(s.malDiscarded==1);
    p[4]=1; packet(74,true); p[4]=2; assert(s.malIneligible==1);
    for(unsigned i=0;i<30;i++){p[10]=2*i+4;packet(0);packet(1,true);packet(3);packet(4,true);}
    assert(s.evictions>0);
    for(unsigned i=1;i<12000;i++){
        packet(i&4095,true); if (i%3==0) packet(i&4095);
        if(i%7==0) packet((i-2)&4095);
    }
}
