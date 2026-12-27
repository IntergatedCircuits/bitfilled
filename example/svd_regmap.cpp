// SPDX-License-Identifier: Apache-2.0
// A driver on a register map generated from the device's SVD file by tools/svd2mmregmap.py:
// example_device.hpp is generated at build time from svd/example_device.svd (see CMakeLists.txt):
//   tools/svd2mmregmap.py example/svd/example_device.svd --enums -o example_device.hpp
// The register map is at the device's addresses: this example is only compiled, not run.
#include <cstdint>
#include "example_device.hpp"

namespace dev = example_device;

void led_init()
{
    dev::GPIOA.MODER.MODER[5] = 1; // output
}

void led_set(bool on)
{
    // a write-only register: the fields are written without reading it
    if (on)
    {
        dev::GPIOA.BSRR.BS[5] = true;
    }
    else
    {
        dev::GPIOA.BSRR.BR[5] = true;
    }
}

bool button_pressed()
{
    return not dev::GPIOB.IDR.IDR[0];
}

void uart_init(std::uint16_t mantissa, std::uint8_t fraction)
{
    // the register as a whole, from its field values
    constexpr auto cr1 = bitfilled::builder<dev::usart::cr1>;
    dev::USART1.CR1 = cr1.construct(cr1.M(dev::usart::cr1::Bits8), cr1.PS(dev::usart::cr1::Even));
    dev::USART1.BRR.DIV_Mantissa = mantissa;
    dev::USART1.BRR.DIV_Fraction = fraction;
    dev::USART1.CR1.TE = true;
    dev::USART1.CR1.RE = true;
    dev::USART1.CR1.UE = true;
}

void uart_send(std::uint8_t byte)
{
    while (not dev::USART1.SR.TXE)
    {
    }
    dev::USART1.DR.DR = byte;
}

void uart_wait_transmitted()
{
    while (not dev::USART1.SR.TC)
    {
    }
    dev::USART1.SR.TC.clear(); // writes TC as 0 and RXNE as 1 (no effect): a pending RXNE stays
}
