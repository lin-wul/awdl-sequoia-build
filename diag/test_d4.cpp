// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include <cstring>
#include "Amsdu8265Stats.hpp"

int main() {
    using namespace ItlAWDL;
    uint8_t mpdu[4096] = {0x88, 8}, scratch[1600];
    mpdu[4] = 2;
    mpdu[10] = 4;
    memcpy(mpdu + 16, kIwmRxAwdlBssid, 6);
    mpdu[22] = 0xf0;
    mpdu[23] = 0xff;
    mpdu[24] = 0x83;
    uint8_t ip[1500] = {0x60};
    const unsigned lengths[] = {41, 42, 43, 1500};
    unsigned end = 26, last = 0;
    for (unsigned i = 0; i < 4; ++i) {
        last = end;
        auto *p = mpdu + last;
        memcpy(p, mpdu + 4, 12);
        ip[4] = (lengths[i] - 40) >> 8;
        ip[5] = lengths[i] - 40;
        ip[40] = i;
        size_t size = 0;
        assert(buildIPv6DataPayload(ip, lengths[i], 100 + i, p + 14, 1516, &size) == BuildResult::Ready);
        p[12] = size >> 8;
        p[13] = size;
        end += 14 + size;
        if (i != 3) end += amsduPad(14 + size);
    }
    Amsdu8265Stats s{};
    Amsdu8265Stats::Plan plan;
    s.observe(mpdu, end, &plan);
    assert(plan.count == 4 && plan.largest == 1516);
    unsigned calls = 0;
    auto submit = [&](const uint8_t *part, size_t length) {
        assert(calls < 4 && !memcmp(part, mpdu, 24) && part[24] == 3 && part[25] == 0);
        DataFrameView view;
        assert(parseDataFrame(part, length, true, &view) == ParseResult::Valid);
        assert(view.wifiSequence == 4095 && view.ip.sequence == 100 + calls);
        assert(view.ip.length == lengths[calls] && view.ip.bytes[40] == calls);
        for (size_t i = length - 4; i < length; ++i) assert(part[i] == 0);
        ++calls;
    };
    assert(!s.deliver(plan, mpdu, scratch, 1545, submit));
    assert(!calls && !s.split && s.failed == 1);
    assert(s.deliver(plan, mpdu, scratch, 1546, submit));
    assert(calls == 4 && s.handedOff == 4 && s.split == 1 && mpdu[24] == 0x83);

    // A bad final subframe must invalidate even the already parsed prefix.
    auto refused = [&](unsigned length) {
        s.observe(mpdu, length, &plan);
        assert(!plan.count && !s.deliver(plan, mpdu, scratch, sizeof(scratch), submit));
        assert(calls == 4);
    };
    refused(end - 1);
    mpdu[last + 6] ^= 2;
    refused(end);
    mpdu[last + 6] ^= 2;
    mpdu[last + 14] = 0;
    refused(end);
    mpdu[last + 14] = 0xaa;
    mpdu[1] |= 0x40;
    refused(end);
    mpdu[1] = 0;
    mpdu[24] = 3;
    refused(end);
}
