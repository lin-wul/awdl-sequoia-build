from pathlib import Path
from shutil import copyfile
base = Path("itlwm/hal_iwm")
copyfile("../diag/Legacy8265Stats.hpp", base/"Legacy8265Stats.hpp")
def replace(file, anchor, code):
    p = base/file
    src = p.read_bytes()
    assert src.count(anchor.encode()) == 1, anchor
    p.write_bytes(src.replace(anchor.encode(), code.encode()))
replace("ItlIwm.hpp", '#include "IwmAWDLRoc.hpp"', '''#include "IwmAWDLRoc.hpp"
#include "Legacy8265Stats.hpp"''')
replace("ItlIwm.hpp", "    bool awdlRxDiag = false;", """    bool awdlRxDiag = false;
    bool legacy8265 = false;
    Legacy8265Stats rx8265{};""")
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
    }""")
