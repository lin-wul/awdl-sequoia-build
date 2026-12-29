from pathlib import Path
from shutil import copyfile
base = Path("itlwm/hal_iwm")
copyfile("../diag/Legacy8265Stats.hpp", base/"Legacy8265Stats.hpp")
copyfile("../diag/Amsdu8265Stats.hpp", base/"Amsdu8265Stats.hpp")
copyfile("../diag/Tx8265Stats.hpp", base/"Tx8265Stats.hpp")
copyfile("../diag/Discovery8265Stats.hpp", base/"Discovery8265Stats.hpp")
def replace(file, anchor, code):
    p = base/file
    src = p.read_bytes()
    assert src.count(anchor.encode()) == 1, anchor
    p.write_bytes(src.replace(anchor.encode(), code.encode()))
replace("ItlIwm.hpp", '#include "IwmAWDLRoc.hpp"', '''#include "IwmAWDLRoc.hpp"
#include "Legacy8265Stats.hpp"
#include "Amsdu8265Stats.hpp"
#include "Tx8265Stats.hpp"''')
replace("ItlIwm.hpp", "    bool awdlRxDiag = false;", """    bool awdlRxDiag = false;
    bool legacy8265 = false;
    Legacy8265Stats rx8265{};
    Amsdu8265Stats amsdu8265{};
    Tx8265Stats tx8265{};
    Discovery8265Stats discovery8265{};
    Discovery8265Stats::Destination monitor8265[IWM_TX_RING_COUNT]{};""")
case = "        case PCI_PRODUCT_INTEL_WL_8265_1:"
replace("mac80211.cpp",case,case+"""
#if defined(ITL_AWDL_NATIVE) && defined(AIRPORT_VTD)
            legacy8265 = true;
#endif""")
anchor="    const auto frame = inspectIwmRx(bytes, mbuf_len(m), channel, listen, sc->sc_awdl_addr);"
replace("rx.cpp", anchor, """    auto frame = inspectIwmRx(bytes, mbuf_len(m), channel, listen, sc->sc_awdl_addr);
    const bool diagDiscovery = !desc && legacy8265 && awdlRxDiag && !sc->sc_mqrx_supported;
    Amsdu8265Stats::Plan aggregate;
    if (frame.kind == IwmRxKind::Malformed && !desc && legacy8265 && !sc->sc_mqrx_supported &&
        mbuf_len(m) >= 26 && bytes[0] == 0x88 && (bytes[24] & 0x80)) {
        amsdu8265.observe(bytes, mbuf_len(m), &aggregate, diagDiscovery);
        if (aggregate.count) {
            // One MPDU for sequence tracking, ROC policy, peer admission and sync.
            frame.kind = IwmRxKind::Data;
            frame.length = mbuf_len(m);
        }
    }
    Discovery8265Stats::Frame observed{};
    if (diagDiscovery && (frame.kind == IwmRxKind::Data ||
                          frame.kind == IwmRxKind::WrongChannel ||
                          frame.kind == IwmRxKind::WrongAddress)) {
        observed = aggregate.count ?
            Discovery8265Stats::Frame{Discovery8265Stats::Unicast, aggregate.mdns} :
            Discovery8265Stats::inspect(bytes, mbuf_len(m));
        discovery8265.receive(observed);
    }""")
for reason, line in (("WrongChannel", "            ++rx.wrong_channel;"),
                     ("WrongAddress", "            ++rx.wrong_address;"),
                     ("UnknownPeer", "        ++rx.data_unknown_peer;")):
    indent = line[:len(line) - len(line.lstrip())]
    replace("rx.cpp", line, line + f"\n{indent}if (observed.mdns) discovery8265.rxMdns{reason} += observed.mdns;")
anchor = """            if (rocFrame && !rocData)
                return true; // A listen-only or exploratory visit receives actions only."""
