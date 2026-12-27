// QEMU tests of the bit field operations on memory-mapped registers, on an emulated Cortex-M4
// (mps2-an386), which shows what the host tests can't: the bus accesses, the side effects of real
// registers, and bit-band.
//
// The registers under test are those of the CMSDK APB UART (QEMU hw/char/cmsdk-apb-uart.c):
// - DATA: reading pops the received byte (clears STATE.RXFULL), writing transmits a byte
// - STATE: TXFULL (bit 0) and RXFULL (bit 1) read-only,
//   TXO (bit 2) and RXO (bit 3) write-1-to-clear
// - CTRL: ordinary read-write enables
// - INTSTATUS: TX, RX, TXO, RXO (bits 0 to 3), all write-1-to-clear
//
// Each case runs its operation under test between two writes to the FPGAIO LED0 register: the case
// number before, 0 after. check_trace.py splits QEMU's trace of the memory-mapped I/O accesses at
// these writes, and compares each case's accesses with the expected ones. The firmware itself
// checks the register state after each case (self-check), prints the failures through semihosting,
// and exits with a non-zero status on failure.
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include "bitfilled.hpp"

namespace
{
using bitfilled::access;

constexpr std::uintptr_t UART0 = 0x4000'4000; // RX and TX, connected to the first -serial backend
constexpr std::uintptr_t UART1 = 0x4000'5000; // TX disabled, for the TX overrun (no backend)
constexpr std::uintptr_t DATA = 0x0;
constexpr std::uintptr_t STATE = 0x4;
constexpr std::uintptr_t CTRL = 0x8;
constexpr std::uintptr_t INTSTATUS = 0xC;
constexpr std::uintptr_t BAUDDIV = 0x10;
constexpr std::uintptr_t FPGAIO_LED0 = 0x4002'8000;

constexpr std::uint32_t TX = 1U << 0; // INTSTATUS.TX, STATE.TXFULL, CTRL.TX_EN
constexpr std::uint32_t RX = 1U << 1; // INTSTATUS.RX, STATE.RXFULL, CTRL.RX_EN
constexpr std::uint32_t TXO = 1U << 2;
constexpr std::uint32_t TX_INTEN = 1U << 2;
constexpr std::uint32_t RX_INTEN = 1U << 3;
constexpr std::uint32_t CTRL_RUN = TX | RX | TX_INTEN | RX_INTEN; // UART0's CTRL between cases

template <typename T>
volatile T& reg(std::uintptr_t address)
{
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast,performance-no-int-to-ptr)
    return *reinterpret_cast<volatile T*>(address);
}
volatile std::uint32_t& raw(std::uintptr_t address)
{
    return reg<std::uint32_t>(address);
}

// INTSTATUS without write-action masks: field writes read-modify-write the register,
// writing back the pending flags as 1, which clears them (the hazard that the masks avoid)
struct intstatus_rmw : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(intstatus_rmw)
    BF_MMREGBITS(bool, rw, 0) TX;
    BF_MMREGBITS(bool, rw, 1) RX;
    BF_MMREGBITS(bool, rw, 2) TXO;
    BF_MMREGBITS(bool, rw, 3) RXO;
};
// INTSTATUS with its write-1-to-clear bits, the reserved bits are still preserved
struct intstatus_one_to : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000F, 0)
{
    BF_COPY_SUPERCLASS(intstatus_one_to)
    BF_MMREGBITS(bool, rw, 0) TX;
    BF_MMREGBITS(bool, rw, 1) RX;
    BF_MMREGBITS(bool, rw, 2) TXO;
    BF_MMREGBITS(bool, rw, 3) RXO;
};
// INTSTATUS as svd2mmregmap generates it: the reserved bits reset to 0, so they are written as 0,
// and field writes don't read the register
struct intstatus : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000F, 0, 0xFFFF'FFF0)
{
    BF_COPY_SUPERCLASS(intstatus)
    BF_MMREGBITS(bool, rw, 0) TX;
    BF_MMREGBITS(bool, rw, 1) RX;
    BF_MMREGBITS(bool, rw, 2) TXO;
    BF_MMREGBITS(bool, rw, 3) RXO;
};

