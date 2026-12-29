// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <stdint.h>

// D6: cumulative counters, sampled on the existing gated TX path.
struct Tx8265Stats {
    uint32_t peerSubmitted, fallback, staRate, aggStart, depthMax, depthAtLeast8;
    uint32_t singles, multis, multiFrames, mediaUS, noAck, retried, rtsFailures;
    uint32_t lastRate, ht, vht, legacy, unknownRate;
    uint32_t activeTicks, deferred, full, noPacket, buildErrors, productive, batched, submitted;
    uint32_t tickIntervals, tickUS, deferredUS;
    uint64_t previousUS;
    bool previousDeferred;

    void enqueue(bool peer, unsigned depth, bool table, bool start) {
        if (!peer) { ++fallback; return; }
        ++peerSubmitted;
        if (table) ++staRate;
        if (start) ++aggStart;
        if (depth > depthMax) depthMax = depth;
        if (depth >= 8) ++depthAtLeast8;
    }

    // Firmware reports one rate and one airtime per response, not per MPDU.
    void response(unsigned count, uint32_t rate, unsigned failures, unsigned rts,
                  unsigned airtime, bool isHt, bool isVht) {
        if (!count) return;
        lastRate = rate;
        mediaUS += airtime;
        if (!rate) ++unknownRate;
        else if (isVht) ++vht;
        else if (isHt) ++ht;
        else ++legacy;
        if (count > 1) {
            ++multis;
            multiFrames += count;
            return;
        }
        ++singles;
        noAck += failures;
        if (failures) ++retried;
        rtsFailures += rts;
    }

    // Measure time until the next active tick, not the scheduler's suggested wait.
    void tick(uint64_t now, bool active, bool held) {
        if (!active) { previousUS = 0; return; }
        ++activeTicks;
        if (held) ++deferred;
        if (previousUS && now > previousUS && now - previousUS < 1000000) {
            const auto elapsed = uint32_t(now - previousUS);
            ++tickIntervals;
            tickUS += elapsed;
            if (previousDeferred) deferredUS += elapsed;
        }
        previousUS = now;
        previousDeferred = held;
    }

    void batch(unsigned count, bool atLimit) {
        if (atLimit) ++full;
        if (count) ++productive;
        if (count > 1) ++batched;
        submitted += count;
    }
};
