#include <cstdio>`n#include <cstdlib>`n#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "CHECK failed at line %d: %s`n", __LINE__, #expr); std::exit(1); } } while (0)
#include <cstring>
#include <AWDLIwmReceive.hpp>
#include <AWDLAmsdu.hpp>
#include "AmsduDiag.hpp"
using namespace ItlAWDL;
int main() {
    uint8_t f[128]={0x08}, g[128]={0x08}, p[512]={};
    f[4]=2; f[10]=4;
    memcpy(f+16,kIwmRxAwdlBssid,6);
    uint8_t ip[41]={0x60}; ip[5]=1;
    size_t written=0;
    CHECK(buildIPv6DataPayload(ip,40,1,f+24,sizeof(f)-24,&written)==BuildResult::Ready);
    const size_t len=24+written;
    memcpy(g,f,len);
    CHECK(buildIPv6DataPayload(ip,41,2,g+24,sizeof(g)-24,&written)==BuildResult::Ready);
    const uint8_t *frames[]={f,g};
    const size_t lengths[]={len,24+written};
    AmsduDiag d{};
    auto check=[&](){CHECK(d.total==d.single+d.aggregate+d.ambiguous+d.invalid);};
    memcpy(p,f,24); p[0]=0x88; p[24]=0x80;
    memcpy(p+26,f+24,len-24);
    CHECK(inspectIwmRx(p,len+2,149,149,p+4).kind==IwmRxKind::Malformed);
    d.observe(p,len+2); CHECK(d.single==1); check();
    p[24]=0; d.observe(p,len+2); CHECK(d.total==1);
    d.observe(nullptr,0); d.observe(p,25); CHECK(d.total==1);
    size_t n=buildAmsdu(frames,lengths,2,0,3,p,sizeof(p));
    CHECK(n>0);
    uint8_t original[512]; memcpy(original,p,n);
    d.observe(p,n); CHECK(d.aggregate==1 && d.subframes==2); check();
    CHECK(memcmp(original,p,n)==0);
    CHECK(inspectIwmRx(p,n,149,149,p+4).kind==IwmRxKind::Malformed);
    p[26]^=2; d.observe(p,n); CHECK(d.addressMismatch==1 && d.aggregate==2); p[26]^=2;
    d.observe(p,n-1); CHECK(d.invalid==1); check();
    p[38]=0xff; p[39]=0xff; d.observe(p,n); CHECK(d.invalid==2); check();
    n=buildAmsdu(frames,lengths,1,0,4,p,sizeof(p));
    CHECK(n>0); d.observe(p,n); CHECK(d.oneSubframe==1 && d.aggregate==3); check();
    p[1]=0x40; d.observe(p,n); CHECK(d.total==6); p[1]=0;
    p[22]|=1; d.observe(p,n); CHECK(d.total==6); check();
}