// the same registers with bit-band ops
using periph_bitband = bitfilled::bitband<0x4000'0000>;
struct intstatus_rmw_bitband : bitfilled::mmreg<std::uint32_t, access::rw, periph_bitband>
{
    BF_COPY_SUPERCLASS(intstatus_rmw_bitband)
    BF_MMREGBITS(bool, rw, 0) TX;
    BF_MMREGBITS(bool, rw, 1) RX;
};
struct intstatus_bitband
    : bitfilled::mmreg<std::uint32_t, access::rw, periph_bitband, 0x0000'000F, 0, 0xFFFF'FFF0>
{
    BF_COPY_SUPERCLASS(intstatus_bitband)
    BF_MMREGBITS(bool, rw, 0) TX;
    BF_MMREGBITS(bool, rw, 1) RX;
};

// INTSTATUS as a group array: channel 0 is TX (INT bit 0, OVR bit 2), channel 1 is RX (1, 3)
template <typename bf_ops>
struct channel
{
    BF_GROUP(channel);
    BF_MMREGBITS(bool, rw, 0) INT;
    BF_MMREGBITS(bool, rw, 2) OVR;
};
struct intstatus_channels : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000F, 0, 0xFFFF'FFF0)
{
    BF_COPY_SUPERCLASS(intstatus_channels)
    BF_MMREGGROUPS(channel, rw, 2, 1) CH;
};
static_assert(sizeof(intstatus_channels) == sizeof(std::uint32_t));

// STATE with its write-1-to-clear bits, the read-only and reserved bits are preserved
struct state_one_to : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000C, 0)
{
    BF_COPY_SUPERCLASS(state_one_to)
    BF_MMREGBITS(bool, r, 0) TXFULL;
    BF_MMREGBITS(bool, r, 1) RXFULL;
    BF_MMREGBITS(bool, rw, 2) TXO;
    BF_MMREGBITS(bool, rw, 3) RXO;
};
// STATE with the read-only and reserved bits written as 0
struct state : BF_MMREG_MODWRITE(std::uint32_t, rw, 0x0000'000C, 0, 0xFFFF'FFF3)
{
    BF_COPY_SUPERCLASS(state)
    BF_MMREGBITS(bool, r, 0) TXFULL;
    BF_MMREGBITS(bool, r, 1) RXFULL;
    BF_MMREGBITS(bool, rw, 2) TXO;
    BF_MMREGBITS(bool, rw, 3) RXO;
};

