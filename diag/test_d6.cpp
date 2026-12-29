// SPDX-License-Identifier: GPL-2.0-or-later
#include <cassert>
#include "Tx8265Stats.hpp"

int main() {
    Tx8265Stats s{};
    s.enqueue(false, 20, false, false);
    s.enqueue(true, 7, false, true);
    s.enqueue(true, 8, true, false);
    assert(s.fallback == 1 && s.peerSubmitted == 2 && s.depthMax == 8);
    assert(s.depthAtLeast8 == 1 && s.aggStart == 1 && s.staRate == 1);
    assert(!s.multis && !s.singles);

    s.response(1, 0x4107, 3, 1, 400, true, false);
    s.response(1, 0x4009, 0, 0, 100, false, false);
    // Per-frame failure fields are not defined for an aggregate response.
    s.response(8, 0x0400f019, 255, 255, 700, false, true);
    assert(s.singles == 2 && s.multis == 1 && s.multiFrames == 8);
    assert(s.mediaUS == 1200 && s.noAck == 3 && s.retried == 1 && s.rtsFailures == 1);
    assert(s.ht == 1 && s.legacy == 1 && s.vht == 1 && s.lastRate == 0x0400f019);

    s.tick(100, true, true);
    s.tick(2300, true, false);
    s.batch(3, false);
    s.tick(4400, true, false);
    s.batch(0, true);
    s.tick(6500, false, true);
    s.tick(9000, true, false);
    s.batch(1, false);
    assert(s.activeTicks == 4 && s.deferred == 1 && s.tickIntervals == 2);
    assert(s.tickUS == 4300 && s.deferredUS == 2200);
    assert(s.productive == 2 && s.batched == 1 && s.submitted == 4 && s.full == 1);
}
