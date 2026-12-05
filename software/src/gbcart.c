/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <stdint.h>

#include "zos_errors.h"
#include "zos_sys.h"

#include "gbcart.h"

/* Regions of the cartridge that can be mapped, the value is used as a cache
 * index to avoid useless map() calls, which are syscalls. */
#define REGION_ROM_LO   0
#define REGION_ROM_HI   1
#define REGION_RAM      2
#define REGION_NONE     0xff

/* Cartridge type codes, from the header */
#define TYPE_MBC1_RAM_BATT          0x03
#define TYPE_MBC2_RAM_BATT          0x06
#define TYPE_ROM_RAM_BATT           0x09
#define TYPE_MBC3_TIMER_RAM_BATT    0x10
#define TYPE_MBC3_RAM_BATT          0x13
#define TYPE_MBC5_RAM_BATT          0x1b
#define TYPE_MBC5_RUMB_RAM_BATT     0x1e

static gb_cart_t s_cart;
static char      s_name[16];
static uint8_t   s_region = REGION_NONE;

/**
 * @brief Map a 16KB region of the cartridge and return the virtual pointer.
 */
static uint8_t* cart_map(uint8_t region)
{
    uint32_t paddr;

    if (s_region == region) {
        return (uint8_t*) GB_VIRT_ADDR;
    }

    switch (region) {
    case REGION_ROM_LO:
        paddr = GB_PHYS_BASE;
        break;
    case REGION_ROM_HI:
        paddr = GB_PHYS_BASE + 0x4000;
        break;
    default:
        paddr = GB_PHYS_BASE + 0x8000;
        break;
    }

    if (map((void*) GB_VIRT_ADDR, paddr) != ERR_SUCCESS) {
        printf("Cartridge mapping error\n");
        exit(1);
    }

    s_region = region;
    return (uint8_t*) GB_VIRT_ADDR;
}

uint8_t* cart_rom_lo(void)
{
    return cart_map(REGION_ROM_LO);
}

uint8_t* cart_rom_hi(void)
{
    return cart_map(REGION_ROM_HI);
}

uint8_t* cart_ram(void)
{
    return cart_map(REGION_RAM);
}

void cart_ram_enable(void)
{
    /* Writing 0x0A in the cartridge 0x0000-0x1fff region enables the save RAM */
    cart_rom_lo()[0] = 0x0A;
}

void cart_ram_disable(void)
{
    cart_rom_lo()[0] = 0x00;
}

void cart_mbc1_bank_msb(uint8_t bits)
{
    cart_rom_hi()[0] = (uint8_t) (bits & 0x03);
}

void cart_mbc1_mode0(void)
{
    /* Cartridge 0x6000-0x7fff: mode 0, ROM banking only */
    cart_rom_hi()[0x2000] = 0;
}

void cart_mbc1_mode1(void)
{
    /* Cartridge 0x6000-0x7fff: mode 1, RAM banking enabled */
    cart_rom_hi()[0x2000] = 1;
}

void cart_quiesce(void)
{
    uint8_t* p = cart_rom_lo();

    /* Save RAM disabled, first ROM bank in the switchable area */
    p[0] = 0x00;
    p[0x2000] = 0x01;

    /* RAM bank 0 / ROM bank MSBs cleared, then MBC1 back to mode 0 */
    p = cart_rom_hi();
    p[0] = 0x00;
    p[0x2000] = 0x00;
}

void cart_rom_bank_select(uint16_t bank)
{
    uint8_t* p;

    switch (s_cart.mbc) {
    case GB_MBC_1:
        /* Cartridge 0x2000-0x3fff: 5 LSBs of the ROM bank.
         * Cartridge 0x4000-0x5fff: 2 MSBs of the ROM bank, only used by
         * cartridges bigger than 512KB. */
        p = cart_rom_lo();
        p[0x2000] = (uint8_t) (bank & 0x1f);
        p = cart_rom_hi();
        p[0] = (uint8_t) (bank >> 5);
        break;

    case GB_MBC_2:
        /* Cartridge 0x2000-0x3fff, with A8 cleared: 4 bits ROM bank */
        cart_rom_lo()[0x2000] = (uint8_t) (bank & 0x0f);
        break;

    case GB_MBC_3:
        /* Cartridge 0x2000-0x3fff: 7 bits ROM bank */
        cart_rom_lo()[0x2000] = (uint8_t) (bank & 0x7f);
        break;

    case GB_MBC_5:
        /* Cartridge 0x2000-0x2fff: 8 LSBs, 0x3000-0x3fff: 9th bit */
        p = cart_rom_lo();
        p[0x2000] = (uint8_t) (bank & 0xff);
        p[0x3000] = (uint8_t) ((bank >> 8) & 0x01);
        break;

    default:
        /* No MBC, the cartridge is a single 32KB ROM */
        break;
    }
}

void cart_ram_bank_select(uint8_t bank)
{
    switch (s_cart.mbc) {
    case GB_MBC_1:
        /* In mode 1, cartridge 0x4000-0x5fff selects the RAM bank */
        cart_rom_hi()[0] = (uint8_t) (bank & 0x03);
        break;

    case GB_MBC_3:
        /* Values 0x08-0x0c would select the RTC registers, never reached
         * since cart_probe() clamps the RAM banks to 4 for this MBC. */
        cart_rom_hi()[0] = (uint8_t) (bank & 0x03);
        break;

    case GB_MBC_5:
        cart_rom_hi()[0] = (uint8_t) (bank & 0x0f);
        break;

    default:
        /* No RAM bank selection */
        break;
    }
}

/**
 * @brief Convert the RAM size code of the header (offset 0x149) to banks
 */