// DATA, whose read pops the received byte (SVD readAction): a field write must not read it
struct data_rmw : BF_MMREG(std::uint32_t, rw)
{
    BF_COPY_SUPERCLASS(data_rmw)
    BF_MMREGBITS(std::uint8_t, rw, 0, 7) DATA;
};
struct data : BF_MMREG_MODWRITE(std::uint32_t, rw, 0, 0, 0xFFFF'FF00)
{
    BF_COPY_SUPERCLASS(data)
    BF_MMREGBITS(std::uint8_t, rw, 0, 7) DATA;
};

// CTRL as a write-once register: written whole, from a RAM copy
struct ctrl_once : BF_MMREG(std::uint32_t, rw1)
{
    BF_COPY_SUPERCLASS(ctrl_once)
    BF_MMREGBITS(bool, rw, 0) TX_EN;
    BF_MMREGBITS(bool, rw, 1) RX_EN;
    BF_MMREGBITS(bool, rw, 2) TX_INTEN;
    BF_MMREGBITS(bool, rw, 3) RX_INTEN;
};

// a register in the SRAM bit-band region, at its start (see mps2-an386.ld),
// so its bits have the alias words 0x2200'0000 + bit * 4
using sram_bitband = bitfilled::bitband<0x2000'0000>;
struct sram_reg : bitfilled::mmreg<std::uint32_t, access::rw, sram_bitband>
{
    BF_COPY_SUPERCLASS(sram_reg)
    BF_MMREGBITS(bool, rw, 0) B0;
    BF_MMREGBITS(bool, rw, 1) B1;
    BF_MMREGBITS(bool, rw, 31) B31;
};
[[gnu::section(".bitband")]] volatile sram_reg bitband_sram;

// a register array in the SRAM bit-band region, right after bitband_sram (see mps2-an386.ld):
// span items and group array fields use the alias words of the register that holds them
template <typename bf_ops>
struct sram_channel
{
    BF_GROUP(sram_channel);
    BF_MMREGBITS(bool, rw, 0) EN;
    BF_MMREGBITS(std::uint8_t, rw, 1, 3) MODE;
};
struct sram_array
    : bitfilled::mmreg_array<bitfilled::mmreg<std::uint32_t, access::rw, sram_bitband>, 2>
{
    BF_COPY_SUPERCLASS(sram_array)
    BF_MMREGBITSPAN(bool, rw, 1, 64, 0, 32) LINES;
    BF_MMREGGROUPS(sram_channel, rw, 16, 4, 8) CH;
    BF_MMREGBITS_AT(bool, rw, 1, 7) LAST7; // bit 7 of the second register only
};
static_assert(sizeof(sram_array) == 2 * sizeof(std::uint32_t));
[[gnu::section(".bitband.array")]] volatile sram_array bitband_array;
constexpr std::uintptr_t BITBAND_ARRAY = 0x2000'0004;

// a run-time index, that the compiler can't fold
volatile std::size_t runtime_zero = 0;

int current_case{};
int failures{};

void check(bool condition, const char* expression)
{
    if (!condition)
    {
        std::printf("Q%d: FAIL: %s\n", current_case, expression);
        ++failures;
    }
}
#define CHECK(EXPRESSION) check((EXPRESSION), #EXPRESSION)

/// @brief  Starts a case: its setup and checks are reported with its number.
void begin_case(int number)
{
    current_case = number;
}

/// @brief  Runs the operation under test of the current case between the case markers of the
///         access trace.
template <typename TOperation>
void run_case(TOperation&& operation)
{
    raw(FPGAIO_LED0) = static_cast<std::uint32_t>(current_case);
    operation();
    raw(FPGAIO_LED0) = 0;
}

/// @brief  Waits until UART0 has received a byte from its serial backend.
bool wait_rx()
{
    for (std::uint32_t i = 0; i < 10'000'000; ++i)
    {
        if ((raw(UART0 + STATE) & RX) != 0)
        {
            return true;
        }
    }
    return false;
}

/// @brief  Sets the pending interrupt flags of UART0 to TX and / or RX.
/// @details RX is set when a byte is received, so DATA is read first: it pops the received byte,
///          if any, and lets the serial backend deliver the next one (QEMU only polls the backend
///          again after a read of DATA, not when CTRL enables RX). TX is set when a written byte
///          is transmitted.
void raise_uart0(bool tx, bool rx)
{
    raw(UART0 + INTSTATUS) = 0xF;
    if (rx)
    {
        [[maybe_unused]] const std::uint32_t byte = raw(UART0 + DATA);
        CHECK(wait_rx());
    }
    if (tx)
    {
        raw(UART0 + DATA) = '.';
    }
    CHECK(raw(UART0 + INTSTATUS) == ((tx ? TX : 0) | (rx ? RX : 0)));
}

/// @brief  Makes UART0 hold a received byte (STATE.RXFULL) with RX disabled, so that a read of
///         DATA pops it for good: the serial backend can't deliver the next byte in its place.
void hold_rx()
{
    raise_uart0(false, true);
    raw(UART0 + CTRL) = CTRL_RUN & ~RX;
}
/// @brief  Enables RX again, and makes UART0 hold a received byte if it doesn't: between the
///         cases, it always holds one, so it can't receive another one at an unexpected time.
void release_rx()
{
    raw(UART0 + CTRL) = CTRL_RUN;
    if ((raw(UART0 + STATE) & RX) == 0)
    {
        // the read lets the serial backend deliver the next byte
        [[maybe_unused]] const std::uint32_t byte = raw(UART0 + DATA);
        CHECK(wait_rx());
    }
}

/// @brief  Sets the TX overrun flag of UART1: with TX disabled, a written byte is never
///         transmitted (STATE.TXFULL stays set, see main()), so the next written byte overruns it.
void raise_uart1_txo()
{
    raw(UART1 + DATA) = 'o';
    CHECK(raw(UART1 + STATE) == (TX | TXO));
}

} // namespace

