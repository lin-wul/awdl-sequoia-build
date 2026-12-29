#include <stdint.h>
#include <cassert>
#include "Legacy8265Stats.hpp"
int main() {
    Legacy8265Stats s{};
    uint8_t p[26]={0x88};
    uint64_t t=1;
    auto send=[&](unsigned n, int flags=0) {
        p[1]=flags; p[22]=(n&15)<<4; p[23]=n>>4;
        s.observe(p,sizeof(p),t++);
        assert(s.missing==s.pending+s.expired+s.recovered);
    };
    send(4095); send(0); send(3); send(1,8); send(1,8); send(3);
    assert(s.frames==6 && s.contiguous==1 && s.jumps==1 && s.pending==1);
    assert(s.recovered==1 && s.duplicates==2 && s.retryDuplicates==1 && s.retries==2);
    p[24]=3; send(190); p[10]=12; send(500); p[10]=0; p[24]=0;
    send(4); assert(s.missing==2);
    for(unsigned i=5;i<=67;i++) send(i);
    assert(s.expired==1 && !s.pending);
    send(2); assert(s.ambiguous==1);
    send(131); assert(s.pending==63);
    send(500); assert(!s.pending && s.resets==1);
    t+=6000000000ULL; send(510); assert(s.resets==2);
    send(511,4); p[4]=1; send(512); p[4]=0; s.observe(p,23,t);
    s.observe(p,25,t); assert(s.skipped==4);
    p[0]=8; send(12); assert(s.lastTid==16);
    for(unsigned i=1;i<50;i++){p[10]=i;send(0);send(2);}
    assert(s.evictions && s.pending==16);
    for(unsigned i=0;i<10000;i++) send((i*73u)&4095);
}
