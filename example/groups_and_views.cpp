// SPDX-License-Identifier: Apache-2.0
// Bit field groups: a set of fields repeated at a constant bit distance in a register (a group
// array, e.g. per mailbox), and several layouts (views) of one register, each with its own fields
// and access rights.
// On an Arm target the registers are at their addresses, elsewhere (e.g. on a PC) the example runs
// on simulated registers in RAM.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <bitfilled.hpp>

// the status bits of one CAN transmit mailbox, at the positions of mailbox 0
template <typename bf_ops>
struct tx_mailbox_status
{
    BF_GROUP(tx_mailbox_status);
    BF_MMREGBITS_ACT(bool, rw, clear, 0, 0) RQCP; // request completed, write 1 to clear
    BF_MMREGBITS(bool, r, 1) TXOK;
    BF_MMREGBITS(bool, rw, 7) ABRQ; // abort request
};

struct can
{
    // the write-1-to-clear bits of all mailboxes are in the register's write-action mask
    struct tsr : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0001'0101, 0)
    {
        BF_COPY_SUPERCLASS(tsr)
        BF_MMREGGROUPS(tx_mailbox_status, rw, 3, 8) MB; // 3 mailboxes, 8 bits apart
    } TSR;
};

// a timer channel's mode register is laid out differently in output and in input mode
template <typename bf_ops>
struct ccmr1_output
{
    BF_GROUP(ccmr1_output);
    BF_MMREGBITS(std::uint8_t, rw, 0, 1) CC1S;
    BF_MMREGBITS(bool, rw, 3) OC1PE;
    BF_MMREGBITS(std::uint8_t, rw, 4, 6) OC1M;
};
template <typename bf_ops>
struct ccmr1_input
{
    BF_GROUP(ccmr1_input);
    BF_MMREGBITS(std::uint8_t, rw, 0, 1) CC1S;
    BF_MMREGBITS(std::uint8_t, rw, 2, 3) IC1PSC;
    BF_MMREGBITS(std::uint8_t, rw, 4, 7) IC1F;
};

struct timer
{
    struct ccmr1 : BF_MMREG(std::uint32_t, rw)
    {
        BF_COPY_SUPERCLASS(ccmr1)
        BF_MMREGVIEW(ccmr1_output, rw) Output;
        BF_MMREGVIEW(ccmr1_input, rw) Input;
    } CCMR1;
};

#ifdef __arm__
// NOLINTBEGIN(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
inline auto& CAN1 = *reinterpret_cast<volatile can*>(0x4000'6408);
inline auto& TIM2 = *reinterpret_cast<volatile timer*>(0x4000'0018);
// NOLINTEND(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
#else
inline volatile can simulated_can{};
inline auto& CAN1 = simulated_can;
inline volatile timer simulated_timer{};
inline auto& TIM2 = simulated_timer;
#endif

// aborts the transmission of a mailbox, given by a run-time index
void abort_transmission(std::size_t mailbox)
{
    CAN1.TSR.MB[mailbox].ABRQ = true;
}

// returns whether the mailbox's transmission completed successfully, and acknowledges it
bool transmission_done(std::size_t mailbox)
{
    auto mb = CAN1.TSR.MB[mailbox]; // names the element for several accesses
    const bool ok = mb.TXOK;
    mb.RQCP.clear();
    return ok;
}

void capture_input()
{
    TIM2.CCMR1.Input.CC1S = 1;
    TIM2.CCMR1.Input.IC1F = 3;
}

int main()
{
    abort_transmission(2);
    std::printf("TSR after aborting mailbox 2: 0x%08x\n", static_cast<unsigned>(CAN1.TSR));

    CAN1.TSR = 0x0000'0303; // mailboxes 0 and 1 completed with success
    const bool ok = transmission_done(1);
    std::printf("mailbox 1: %s, TSR written: 0x%08x\n", ok ? "ok" : "failed",
                static_cast<unsigned>(CAN1.TSR));

    capture_input();
    std::printf("CCMR1: 0x%02x, output mode: %u\n", static_cast<unsigned>(TIM2.CCMR1),
                unsigned{TIM2.CCMR1.Output.OC1M});
    return 0;
}
