// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <AWDLDataFrame.hpp>

struct Discovery8265Stats {
    enum Destination : uint8_t { Other, Unicast, Multicast, Broadcast };
    struct Frame {
        Destination destination;
        unsigned mdns;
    };
    uint32_t txUnicast, txMulticast, txBroadcast, txMdns, txMulticastMdns;
    uint32_t multicastOK, multicastFailed, multicastNoStatus, multicastLastStatus;
    uint32_t rxUnicast, rxMulticast, rxBroadcast, rxMdns, rxMdnsHandedOff;
    uint32_t rxMdnsWrongChannel, rxMdnsWrongAddress, rxMdnsListenOnly;
    uint32_t rxMdnsUnknownPeer, rxMdnsNoBuffer;

    static Destination classify(const uint8_t *address) {
        if (!(address[0] & 1)) return Unicast;
        for (unsigned i = 0; i < 6; ++i)
            if (address[i] != 0xff) return Multicast;
        return Broadcast;
    }

    // Validated IPv6 view; only direct UDP with at least a DNS header.
    static bool mdns(const ItlAWDL::IPv6PayloadView &ip) {
        const auto *p = ip.bytes;
        return ip.length >= 60 && p[6] == 17 &&
            ((size_t(p[44]) << 8) | p[45]) == ip.length - 40 &&
            ((p[40] == 0x14 && p[41] == 0xe9) || (p[42] == 0x14 && p[43] == 0xe9));
    }

    static Frame inspect(const uint8_t *bytes, size_t length) {
        ItlAWDL::DataFrameView view;
        if (ItlAWDL::parseDataFrame(bytes, length, false, &view) != ItlAWDL::ParseResult::Valid)
            return {};
        return {classify(view.destination), mdns(view.ip)};
    }

    void submit(Frame frame) {
        if (frame.destination == Unicast) ++txUnicast;
        if (frame.destination == Broadcast) ++txBroadcast;
        if (frame.destination == Multicast) {
            ++txMulticast;
            txMulticastMdns += frame.mdns;
        }
        txMdns += frame.mdns;
    }

    // Only called for live slots reclaimed by the monitor queue's single response.
    void reclaim(Destination &tag, bool matched, bool ok, uint32_t status) {
        const auto destination = tag;
        tag = Other;
        if (destination != Multicast) return;
        if (!matched) { ++multicastNoStatus; return; }
        ++(ok ? multicastOK : multicastFailed);
        multicastLastStatus = status;
    }

    void receive(Frame frame) {
        if (frame.destination == Unicast) ++rxUnicast;
        if (frame.destination == Broadcast) ++rxBroadcast;
        if (frame.destination == Multicast) ++rxMulticast;
        rxMdns += frame.mdns;
    }
};