replace("rx.cpp", anchor, """            if (rocFrame && !rocData) {
                if (observed.mdns) discovery8265.rxMdnsListenOnly += observed.mdns;
                return true;
            }""")
anchor="    const bool action = frame.kind == IwmRxKind::Action;"
replace("rx.cpp",anchor,anchor+"""
    // Already classified as AWDL data. Observe before peer checks and handoff.
    if (!action && !desc && legacy8265 && awdlRxDiag && !sc->sc_mqrx_supported)
        rx8265.observe(bytes, frame.length, nowNs);""")
anchor='    controller->setProperty("ITLAWDLCoexDataRx", rx.data, 32);'
replace("rx.cpp",anchor,anchor+"""
    if (legacy8265 && awdlRxDiag && !sc->sc_mqrx_supported) {
        controller->setProperty("ITLAWDLIwm8265Frames", rx8265.frames, 32);
        controller->setProperty("ITLAWDLIwm8265Skipped", rx8265.skipped, 32);
        controller->setProperty("ITLAWDLIwm8265Retries", rx8265.retries, 32);
        controller->setProperty("ITLAWDLIwm8265Duplicates", rx8265.duplicates, 32);
        controller->setProperty("ITLAWDLIwm8265RetryDuplicates", rx8265.retryDuplicates, 32);
        controller->setProperty("ITLAWDLIwm8265Jumps", rx8265.jumps, 32);
        controller->setProperty("ITLAWDLIwm8265Missing", rx8265.missing, 32);
        controller->setProperty("ITLAWDLIwm8265Recovered", rx8265.recovered, 32);
        controller->setProperty("ITLAWDLIwm8265Expired", rx8265.expired, 32);
        controller->setProperty("ITLAWDLIwm8265Pending", rx8265.pending, 32);
        controller->setProperty("ITLAWDLIwm8265Resets", rx8265.resets, 32);
        controller->setProperty("ITLAWDLIwm8265Evictions", rx8265.evictions, 32);
        controller->setProperty("ITLAWDLIwm8265LastSn", rx8265.lastSn, 32);
        controller->setProperty("ITLAWDLIwm8265LastTid", rx8265.lastTid, 32);
        controller->setProperty("ITLAWDLIwm8265Contiguous", rx8265.contiguous, 32);
        controller->setProperty("ITLAWDLIwm8265Ambiguous", rx8265.ambiguous, 32);
        controller->setProperty("ITLAWDLIwm8265Large", rx8265.large, 32);
        controller->setProperty("ITLAWDLIwm8265MalTotal", rx8265.malTotal, 32);
        controller->setProperty("ITLAWDLIwm8265MalIneligible", rx8265.malIneligible, 32);
        controller->setProperty("ITLAWDLIwm8265MalNoStream", rx8265.malNoStream, 32);
        controller->setProperty("ITLAWDLIwm8265MalOutside", rx8265.malOutside, 32);
        controller->setProperty("ITLAWDLIwm8265MalRepeat", rx8265.malRepeat, 32);
        controller->setProperty("ITLAWDLIwm8265MalAlreadyValid", rx8265.malAlreadyValid, 32);
        controller->setProperty("ITLAWDLIwm8265MalQueued", rx8265.malQueued, 32);
        controller->setProperty("ITLAWDLIwm8265MalSuperseded", rx8265.malSuperseded, 32);
        controller->setProperty("ITLAWDLIwm8265MalDiscarded", rx8265.malDiscarded, 32);
        controller->setProperty("ITLAWDLIwm8265MalMatched", rx8265.malMatched, 32);
        controller->setProperty("ITLAWDLIwm8265MalBefore", rx8265.malBefore, 32);
        controller->setProperty("ITLAWDLIwm8265MalAfter", rx8265.malAfter, 32);
        controller->setProperty("ITLAWDLIwm8265MalPending", rx8265.malPending, 32);
        controller->setProperty("ITLAWDLIwm8265MalRecovered", rx8265.malRecovered, 32);
        controller->setProperty("ITLAWDLIwm8265MalExpired", rx8265.malExpired, 32);
        controller->setProperty("ITLAWDLIwm8265MalLastSn", rx8265.malLastSn, 32);
        controller->setProperty("ITLAWDLIwm8265MalLastTid", rx8265.malLastTid, 32);
        controller->setProperty("ITLAWDLIwm8265BadShortHeader", rx8265.bad[Legacy8265Stats::BadShortHeader], 32);
        controller->setProperty("ITLAWDLIwm8265GapShortHeader", rx8265.byGap[Legacy8265Stats::BadShortHeader], 32);
        controller->setProperty("ITLAWDLIwm8265BadAction", rx8265.bad[Legacy8265Stats::BadAction], 32);
        controller->setProperty("ITLAWDLIwm8265GapAction", rx8265.byGap[Legacy8265Stats::BadAction], 32);
        controller->setProperty("ITLAWDLIwm8265BadOtherType", rx8265.bad[Legacy8265Stats::BadOtherType], 32);
        controller->setProperty("ITLAWDLIwm8265GapOtherType", rx8265.byGap[Legacy8265Stats::BadOtherType], 32);
        controller->setProperty("ITLAWDLIwm8265BadFragment", rx8265.bad[Legacy8265Stats::BadFragment], 32);
        controller->setProperty("ITLAWDLIwm8265GapFragment", rx8265.byGap[Legacy8265Stats::BadFragment], 32);
        controller->setProperty("ITLAWDLIwm8265BadProtected", rx8265.bad[Legacy8265Stats::BadProtected], 32);
        controller->setProperty("ITLAWDLIwm8265GapProtected", rx8265.byGap[Legacy8265Stats::BadProtected], 32);
        controller->setProperty("ITLAWDLIwm8265BadOrdered", rx8265.bad[Legacy8265Stats::BadOrdered], 32);
        controller->setProperty("ITLAWDLIwm8265GapOrdered", rx8265.byGap[Legacy8265Stats::BadOrdered], 32);
        controller->setProperty("ITLAWDLIwm8265BadAmsdu", rx8265.bad[Legacy8265Stats::BadAmsdu], 32);
        controller->setProperty("ITLAWDLIwm8265GapAmsdu", rx8265.byGap[Legacy8265Stats::BadAmsdu], 32);
        controller->setProperty("ITLAWDLIwm8265BadShortPayload", rx8265.bad[Legacy8265Stats::BadShortPayload], 32);
        controller->setProperty("ITLAWDLIwm8265GapShortPayload", rx8265.byGap[Legacy8265Stats::BadShortPayload], 32);
        controller->setProperty("ITLAWDLIwm8265BadOuterLength", rx8265.bad[Legacy8265Stats::BadOuterLength], 32);
        controller->setProperty("ITLAWDLIwm8265GapOuterLength", rx8265.byGap[Legacy8265Stats::BadOuterLength], 32);
        controller->setProperty("ITLAWDLIwm8265BadOuterPadCandidate", rx8265.bad[Legacy8265Stats::BadOuterPadCandidate], 32);
        controller->setProperty("ITLAWDLIwm8265GapOuterPadCandidate", rx8265.byGap[Legacy8265Stats::BadOuterPadCandidate], 32);
        controller->setProperty("ITLAWDLIwm8265BadLlc", rx8265.bad[Legacy8265Stats::BadLlc], 32);
        controller->setProperty("ITLAWDLIwm8265GapLlc", rx8265.byGap[Legacy8265Stats::BadLlc], 32);
        controller->setProperty("ITLAWDLIwm8265BadAwdlHeader", rx8265.bad[Legacy8265Stats::BadAwdlHeader], 32);
        controller->setProperty("ITLAWDLIwm8265GapAwdlHeader", rx8265.byGap[Legacy8265Stats::BadAwdlHeader], 32);
        controller->setProperty("ITLAWDLIwm8265BadIpShort", rx8265.bad[Legacy8265Stats::BadIpShort], 32);
        controller->setProperty("ITLAWDLIwm8265GapIpShort", rx8265.byGap[Legacy8265Stats::BadIpShort], 32);
        controller->setProperty("ITLAWDLIwm8265BadIpOversize", rx8265.bad[Legacy8265Stats::BadIpOversize], 32);
        controller->setProperty("ITLAWDLIwm8265GapIpOversize", rx8265.byGap[Legacy8265Stats::BadIpOversize], 32);
        controller->setProperty("ITLAWDLIwm8265BadIpVersion", rx8265.bad[Legacy8265Stats::BadIpVersion], 32);
        controller->setProperty("ITLAWDLIwm8265GapIpVersion", rx8265.byGap[Legacy8265Stats::BadIpVersion], 32);
        controller->setProperty("ITLAWDLIwm8265BadIpTruncated", rx8265.bad[Legacy8265Stats::BadIpTruncated], 32);
        controller->setProperty("ITLAWDLIwm8265GapIpTruncated", rx8265.byGap[Legacy8265Stats::BadIpTruncated], 32);
        controller->setProperty("ITLAWDLIwm8265BadIpExtra", rx8265.bad[Legacy8265Stats::BadIpExtra], 32);
        controller->setProperty("ITLAWDLIwm8265GapIpExtra", rx8265.byGap[Legacy8265Stats::BadIpExtra], 32);
        controller->setProperty("ITLAWDLIwm8265BadIpPadCandidate", rx8265.bad[Legacy8265Stats::BadIpPadCandidate], 32);
        controller->setProperty("ITLAWDLIwm8265GapIpPadCandidate", rx8265.byGap[Legacy8265Stats::BadIpPadCandidate], 32);
        controller->setProperty("ITLAWDLIwm8265BadUnclassified", rx8265.bad[Legacy8265Stats::BadUnclassified], 32);
        controller->setProperty("ITLAWDLIwm8265GapUnclassified", rx8265.byGap[Legacy8265Stats::BadUnclassified], 32);
""" + "".join(
    f'        controller->setProperty("ITLAWDLIwm8265Amsdu{name}", amsdu8265.{name[0].lower()+name[1:]}, 32);\n'
    for name in ("Single", "Multi", "Subframes", "MaxCount", "ShortHeader", "ZeroLength",
                 "Truncated", "Tail", "Limit", "AddressMismatch", "BadPayload", "Plain",
                 "Wrapped", "Candidate", "Direct", "Split", "HandedOff", "Failed")
) + "    }")
anchor="        case IwmRxKind::Malformed:\n            ++rx.malformed;"
replace("rx.cpp",anchor,anchor+"""
            if (!desc && legacy8265 && awdlRxDiag && !sc->sc_mqrx_supported) {
                uint64_t diag8265Uptime = 0, diag8265Ns = 0;
                clock_get_uptime(&diag8265Uptime);
                absolutetime_to_nanoseconds(diag8265Uptime, &diag8265Ns);
                rx8265.reject(bytes, mbuf_len(m), diag8265Ns);
            }""")
