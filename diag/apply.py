from pathlib import Path
from shutil import copyfile
base = Path("itlwm/hal_iwm")
copyfile("../diag/Legacy8265Stats.hpp", base/"Legacy8265Stats.hpp")
copyfile("../diag/AmsduDiag.hpp", base/"AmsduDiag.hpp")
def replace(file, anchor, code):
    p = base/file
    src = p.read_bytes()
    assert src.count(anchor.encode()) == 1, anchor
    p.write_bytes(src.replace(anchor.encode(), code.encode()))
replace("ItlIwm.hpp", '#include "IwmAWDLRoc.hpp"', '''#include "IwmAWDLRoc.hpp"
#include "Legacy8265Stats.hpp"
#include "AmsduDiag.hpp"''')
replace("ItlIwm.hpp", "    bool awdlRxDiag = false;", """    bool awdlRxDiag = false;
    bool legacy8265 = false;
    Legacy8265Stats rx8265{};
    ItlAWDL::AmsduDiag amsdu8265{};""")
case = "        case PCI_PRODUCT_INTEL_WL_8265_1:"
replace("mac80211.cpp",case,case+"""
#if defined(ITL_AWDL_NATIVE) && defined(AIRPORT_VTD)
            legacy8265 = true;
#endif""")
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
        controller->setProperty("ITLAWDLIwm8265Amsdutotal", amsdu8265.total, 32);
        controller->setProperty("ITLAWDLIwm8265Amsdusingle", amsdu8265.single, 32);
        controller->setProperty("ITLAWDLIwm8265Amsduaggregate", amsdu8265.aggregate, 32);
        controller->setProperty("ITLAWDLIwm8265Amsduambiguous", amsdu8265.ambiguous, 32);
        controller->setProperty("ITLAWDLIwm8265Amsduinvalid", amsdu8265.invalid, 32);
        controller->setProperty("ITLAWDLIwm8265Amsdusubframes", amsdu8265.subframes, 32);
        controller->setProperty("ITLAWDLIwm8265AmsduaddressMismatch", amsdu8265.addressMismatch, 32);
        controller->setProperty("ITLAWDLIwm8265AmsduoneSubframe", amsdu8265.oneSubframe, 32);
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
    }""")
anchor="        case IwmRxKind::Malformed:\n            ++rx.malformed;"
replace("rx.cpp",anchor,anchor+"""
            if (!desc && legacy8265 && awdlRxDiag && !sc->sc_mqrx_supported) {
                uint64_t diag8265Uptime = 0, diag8265Ns = 0;
                clock_get_uptime(&diag8265Uptime);
                absolutetime_to_nanoseconds(diag8265Uptime, &diag8265Ns);
                rx8265.reject(bytes, mbuf_len(m), diag8265Ns);
                amsdu8265.observe(bytes, mbuf_len(m));
            }""")
