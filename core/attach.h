// SPDX-License-Identifier: GPL-2.0-or-later
//
// Starting while the modem already runs.
#pragma once

#include <chrono>

#include "core/data.h"
#include "core/loop.h"
#include "core/network.h"
#include "core/sim.h"
#include "core/sms.h"

namespace shannond {

// The modem keeps running when its client goes away, and tells only the
// client that started it that its stack is up, which card it has and that
// SMS is ready. If none of that came after `wait`, ask the modem whether it
// runs; if it does, take it over: radio off, the card's state asked for,
// old data interfaces removed. The modules must outlive the loop.
void adoptRunningModem(EventLoop &loop, Network &network, Sim &sim, Sms &sms, Data &data,
                       std::chrono::milliseconds wait = std::chrono::seconds(3));

// Sets the APN of the default bearer and makes sure that the modem uses it. A
// registered modem attaches again by itself when the APN is a new one. When it
// is the one it has already (a client that starts after a crash sets it), it
// stays registered, but refuses every data context until the next attach
// (cause 0xff): then the radio is switched off and on.
void setAttachProfile(EventLoop &loop, Network &network, Data &data, const DataProfile &profile,
                      std::function<void(bool)> done = {},
                      std::chrono::milliseconds wait = std::chrono::seconds(1));

}  // namespace shannond