anchor="""        !copyIwmRxForNative(bytes, frame.length, static_cast<uint8_t *>(mbuf_data(copy)),
                           mbuf_trailingspace(copy))) {
        ++rx.no_buffer;"""
replace("rx.cpp", anchor, """        (!aggregate.count && !copyIwmRxForNative(bytes, frame.length,
            static_cast<uint8_t *>(mbuf_data(copy)), mbuf_trailingspace(copy)))) {
        if (aggregate.count) ++amsdu8265.failed;
        if (observed.mdns) discovery8265.rxMdnsNoBuffer += observed.mdns;
        ++rx.no_buffer;""")
anchor="    const size_t nativeLength = frame.length + kIwmRxFcsBytes;"
replace("rx.cpp", anchor, """    if (aggregate.count) {
        if (!amsdu8265.deliver(aggregate, bytes, static_cast<uint8_t *>(mbuf_data(copy)),
                mbuf_trailingspace(copy), [&](const uint8_t *part, size_t partLength) {
                    itlAWDLObserveData(getController(), part, partLength);
                    ++rx.data_handed_off;
                })) {
            if (observed.mdns) discovery8265.rxMdnsNoBuffer += observed.mdns;
            ++rx.no_buffer;
        } else if (observed.mdns) {
            discovery8265.rxMdnsHandedOff += observed.mdns;
        }
        mbuf_freem(copy);
        return true;
    }

""" + anchor)
anchor = "        itlAWDLObserveData(getController(), static_cast<const uint8_t *>(mbuf_data(copy)), nativeLength);"
replace("rx.cpp", anchor, anchor + """
        if (observed.mdns) discovery8265.rxMdnsHandedOff += observed.mdns;""")

