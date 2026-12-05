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

/* Cartridge type codes, ROM header offset 0x147 */
#define CART_TYPE_ROM_ONLY              0x00
#define CART_TYPE_MBC1                  0x01
#define CART_TYPE_MBC1_RAM              0x02
#define CART_TYPE_MBC1_RAM_BATT         0x03
#define CART_TYPE_MBC2                  0x05
#define CART_TYPE_MBC2_BATT             0x06
#define CART_TYPE_ROM_RAM               0x08
#define CART_TYPE_ROM_RAM_BATT          0x09
#define CART_TYPE_MBC3_TIMER_BATT       0x0f
#define CART_TYPE_MBC3_TIMER_RAM_BATT   0x10
#define CART_TYPE_MBC3                  0x11
#define CART_TYPE_MBC3_RAM              0x12
#define CART_TYPE_MBC3_RAM_BATT         0x13
#define CART_TYPE_MBC5                  0x19
#define CART_TYPE_MBC5_RAM              0x1a
#define CART_TYPE_MBC5_RAM_BATT         0x1b
#define CART_TYPE_MBC5_RUMBLE           0x1c
#define CART_TYPE_MBC5_RUMBLE_RAM       0x1d
#define CART_TYPE_MBC5_RUMBLE_RAM_BATT  0x1e

/* Types using their own protocol, only named for the error message */
#define CART_TYPE_MMM01                 0x0b
#define CART_TYPE_MMM01_RAM             0x0c
#define CART_TYPE_MMM01_RAM_BATT        0x0d
#define CART_TYPE_MBC6                  0x20
#define CART_TYPE_MBC7                  0x22
#define CART_TYPE_CAMERA                0xfc
#define CART_TYPE_TAMA5                 0xfd
#define CART_TYPE_HUC3                  0xfe
#define CART_TYPE_HUC1                  0xff

/* Save RAM size codes, ROM header offset 0x149 */
#define CART_RAM_SIZE_8KB               2
#define CART_RAM_SIZE_32KB              3
#define CART_RAM_SIZE_128KB             4
#define CART_RAM_SIZE_64KB              5

/* ROM size codes, ROM header offset 0x148 */
#define CART_ROM_SIZE_1_1MB             0x52
#define CART_ROM_SIZE_1_2MB             0x53
#define CART_ROM_SIZE_1_5MB             0x54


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

/* Description of the probed cartridge, filled by cart_probe() */
extern gb_cart_t gb_cart;

/**
 * @brief Human readable name of the probed cartridge type.
 */
const char* cart_type_name(void);

/**
 * @brief Print the cartridge name, type, ROM and RAM sizes.
 */
void cart_print_info(void);

/* Virtual address the mapped cartridge region is accessible at */
#define GB_CART_MEM ((uint8_t*) GB_VIRT_ADDR)

/* Map a region of the cartridge at GB_CART_MEM */
void cart_rom_lo(void);   /* Cartridge 0x0000-0x3fff */
void cart_rom_hi(void);   /* Cartridge 0x4000-0x7fff */
void cart_ram(void);      /* Cartridge 0x8000-0xbfff */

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