int main()
{
    raw(UART0 + BAUDDIV) = 16;
    release_rx(); // enables UART0 with a received byte
    raw(UART1 + BAUDDIV) = 16;
    raw(UART1 + CTRL) = 0;
    raw(UART1 + DATA) = 'f'; // sets STATE.TXFULL for good

    // Q1: writing 0 to a write-1-to-clear flag has no effect, a single store suffices
    begin_case(1);
    raise_uart0(true, false);
    run_case([] { reg<intstatus>(UART0 + INTSTATUS).TX = false; });
    CHECK(raw(UART0 + INTSTATUS) == TX);

    // Q2: clearing one write-1-to-clear flag keeps the other one
    begin_case(2);
    raise_uart0(true, true);
    run_case([] { reg<intstatus>(UART0 + INTSTATUS).TX = true; });
    CHECK(raw(UART0 + INTSTATUS) == RX);

    // Q3: control of Q2, without masks: the read-modify-write clears both flags
    begin_case(3);
    raise_uart0(true, true);
    run_case([] { reg<intstatus_rmw>(UART0 + INTSTATUS).TX = true; });
    CHECK(raw(UART0 + INTSTATUS) == 0);

    // Q4: clearing a write-1-to-clear flag next to read-only flags, which are preserved
    begin_case(4);
    raise_uart1_txo();
    run_case([] { reg<state_one_to>(UART1 + STATE).TXO = true; });
    CHECK(raw(UART1 + STATE) == TX);

    // Q5: a full-width write doesn't read the register (which would pop the received byte)
    begin_case(5);
    hold_rx();
    run_case([] { reg<data_rmw>(UART0 + DATA) = 'A'; });
    CHECK((raw(UART0 + STATE) & RX) != 0);
    release_rx();

    // Q6: Q2 with bit-band ops: the alias write would clear both flags, so the base ops are used
    begin_case(6);
    raise_uart0(true, true);
    run_case([] { reg<intstatus_bitband>(UART0 + INTSTATUS).TX = true; });
    CHECK(raw(UART0 + INTSTATUS) == RX);

    // Q7: control of Q6, without masks: the bus read-modify-write of the bit-band alias write
    // clears both flags
    begin_case(7);
    raise_uart0(true, true);
    run_case([] { reg<intstatus_rmw_bitband>(UART0 + INTSTATUS).TX = true; });
    CHECK(raw(UART0 + INTSTATUS) == 0);

    // Q8: bit-band field writes and reads of a register in SRAM
    begin_case(8);
    {
        bitband_sram = 0U;
        bool b0{};
        bool b1{};
        bool b31{};
        run_case(
            [&]
            {
                bitband_sram.B0 = true;
                bitband_sram.B1 = true;
                bitband_sram.B31 = true;
                b0 = bitband_sram.B0;
                b1 = bitband_sram.B1;
                b31 = bitband_sram.B31;
                bitband_sram.B1 = false;
            });
        CHECK(b0 and b1 and b31);
        CHECK(static_cast<std::uint32_t>(bitband_sram) == 0x8000'0001U);
        // the same values as with the base ops (a non-volatile copy doesn't use bit-band)
        sram_reg copy{};
        copy.B0 = true;
        copy.B31 = true;
        CHECK(static_cast<std::uint32_t>(copy) == static_cast<std::uint32_t>(bitband_sram));
    }

    // Q9: a write-once register is read into a RAM copy, and written whole from it
    begin_case(9);
    raw(UART0 + CTRL) = TX_INTEN | RX_INTEN;
    run_case(
        []
        {
            auto& reg_ctrl = reg<ctrl_once>(UART0 + CTRL);
            ctrl_once value;
            value = reg_ctrl;
            value.TX_EN = true;
            value.RX_EN = true;
            reg_ctrl = value;
        });
    CHECK(raw(UART0 + CTRL) == CTRL_RUN);

    // Q10: Q2 through a group array element, with a run-time index
    begin_case(10);
    raise_uart0(true, true);
    run_case([] { reg<intstatus_channels>(UART0 + INTSTATUS).CH[runtime_zero].INT = true; });
    CHECK(raw(UART0 + INTSTATUS) == RX);

    // Q11: Q2 without the zero-fill mask: the reserved bits are preserved, which needs a read
    begin_case(11);
    raise_uart0(true, true);
    run_case([] { reg<intstatus_one_to>(UART0 + INTSTATUS).TX = true; });
    CHECK(raw(UART0 + INTSTATUS) == RX);

    // Q12: Q4 with the read-only and reserved bits in the zero-fill mask: a single store
    begin_case(12);
    raise_uart1_txo();
    run_case([] { reg<state>(UART1 + STATE).TXO = true; });
    CHECK(raw(UART1 + STATE) == TX);

    // Q13: a field write to DATA with the reserved bits in the zero-fill mask: a single store,
    // which doesn't pop the received byte
    begin_case(13);
    hold_rx();
    run_case([] { reg<data>(UART0 + DATA).DATA = 'C'; });
    CHECK((raw(UART0 + STATE) & RX) != 0);
    release_rx();

    // Q14: control of Q13, without the zero-fill mask: the read pops the received byte
    begin_case(14);
    hold_rx();
    run_case([] { reg<data_rmw>(UART0 + DATA).DATA = 'B'; });
    CHECK((raw(UART0 + STATE) & RX) == 0);
    release_rx();

    // Q15: span items in the registers of a register array use the alias words of the register
    // that holds them, with a run-time and a constant index
    begin_case(15);
    {
        CHECK(reinterpret_cast<std::uintptr_t>(&bitband_array) == BITBAND_ARRAY);
        bitband_array[0] = 1U << 5;
        bitband_array[1] = 0U;
        bool line5{};
        run_case(
            [&]
            {
                bitband_array.LINES[runtime_zero + 33] = true;
                bitband_array.LINES[62] = true;
                line5 = bitband_array.LINES[runtime_zero + 5];
            });
        CHECK(line5);
        CHECK(static_cast<std::uint32_t>(bitband_array[0]) == (1U << 5));
        CHECK(static_cast<std::uint32_t>(bitband_array[1]) == ((1U << 1) | (1U << 30)));
    }

    // Q16: group array fields spanning the registers: a single-bit field uses the alias word of
    // the indexed element's register, a multi-bit field the register (plain RAM, not traced)
    begin_case(16);
    {
        bitband_array[0] = 0U;
        bitband_array[1] = 0U;
        run_case(
            []
            {
                bitband_array.CH[runtime_zero + 9].EN = true;
                bitband_array.CH[runtime_zero + 9].MODE = 5U;
            });
        CHECK(static_cast<std::uint32_t>(bitband_array[0]) == 0U);
        CHECK(static_cast<std::uint32_t>(bitband_array[1]) == 0xBU << 4);
    }

    // Q17: a field of one register of the array uses the alias word of that register
    begin_case(17);
    {
        bitband_array[0] = 0U;
        bitband_array[1] = 0U;
        bool last7{};
        run_case(
            [&]
            {
                bitband_array.LAST7 = true;
                last7 = bitband_array.LAST7;
            });
        CHECK(last7);
        CHECK(static_cast<std::uint32_t>(bitband_array[0]) == 0U);
        CHECK(static_cast<std::uint32_t>(bitband_array[1]) == 1U << 7);
    }

    std::printf("%s: %d failure(s) in %d cases\n", (failures == 0) ? "PASS" : "FAIL", failures,
                current_case);
    return (failures == 0) ? 0 : 1;
}