anchor = "    memcpy(((uint8_t *)tx) + sizeof(*tx), wh, hdrlen);"
replace("mac80211.cpp", anchor, """#if defined(ITL_AWDL_NATIVE) && defined(AIRPORT_VTD)
    // Inspect before mbuf_adj; count only after mapping succeeds.
    const bool diagDiscovery = awdl && !rocLifetime && legacy8265 && awdlRxDiag && !sc->sc_mqrx_supported;
    const auto observed = diagDiscovery && type == IEEE80211_FC0_TYPE_DATA ?
        Discovery8265Stats::inspect(static_cast<const uint8_t *>(mbuf_data(m)), mbuf_len(m)) :
        Discovery8265Stats::Frame{};
#endif
""" + anchor)
anchor = "    iwm_update_sched(sc, ring->qid, ring->cur, tx->sta_id, le16toh(tx->len));"
replace("mac80211.cpp", anchor, anchor + """
#if defined(ITL_AWDL_NATIVE) && defined(AIRPORT_VTD)
    if (diagDiscovery) {
        discovery8265.submit(observed);
        // Overwrite on every reuse, including actions and fallback unicast.
        if (qid == kIwmAwdlTxQueue) monitor8265[ring->cur] = observed.destination;
    }
    if (diagDiscovery && type == IEEE80211_FC0_TYPE_DATA && (flags & IWM_TX_CMD_FLG_ACK))
        tx8265.enqueue(awdlAgg, ring->queued + 1, flags & IWM_TX_CMD_FLG_STA_RATE,
                       flags & IWM_TX_CMD_FLG_AGG_START);
#endif""")
anchor = """        if (slot != index) {
            // The scheduler reclaimed this entry without its own status."""
