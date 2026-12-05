/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <stdint.h>

#include "zos_errors.h"
#include "zos_sys.h"

#include "gbcart.h"
#include "gbsink.h"
#include "gbdump.h"

/**
 * @brief Wait for the host to be ready and send it the total dump size.
 *
 * The host sends a '!' character, we answer with a '=' character followed by
 * the total number of bytes to receive, as a 32-bit little endian value.
 * Nothing is sent for a file sink, there is nobody to talk to.
 *
 * @returns 0 on success, 1 on error.
 */
static uint8_t dump_handshake(gb_sink_t* sink, uint32_t total)
{
    uint8_t  cmd;
    uint8_t  msg[5];

    if (!sink->serial) {
        return 0;
    }

    printf("Ready to send, start the dump script on the host computer\n");

    do {
        if (sink_read_byte(sink, &cmd)) {
            return 1;
        }
        if (cmd != '!') {
            printf("Invalid message from the host, please retry\n");
        }
    } while (cmd != '!');

    msg[0] = '=';
    msg[1] = (uint8_t) (total & 0xff);
    msg[2] = (uint8_t) ((total >> 8) & 0xff);
    msg[3] = (uint8_t) ((total >> 16) & 0xff);
    msg[4] = (uint8_t) ((total >> 24) & 0xff);

    return sink_write(sink, msg, 5);
}

uint8_t dump_ram(gb_sink_t* sink)
{
    const gb_cart_t* cart = cart_get();
    uint32_t total;
    uint8_t  bank;
    uint8_t* p;

    if (cart->ram_banks == 0) {
        printf("No save RAM on this cartridge\n");
        return 1;
    }

    total = (uint32_t) cart->ram_banks * cart->ram_bank_size;

    if (dump_handshake(sink, total)) {
        return 1;
    }

    /* From now on, do not print anything: the output may be the same serial
     * device we are dumping to. */
    if (sink_set_raw(sink, 1)) {
        return 1;
    }

    cart_ram_enable();

    if (cart->mbc == GB_MBC_1 && cart->ram_banks > 1) {
        /* MBC1 needs its banking mode enabled to switch between RAM banks */
        cart_mbc1_mode1();
    }

    for (bank = 0; bank < cart->ram_banks; bank++) {
        cart_ram_bank_select(bank);
        p = cart_ram();
        if (sink_write(sink, p, cart->ram_bank_size)) {
            return 1;
        }
    }

    cart_ram_disable();

    return 0;
}
