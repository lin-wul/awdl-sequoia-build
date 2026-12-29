// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <cstring>
#include <initializer_list>
#include "Amsdu8265Stats.hpp"

int main() {
    using namespace ItlAWDL;
    using D = Discovery8265Stats;
    D s{};
    uint8_t frame[24 + 16 + 60] = {0x08};
    frame[4] = 0x33;
    frame[10] = 2;
    memcpy(frame + 16, kIwmRxAwdlBssid, 6);
    uint8_t ip[60] = {0x60, 0, 0, 0, 0, 20, 17};
    ip[42] = 0x14;
    ip[43] = 0xe9;
    ip[45] = 20;
    size_t written = 0;
    assert(buildIPv6DataPayload(ip, sizeof(ip), 1, frame + 24, 76, &written) == BuildResult::Ready);
    for (size_t n = 0; n < sizeof(frame); ++n)
        assert(!D::inspect(frame, n).mdns);
    auto inspect = [&]() { return D::inspect(frame, sizeof(frame)); };
    auto group = inspect();
    s.submit(group);
    s.receive(group);
    memset(frame + 4, 0xff, 6);
    auto broadcast = inspect();
    s.submit(broadcast);
    s.receive(broadcast);
    frame[4] = 4;
    auto *p = frame + 40;
    p[40] = 0x14;
    p[41] = 0xe9;
    p[43] = 0xea;
    auto reply = inspect();
    s.submit(reply);
    s.receive(reply);
    assert(s.txUnicast == 1 && s.txBroadcast == 1 && s.txMulticast == 1);
    assert(s.rxUnicast == 1 && s.rxBroadcast == 1 && s.rxMulticast == 1);
    assert(s.txMulticastMdns == 1 && s.txMdns == 3 && s.rxMdns == 3);
    assert(!s.multicastOK && !s.rxMdnsHandedOff);

    auto slot = group.destination;
    s.reclaim(slot, false, true, 1);
    s.reclaim(slot, true, true, 1);
    s.reclaim(broadcast.destination, true, false, 9);
    s.reclaim(reply.destination, true, true, 1);
    assert(s.multicastNoStatus == 1 && !s.multicastOK && !s.multicastFailed);
    slot = group.destination;
    s.reclaim(slot, true, true, 1);
    slot = group.destination;
    s.reclaim(slot, true, false, 9);
    assert(s.multicastOK == 1 && s.multicastFailed == 1 && s.multicastLastStatus == 9);

    uint8_t aggregate[26 + 92 + 90] = {0x88};
    memcpy(aggregate + 4, frame + 4, 18);
    aggregate[24] = 0x80;
    for (unsigned offset : {26u, 118u}) {
        memcpy(aggregate + offset, frame + 4, 12);
        aggregate[offset + 13] = 76;
        memcpy(aggregate + offset + 14, frame + 24, 76);
    }
    Amsdu8265Stats a{};
    Amsdu8265Stats::Plan plan;
    a.observe(aggregate, sizeof(aggregate), &plan, true);
    assert(plan.count == 2 && plan.mdns == 2);
    a.observe(aggregate, sizeof(aggregate), &plan);
    assert(plan.count == 2 && !plan.mdns);

    p[41] = 0xea;
    assert(!inspect().mdns);
    p[41] = 0xe9;
    p[45] = 21;
    assert(!inspect().mdns);
    p[45] = 20;
    p[6] = 44;
    assert(!inspect().mdns);
    p[6] = 17;
    frame[1] = 0x40;
    assert(!inspect().mdns);
}
