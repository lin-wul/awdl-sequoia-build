// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <cstring>
#include <AWDLIwmReceive.hpp>
#include "Amsdu8265Stats.hpp"

int main() {
    uint8_t frame[5000] = {0x88};
    frame[4] = 2;
    frame[10] = 4;
    frame[24] = 128;
    memcpy(frame + 16, ItlAWDL::kIwmRxAwdlBssid, 6);
    uint8_t ip[44] = {0x60};
    auto append = [&](unsigned offset, unsigned extra, bool plain = false) {
        auto *p = frame + offset;
        memcpy(p, frame + 4, 12);
        ip[5] = extra;
        size_t size = 0;
        auto result = plain ?
            ItlAWDL::buildPlainIPv6DataPayload(ip, 40 + extra, p + 14, 80, &size) :
            ItlAWDL::buildIPv6DataPayload(ip, 40 + extra, 1, p + 14, 80, &size);
        assert(result == ItlAWDL::BuildResult::Ready);
        p[12] = size >> 8;
        p[13] = size;
        return unsigned(offset + 14 + size);
    };
    auto probe = [&](unsigned n) {
        Amsdu8265Stats stats{};
        stats.observe(frame, n);
        return stats;
    };
    for (unsigned extra = 0; extra < 4; ++extra) {
        unsigned end = append(26, extra);
        assert(probe(end).single && probe(end).candidate);
        unsigned second = end + ((4 - ((end - 26) & 3)) & 3);
        memset(frame + end, 0xab, second - end);
        unsigned n = append(second, 0);
        assert(ItlAWDL::inspectIwmRx(frame, n, 149, 149, frame + 4).kind ==
               ItlAWDL::IwmRxKind::Malformed);
        auto s = probe(n);
        assert(s.multi && s.candidate && s.subframes == 2 && s.maxCount == 2);
        assert(probe(n - 1).truncated && !probe(n - 1).candidate);
        if (second > end) assert(probe(second).tail);
        assert(probe(second + 13).shortHeader);
        frame[second] ^= 2;
        assert(probe(n).addressMismatch && !probe(n).candidate);
        frame[second] ^= 2;
        frame[second + 14] = 0;
        assert(probe(n).badPayload && !probe(n).candidate);
        n = append(second, 0, true);
        assert(probe(n).plain && !probe(n).candidate);
    }
    unsigned end = append(26, 0);
    memmove(frame + 48, frame + 40, 56);
    const uint8_t outer[] = {0xaa,0xaa,3,0,0,0,0,56};
    memcpy(frame + 40, outer, 8);
    frame[39] = 64;
    assert(probe(end + 8).wrapped && probe(end + 8).candidate);
    frame[39] = 0;
    assert(probe(end).zeroLength);
    memmove(frame + 26, frame + 48, 56);
    assert(probe(82).direct && !probe(82).candidate);
    frame[24] = 0;
    assert(!probe(82).direct);
    frame[24] = 128;
    for (unsigned i = 0; i < 65; ++i) end = append(26 + i * 72, 2);
    assert(probe(end - 72).maxCount == 64 && probe(end).limit && !probe(end).candidate);
    for (unsigned n = 0; n <= end; ++n) {
        auto s = probe(n);
        assert(s.single + s.multi + s.shortHeader + s.zeroLength + s.truncated +
               s.tail + s.limit == unsigned(n >= 26));
    }
}
