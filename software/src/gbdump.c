/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <stdint.h>

#include "zos_errors.h"
#include "zos_sys.h"

#include "gbcart.h"
#include "gbstream.h"
#include "gbdump.h"

/* Static, as the Z80 stack accesses are slow */
static uint8_t s_handshake_msg[5];

/**
 * @brief Wait for the host to be ready and send it the total dump size.
 *
 * The host sends a '!' character, we answer with a '=' character followed by
 * the total number of bytes to receive, as a 32-bit little endian value.
 * Nothing is sent for a file stream, there is nobody to talk to.
 *
 * @returns 0 on success, 1 on error.
 */
static uint8_t dump_handshake(uint32_t total)
{
    uint8_t cmd;

    if (!gb_stream.serial) {
        return 0;
    }

    printf("Ready to send, start the dump script on the host computer\n");

    do {
        if (stream_read_byte(&cmd)) {
            return 1;
        }
        if (cmd != '!') {
            printf("Invalid message from the host, please retry\n");
        }
    } while (cmd != '!');

    s_handshake_msg[0] = '=';
    s_handshake_msg[1] = (uint8_t) (total & 0xff);
    s_handshake_msg[2] = (uint8_t) ((total >> 8) & 0xff);
    s_handshake_msg[3] = (uint8_t) ((total >> 16) & 0xff);
    s_handshake_msg[4] = (uint8_t) ((total >> 24) & 0xff);

    return stream_write(s_handshake_msg, 5);
}

uint8_t dump_ram(void)
{
    uint32_t total;
    uint8_t  bank;

    if (gb_cart.ram_banks == 0) {
        printf("No save RAM on this cartridge\n");
        return 1;
    }

    total = (uint32_t) gb_cart.ram_banks * gb_cart.ram_bank_size;

    if (dump_handshake(total)) {
        return 1;
    }

    /* From now on, do not print anything: the output may be the same serial
     * device we are dumping to. */
    if (stream_set_raw(1)) {
        return 1;
    }

    cart_ram_enable();

    if (gb_cart.mbc == GB_MBC_1 && gb_cart.ram_banks > 1) {
        /* MBC1 needs its banking mode enabled to switch between RAM banks */
        cart_mbc1_mode1();
    }

    for (bank = 0; bank < gb_cart.ram_banks; bank++) {
        cart_ram_bank_select(bank);
        cart_ram();
        if (stream_write(GB_CART_MEM, gb_cart.ram_bank_size)) {
            return 1;
        }
        if (!gb_stream.serial) {
            printf("Bank %u/%u\n", bank + 1, gb_cart.ram_banks);
        }
    }

    cart_ram_disable();

    return 0;
}

uint8_t dump_rom(void)
{
    uint32_t total;
    uint16_t bank;

    total = (uint32_t) gb_cart.rom_banks * GB_ROM_BANK_SIZE;

    if (dump_handshake(total)) {
        return 1;
    }

    if (stream_set_raw(1)) {
        return 1;
    }

    if (gb_cart.mbc == GB_MBC_1) {
        /* Mode 0 keeps ROM bank 0 at cartridge 0x0000-0x3fff and frees the
         * 0x4000-0x5fff register for the ROM bank MSBs. */
        cart_mbc1_mode0();
    }

    /* Bank 0 is always the one mapped at cartridge 0x0000-0x3fff, whatever
     * the MBC, and cannot be selected at 0x4000-0x7fff on MBC1. */
    cart_rom_lo();
    if (stream_write(GB_CART_MEM, GB_ROM_BANK_SIZE)) {
        return 1;
    }

    for (bank = 1; bank < gb_cart.rom_banks; bank++) {
        uint8_t via_fixed_area = 0;

        if (gb_cart.mbc == GB_MBC_1 && (bank & 0x1f) == 0) {
            /* Banks 0x20, 0x40 and 0x60 cannot be selected at 0x4000-0x7fff:
             * MBC1 replaces a null 5-bit bank number by 1. They are only
             * reachable through the fixed area, in banking mode 1. */
            via_fixed_area = 1;
            cart_mbc1_mode1();
            cart_mbc1_bank_msb((uint8_t) (bank >> 5));
            cart_rom_lo();
        } else {
            cart_rom_bank_select(bank);
            cart_rom_hi();
        }

        if (stream_write(GB_CART_MEM, GB_ROM_BANK_SIZE)) {
            return 1;
        }

        if (via_fixed_area) {
            /* Back to mode 0 for the following banks */
            cart_mbc1_bank_msb(0);
            cart_mbc1_mode0();
        }

        if (!gb_stream.serial && ((bank & 15) == 0)) {
            printf("Bank %u/%u\n", bank, gb_cart.rom_banks);
        }
    }

    if (!gb_stream.serial) {
        printf("Bank %u/%u\n", gb_cart.rom_banks, gb_cart.rom_banks);
    }

    return 0;
}
