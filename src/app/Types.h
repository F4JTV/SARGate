// SPDX-License-Identifier: GPL-3.0-or-later
// Values passed between the audio thread, the decoder and the APRS gateway.
#pragma once

#include "../core/Demod406.h"
#include "../core/Message406.h"

#include <QDateTime>
#include <QMetaType>

namespace sargate {

// A frame as it leaves the demodulator (audio thread -> GUI thread).
struct FrameEvent {
    core::DecodedFrame frame;
    QDateTime utc;
};

// A decoded and interpreted frame (decoder -> gateway).
struct BeaconEvent {
    core::DecodedFrame frame;
    core::Beacon406 beacon;
    QDateTime utc;
    // False for a frame that needed BCH corrections and whose exact message
    // has not been received before: it is shown but not relayed yet.
    bool confirmed = true;
};

enum class RelayState {
    None = 0,     // not processed
    Sent = 1,     // relayed (or up to date, reminder pending)
    Held = 2,     // waiting for confirmation
    Filtered = 3, // never relayed (self-test, ship security, no position)
    Off = 4,      // no APRS output enabled
    Error = 5     // configuration problem (callsign, path)
};

struct RelayResult {
    RelayState state = RelayState::None;
    QString text;
    QString objectName;
};

} // namespace sargate

Q_DECLARE_METATYPE(sargate::FrameEvent)
