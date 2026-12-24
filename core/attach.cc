// SPDX-License-Identifier: GPL-2.0-or-later
#include "core/attach.h"

#include <algorithm>

namespace shannond {

void adoptRunningModem(EventLoop &loop, Network &network, Sim &sim, Sms &sms, Data &data,
                       std::chrono::milliseconds wait)
{
    loop.after(wait, [&network, &sim, &sms, &data] {
        if (network.modemReady())
            return;
        network.probeRunning([&sim, &sms, &data](bool running) {
            if (!running)
                return;
            data.reset();
            sim.query();
            sms.adopt();
        });
    });
}

void setAttachProfile(EventLoop &loop, Network &network, Data &data, const DataProfile &profile,
                      std::function<void(bool)> done, std::chrono::milliseconds wait)
{
    // Android repeats it, also after the radio was off
    if (data.attachProfile() && *data.attachProfile() == profile) {
        if (done)
            done(true);
        return;
    }

    data.setAttachProfile(profile, [&loop, &network, &data, done, wait](bool ok) {
        if (done)
            done(ok);
        const auto stuck = [&network, &data] {
            return network.radioOn() && registered(network.data().state) &&
                   network.data().tech == AccessTech::Lte &&
                   std::none_of(data.calls().begin(), data.calls().end(),
                                [](const auto &c) { return c.second.active; });
        };
        if (!ok || !stuck())
            return;
        loop.after(wait, [&network, stuck, before = network.registrations()] {
            if (network.registrations() != before || !stuck())
                return;
            network.setRadioPower(false, [&network](bool) { network.setRadioPower(true); });
        });
    });
}

}  // namespace shannond