replace("mac80211.cpp", anchor, """        if (qid == kIwmAwdlTxQueue && legacy8265 && awdlRxDiag && !sc->sc_mqrx_supported)
            discovery8265.reclaim(monitor8265[slot], slot == index && ieee80211_is_data(entry.fc), ok, status);
""" + anchor)
anchor = """    if (qid == awdlAggQueue && awdlBaStaApplied &&
        awdlTx.generation == sc->sc_generation) {"""
replace("mac80211.cpp", anchor, anchor + """
        if (legacy8265 && awdlRxDiag && !sc->sc_mqrx_supported) {
            const uint32_t reportedRate = le32toh(tx_resp->initial_rate);
            tx8265.response(tx_resp->frame_count, reportedRate, tx_resp->failure_frame,
                tx_resp->failure_rts, le16toh(tx_resp->wireless_media_time),
                reportedRate & RATE_MCS_HT_MSK, reportedRate & RATE_MCS_VHT_MSK);
        }""")
anchor = """    if (iwm_aw_sync_wait(now, &holdUS, !dataActive))
        return 0;"""
replace("mac80211.cpp", anchor, """    const bool diagTx = legacy8265 && awdlRxDiag && !sc->sc_mqrx_supported;
    const bool held = iwm_aw_sync_wait(now, &holdUS, !dataActive);
    if (diagTx) tx8265.tick(now, dataActive, held);
    if (held)
        return 0;
    const uint32_t previousData = awdlTx.data;""")
