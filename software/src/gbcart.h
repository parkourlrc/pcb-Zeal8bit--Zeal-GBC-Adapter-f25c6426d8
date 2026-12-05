/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include <stdint.h>

/* Physical base address of the 64KB window the adapter decodes.
 * Through the virtual page at GB_VIRT_ADDR:
 *  - the low half of the window holds the cartridge 0x0000-0x7fff (ROM),
 *  - the high half holds the cartridge 0x8000-0xffff (save RAM). */
#define GB_PHYS_BASE    0x3f0000
#define GB_VIRT_ADDR    0x8000

/* MBC families this program can drive */
#define GB_MBC_NONE     0
#define GB_MBC_1        1
#define GB_MBC_2        2
#define GB_MBC_3        3
#define GB_MBC_5        5

/* An unknown or unsupported cartridge type */
#define GB_MBC_UNKNOWN  0xff

#define GB_ROM_BANK_SIZE 16384
#define GB_RAM_BANK_SIZE 8192
#define GB_MBC2_RAM_SIZE 512

/* Largest save RAM supported by the MBCs (16 banks of 8KB) */
#define GB_RAM_BANKS_MAX 16

typedef struct {
    uint8_t  type;            /* Cartridge type byte, ROM offset 0x147 */
    uint8_t  mbc;             /* GB_MBC_x family */
    uint8_t  cgb;             /* Value of the CGB flag, ROM offset 0x143 */
    uint8_t  ram_banks;       /* Number of save RAM banks, 0 if none */
    uint16_t ram_bank_size;   /* Bytes per save RAM bank */
    uint16_t rom_banks;       /* Number of 16KB ROM banks */
} gb_cart_t;

/**
 * @brief Read the cartridge header and fill the cartridge description.
 *
 * @returns 0 on success, 1 if the cartridge type is not supported.
 */
uint8_t cart_probe(void);

/**
 * @brief Get the description of the probed cartridge. Invalid before cart_probe.
 */
const gb_cart_t* cart_get(void);

/**
 * @brief Human readable name of the probed cartridge type.
 */
const char* cart_type_name(void);

/**
 * @brief Print the cartridge name, type, ROM and RAM sizes.
 */
void cart_print_info(void);

/* Map the parts of the cartridge into the virtual page.
 * Use the returned pointer to access the mapped region. */
uint8_t* cart_rom_lo(void);   /* Cartridge 0x0000-0x3fff */
uint8_t* cart_rom_hi(void);   /* Cartridge 0x4000-0x7fff */
uint8_t* cart_ram(void);      /* Cartridge 0x8000-0xbfff */

/* Enable/disable the save RAM, MBC1 also needs mode 1 to switch RAM banks */
void cart_ram_enable(void);
void cart_ram_disable(void);
void cart_mbc1_mode0(void);
void cart_mbc1_mode1(void);

/**
 * @brief Put the mapper back in its power-on state.
 *
 * Disables the save RAM, selects the first ROM bank and, on MBC1, goes back
 * to banking mode 0. Without it, an MBC1 cartridge would keep the low 16KB
 * remapped to bank 0x20/0x40/0x60 (the RAM bank bits are the ROM bank MSBs in
 * mode 1), and the next program reading the header at 0x0000 would get the
 * wrong data.
 */
void cart_quiesce(void);

/* Write the 2 ROM bank MSBs of MBC1 (cartridge 0x4000-0x5fff). In banking
 * mode 1, they also remap the fixed area 0x0000-0x3fff to bank bits << 5. */
void cart_mbc1_bank_msb(uint8_t bits);

/* Select the ROM bank presented at cartridge 0x4000-0x7fff.
 * Bank 0 must be read through cart_rom_lo() on every MBC. */
void cart_rom_bank_select(uint16_t bank);

/* Select the save RAM bank presented at cartridge 0x8000-0x9fff */
void cart_ram_bank_select(uint8_t bank);
