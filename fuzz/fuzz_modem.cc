// SPDX-License-Identifier: GPL-2.0-or-later
//
// libFuzzer target for the contents of the modem's messages: notifications of
// every command the core listens to, and answers to whatever it asks. Much of
// that comes from outside: SMS, cell broadcasts, USSD, network names, the
// proactive commands of a SIM card.
//
// Input: steps of (command, type, length, data). Requests of the core are
// answered with the data of the step, under their own command.
#include <cstddef>
#include <cstdint>
#include <sys/socket.h>
#include <unistd.h>

#include "core/attach.h"
#include "core/call.h"
#include "core/data.h"
#include "core/network.h"
#include "core/sat.h"
#include "core/sim.h"
#include "core/sms.h"
#include "core/ss.h"

extern "C" {
#include <samsung-ipc.h>
}

using namespace shannond;

namespace {

constexpr uint16_t kCommands[] = {
    IPC_SS_USSD, IPC_SS_INFO, IPC_SMS_SVC_CENTER_ADDR, IPC_SMS_SEND_MSG, IPC_SMS_MEM_STATUS,
    IPC_SMS_INCOMING_MSG, IPC_SMS_DEVICE_READY, IPC_SMS_CBS_MSG, IPC_SEC_SIM_ICCID, IPC_SEC_PIN_STATUS,
    IPC_SAT_REFRESH, IPC_SAT_PROACTIVE_CMD, IPC_SAT_ENVELOPE_CMD, IPC_SAT_CALL_CONTROL_RESULT,
    IPC_PWR_PHONE_STATE, IPC_PWR_PHONE_PWR_UP, IPC_NET_SERVING_NETWORK, IPC_NET_REGIST, IPC_NET_IDENTITY,
    IPC_MISC_ME_VERSION, IPC_MISC_ME_SN, IPC_MISC_ME_IMSI, IPC_GPRS_IP_CONFIGURATION, IPC_GPRS_CALL_STATUS,
    IPC_DISP_RSSI_INFO, IPC_CALL_STATUS, IPC_CALL_LIST, IPC_CALL_INCOMING};

struct Pair {
    int fd[2] = {-1, -1};
    Pair() { (void)!socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_NONBLOCK | SOCK_CLOEXEC, 0, fd); }
    ~Pair()
    {
        close(fd[0]);
        close(fd[1]);
    }
};

void send(int fd, const Message &m)
{
    const Bytes frame = encodeFmt(m);
    (void)!write(fd, frame.data(), frame.size());
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    Pair fmt, rfs;
    EventLoop loop;
    Modem modem{loop, fmt.fd[0], rfs.fd[0]};
    Sim sim{modem};
    Network network{modem};
    Data packets{modem, DataLinks::none()};
    Sms sms{modem};
    Calls calls{modem};
    Ss ss{modem};
    Sat sat{modem};
    int steps = 0;

    sat.clientRunning();
    while (size >= 4 && steps++ < 24) {
        Message m{};
        size_t n = data[2] | (data[3] & 7) << 8;
        const uint16_t command = kCommands[data[0] % std::size(kCommands)];
        const bool answers = data[1] & 1;

        data += 4;
        size -= 4;
        if (n > size)
            n = size;
        const Bytes content(data, data + n);
        data += n;
        size -= n;

        if (answers) {
            uint8_t buffer[4096];
            ssize_t got;
            while ((got = read(fmt.fd[1], buffer, sizeof(buffer))) > 0) {
                const auto request = decodeFmt({buffer, static_cast<size_t>(got)});
                if (!request)
                    continue;
                m.command = request->command;
                m.type = IPC_TYPE_RESP;
                m.aseq = request->mseq;
                m.data = content;
                send(fmt.fd[1], m);
            }
        } else {
            m.command = command;
            m.type = IPC_TYPE_INDI;
            m.data = content;
            send(fmt.fd[1], m);
        }
        for (int i = 0; i < 3; i++)
            loop.runOnce(std::chrono::milliseconds(0));
    }
    return 0;
}