anchor = """        const auto built = itlAWDLBuildTransmit(getController(), &packet);
        if (built != kIOReturnSuccess || !packet) {"""
replace("mac80211.cpp", anchor, anchor + """
            if (diagTx && dataActive) {
                if (built == kIOReturnNotFound) {
                    if (!sent) ++tx8265.noPacket;
                } else {
                    ++tx8265.buildErrors;
                }
            }""")
anchor = """    (void)itlAWDLServiceTransmit(getController());
    return 0;
}

void ItlIwm::
iwm_awdl_tx_publish()"""
replace("mac80211.cpp", anchor, """    if (diagTx && dataActive)
        tx8265.batch(awdlTx.data - previousData, queuedTotal() >= kIwmAwdlTxWindow);
""" + anchor)
anchor = '    root->setProperty("ITLAWDLIwmTxAggRuns", awdlTx.aggRuns, 32);'
fields = ("PeerSubmitted Fallback StaRate AggStart DepthMax DepthAtLeast8 "
          "Singles Multis MultiFrames MediaUS NoAck Retried RtsFailures "
          "LastRate Ht Vht Legacy UnknownRate ActiveTicks Deferred Full NoPacket "
          "BuildErrors Productive Batched Submitted TickIntervals TickUS DeferredUS").split()
replace("mac80211.cpp", anchor, anchor + """
    if (legacy8265 && awdlRxDiag && !com.sc_mqrx_supported) {
""" + "".join(
    f'        root->setProperty("ITLAWDLIwm8265Tx{name}", tx8265.{name[0].lower()+name[1:]}, 32);\n'
    for name in fields
) + "    }")

anchor = '    controller->setProperty("ITLAWDLIwmAwSyncEnabled", awdlAwSyncEnabled);'
fields = ("TxUnicast TxMulticast TxBroadcast TxMdns TxMulticastMdns "
          "MulticastOK MulticastFailed MulticastNoStatus MulticastLastStatus "
          "RxUnicast RxMulticast RxBroadcast RxMdns RxMdnsHandedOff RxMdnsWrongChannel "
          "RxMdnsWrongAddress RxMdnsListenOnly RxMdnsUnknownPeer RxMdnsNoBuffer").split()
replace("ItlIwm.cpp", anchor, anchor + """
    if (legacy8265 && awdlRxDiag && !com.sc_mqrx_supported) {
""" + "".join(
    f'        controller->setProperty("ITLAWDLIwm8265D9{name}", discovery8265.{name[0].lower()+name[1:]}, 32);\n'
    for name in fields
) + """        const uint64_t sample = iwm_awdl_now_us();
        const auto &schedule = awdlAwSyncSched;
        const bool usable = awdlAwSyncEnabled && schedule.timingUsable(sample, false);
        controller->setProperty("ITLAWDLIwm8265D9ListenChannel", iwm_awdl_rx_channel(), 32);
        controller->setProperty("ITLAWDLIwm8265D9ScheduleUsable", usable);
        controller->setProperty("ITLAWDLIwm8265D9PeerChannel", usable ? schedule.channelAt(sample) : 0, 32);
        controller->setProperty("ITLAWDLIwm8265D9InAwStart", usable && schedule.inPresentAwStart(sample, kAwSyncWindowUS));
        controller->setProperty("ITLAWDLIwm8265D9NextAwUS", usable ? schedule.usUntilPresentAw(sample, false) : 0, 64);
        controller->setProperty("ITLAWDLIwm8265D9SampleUS", sample, 64);
    }""")
