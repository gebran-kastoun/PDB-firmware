// Formats a Snapshot as CSV, for logging.
#pragma once
#include "pdb/telemetry.hpp"
#include "pdb/text_builder.hpp"

namespace pdb {

using CsvLine = TextBuilder<384>;

inline CsvLine csvHeader() {
    CsvLine line;
    line.add("uptime_ms,on_mask,good_mask,logic_good,warn_mask");
    for (const Monitor& m : kMonitors) line.add(',').add(m.name).add("_mV,").add(m.name).add("_mA");
    line.add("\r\n");
    return line;
}

inline CsvLine csvRow(const Snapshot& s) {
    CsvLine line;
    line.addInt(s.uptimeMs).add(',').addInt(s.channelOnMask).add(',').addInt(s.channelGoodMask);
    line.add(',').add(s.logicGood ? '1' : '0').add(',').addInt(s.warningMask);
    for (const MonitorReading& m : s.monitors) {
        if (m.valid) {
            line.add(',').addInt(m.milliVolt).add(',').addInt(m.milliAmp);
        } else {
            line.add(",,");
        }
    }
    line.add("\r\n");
    return line;
}

}  // namespace pdb