static uint8_t ram_banks_from_size(uint8_t size)
{
    switch (size) {
    case 2:  return 1;   /* 8KB */
    case 3:  return 4;   /* 32KB */
    case 4:  return 16;  /* 128KB */
    case 5:  return 8;   /* 64KB */
    default: return 0;   /* No RAM */
    }
}

/**
 * @brief Convert the ROM size code of the header (offset 0x148) to banks
 */
static uint16_t rom_banks_from_size(uint8_t size)
{
    if (size <= 8) {
        /* 32KB, 64KB, 128KB, 256KB, 512KB, 1MB, 2MB, 4MB, 8MB */
        return (uint16_t) (2 << size);
    }

    switch (size) {
    case 0x52: return 72;   /* 1.1MB */
    case 0x53: return 80;   /* 1.2MB */
    case 0x54: return 96;   /* 1.5MB */
    default:   return 2;
    }
}

const gb_cart_t* cart_get(void)
{
    return &s_cart;
}

const char* cart_type_name(void)
{
    switch (s_cart.type) {
    case TYPE_MBC1_RAM_BATT:        return "MBC1+RAM+BATTERY";
    case TYPE_MBC2_RAM_BATT:        return "MBC2+RAM+BATTERY";
    case TYPE_ROM_RAM_BATT:         return "ROM+RAM+BATTERY";
    case TYPE_MBC3_TIMER_RAM_BATT:  return "MBC3+TIMER+RAM+BATTERY";
    case TYPE_MBC3_RAM_BATT:        return "MBC3+RAM+BATTERY";
    case TYPE_MBC5_RAM_BATT:        return "MBC5+RAM+BATTERY";
    case TYPE_MBC5_RUMB_RAM_BATT:   return "MBC5+RUMBLE+RAM+BATTERY";
    default:                        return "UNSUPPORTED";
    }
}

uint8_t cart_probe(void)
{
    uint8_t* p = cart_rom_lo();
    uint8_t  i;

    /* Game name, 15 characters at offset 0x134, not necessarily NUL terminated */
    for (i = 0; i < 15; i++) {
        uint8_t c = p[0x134 + i];
        if (c == 0) {
            break;
        }
        s_name[i] = (char) c;
    }
    while (i && s_name[i - 1] == ' ') {
        i--;
    }
    s_name[i] = '\0';

    s_cart.type = p[0x147];
    s_cart.cgb  = p[0x143];
    s_cart.ram_banks = 0;
    s_cart.ram_bank_size = GB_RAM_BANK_SIZE;

    switch (s_cart.type) {
    case TYPE_MBC1_RAM_BATT:
        s_cart.mbc = GB_MBC_1;
        s_cart.ram_banks = ram_banks_from_size(p[0x149]);
        break;
    case TYPE_ROM_RAM_BATT:
        s_cart.mbc = GB_MBC_NONE;
        s_cart.ram_banks = ram_banks_from_size(p[0x149]);
        if (s_cart.ram_banks > 1) {
            /* No MBC: the 8KB of RAM is always at cartridge 0xa000 */
            s_cart.ram_banks = 1;
        }
        break;
    case TYPE_MBC3_TIMER_RAM_BATT:
    case TYPE_MBC3_RAM_BATT:
        s_cart.mbc = GB_MBC_3;
        s_cart.ram_banks = ram_banks_from_size(p[0x149]);
        if (s_cart.ram_banks > 4) {
            /* MBC3 can only select 4 RAM banks */
            s_cart.ram_banks = 4;
        }
        break;
    case TYPE_MBC5_RAM_BATT:
    case TYPE_MBC5_RUMB_RAM_BATT:
        s_cart.mbc = GB_MBC_5;
        s_cart.ram_banks = ram_banks_from_size(p[0x149]);
        break;
    case TYPE_MBC2_RAM_BATT:
        s_cart.mbc = GB_MBC_2;
        s_cart.ram_banks = 1;
        s_cart.ram_bank_size = GB_MBC2_RAM_SIZE;
        break;
    default:
        s_cart.mbc = GB_MBC_UNKNOWN;
        printf("Unsupported cartridge type 0x%x, exiting...\n", s_cart.type);
        return 1;
    }

    s_cart.rom_banks = rom_banks_from_size(p[0x148]);
    if (s_cart.mbc == GB_MBC_2 && s_cart.rom_banks > 16) {
        /* MBC2 addresses 16 ROM banks at most */
        s_cart.rom_banks = 16;
    }
    if ((s_cart.mbc == GB_MBC_1 || s_cart.mbc == GB_MBC_3) && s_cart.rom_banks > 128) {
        /* 7 bits of ROM bank, up to 2MB */
        s_cart.rom_banks = 128;
    }
    if (s_cart.mbc == GB_MBC_NONE && s_cart.rom_banks > 2) {
        /* No banking, only the 32KB of the cartridge are reachable */
        s_cart.rom_banks = 2;
    }

    return 0;
}

void cart_print_info(void)
{
    printf("%s%s\n", s_name, (s_cart.cgb & 0x80) ? " [CGB]" : "");
    printf("Type: 0x%x %s\n", s_cart.type, cart_type_name());
    printf("ROM: %u KB, %u banks\n",
           (uint16_t) (s_cart.rom_banks * 16), s_cart.rom_banks);
    if (s_cart.ram_banks == 0) {
        printf("RAM: none\n");
    } else if (s_cart.ram_bank_size == GB_MBC2_RAM_SIZE) {
        printf("RAM: 512 B\n");
    } else {
        printf("RAM: %u KB, %u banks\n",
               (uint16_t) (s_cart.ram_banks * 8), s_cart.ram_banks);
    }
}
