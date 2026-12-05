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

typedef struct {
    uint8_t     code;   /* Cartridge type, header offset 0x147 */
    uint8_t     mbc;    /* MBC family driving it */
    const char* name;
} gb_cart_type_t;

/* Every cartridge type using one of the MBC families this program supports.
 * The exotic ones (MMM01, MBC6, MBC7, HuC1, HuC3, TAMA5, Pocket Camera) are
 * not listed: they use their own protocol and are rejected by cart_probe(). */
static const gb_cart_type_t s_types[] = {
    { CART_TYPE_ROM_ONLY,             GB_MBC_NONE, "ROM ONLY" },
    { CART_TYPE_MBC1,                 GB_MBC_1,    "MBC1" },
    { CART_TYPE_MBC1_RAM,             GB_MBC_1,    "MBC1+RAM" },
    { CART_TYPE_MBC1_RAM_BATT,        GB_MBC_1,    "MBC1+RAM+BATTERY" },
    { CART_TYPE_MBC2,                 GB_MBC_2,    "MBC2" },
    { CART_TYPE_MBC2_BATT,            GB_MBC_2,    "MBC2+BATTERY" },
    { CART_TYPE_ROM_RAM,              GB_MBC_NONE, "ROM+RAM" },
    { CART_TYPE_ROM_RAM_BATT,         GB_MBC_NONE, "ROM+RAM+BATTERY" },
    { CART_TYPE_MBC3_TIMER_BATT,      GB_MBC_3,    "MBC3+TIMER+BATTERY" },
    { CART_TYPE_MBC3_TIMER_RAM_BATT,  GB_MBC_3,    "MBC3+TIMER+RAM+BATTERY" },
    { CART_TYPE_MBC3,                 GB_MBC_3,    "MBC3" },
    { CART_TYPE_MBC3_RAM,             GB_MBC_3,    "MBC3+RAM" },
    { CART_TYPE_MBC3_RAM_BATT,        GB_MBC_3,    "MBC3+RAM+BATTERY" },
    { CART_TYPE_MBC5,                 GB_MBC_5,    "MBC5" },
    { CART_TYPE_MBC5_RAM,             GB_MBC_5,    "MBC5+RAM" },
    { CART_TYPE_MBC5_RAM_BATT,        GB_MBC_5,    "MBC5+RAM+BATTERY" },
    { CART_TYPE_MBC5_RUMBLE,          GB_MBC_5,    "MBC5+RUMBLE" },
    { CART_TYPE_MBC5_RUMBLE_RAM,      GB_MBC_5,    "MBC5+RUMBLE+RAM" },
    { CART_TYPE_MBC5_RUMBLE_RAM_BATT, GB_MBC_5,    "MBC5+RUMBLE+RAM+BATTERY" },
};

static char      s_name[16];
static uint8_t   s_region = REGION_NONE;

/* Description of the probed cartridge */
gb_cart_t gb_cart;

/**
 * @brief Map a 16KB region of the cartridge and return the virtual pointer.
 */
static void cart_map(uint8_t region)
{
    uint32_t paddr;

    if (s_region == region) {
        return;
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
}

void cart_rom_lo(void)
{
    cart_map(REGION_ROM_LO);
}

void cart_rom_hi(void)
{
    cart_map(REGION_ROM_HI);
}

void cart_ram(void)
{
    cart_map(REGION_RAM);
}

void cart_ram_enable(void)
{
    /* Writing 0x0A in the cartridge 0x0000-0x1fff region enables the save RAM */
    cart_rom_lo();
    GB_CART_MEM[0] = 0x0A;
}

void cart_ram_disable(void)
{
    cart_rom_lo();
    GB_CART_MEM[0] = 0x00;
}

void cart_mbc1_bank_msb(uint8_t bits)
{
    cart_rom_hi();
    GB_CART_MEM[0] = (uint8_t) (bits & 0x03);
}

void cart_mbc1_mode0(void)
{
    /* Cartridge 0x6000-0x7fff: mode 0, ROM banking only */
    cart_rom_hi();
    GB_CART_MEM[0x2000] = 0;
}

void cart_mbc1_mode1(void)
{
    /* Cartridge 0x6000-0x7fff: mode 1, RAM banking enabled */
    cart_rom_hi();
    GB_CART_MEM[0x2000] = 1;
}

void cart_quiesce(void)
{
    /* Save RAM disabled, first ROM bank in the switchable area */
    cart_rom_lo();
    GB_CART_MEM[0] = 0x00;
    GB_CART_MEM[0x2000] = 0x01;

    /* RAM bank 0 / ROM bank MSBs cleared, then MBC1 back to mode 0 */
    cart_rom_hi();
    GB_CART_MEM[0] = 0x00;
    GB_CART_MEM[0x2000] = 0x00;
}

void cart_rom_bank_select(uint16_t bank)
{
    switch (gb_cart.mbc) {
        case GB_MBC_1:
            /* Cartridge 0x2000-0x3fff: 5 LSBs of the ROM bank.
             * Cartridge 0x4000-0x5fff: 2 MSBs of the ROM bank, only used by
             * cartridges bigger than 512KB. */
            cart_rom_lo();
            GB_CART_MEM[0x2000] = (uint8_t) (bank & 0x1f);
            cart_rom_hi();
            GB_CART_MEM[0] = (uint8_t) (bank >> 5);
            break;

        case GB_MBC_2:
            /* Cartridge 0x2000-0x3fff, with A8 cleared: 4 bits ROM bank */
            cart_rom_lo();
            GB_CART_MEM[0x2000] = (uint8_t) (bank & 0x0f);
            break;

        case GB_MBC_3:
            /* Cartridge 0x2000-0x3fff: 7 bits ROM bank */
            cart_rom_lo();
            GB_CART_MEM[0x2000] = (uint8_t) (bank & 0x7f);
            break;

        case GB_MBC_5:
            /* Cartridge 0x2000-0x2fff: 8 LSBs, 0x3000-0x3fff: 9th bit */
            cart_rom_lo();
            GB_CART_MEM[0x2000] = (uint8_t) (bank & 0xff);
            GB_CART_MEM[0x3000] = (uint8_t) ((bank >> 8) & 0x01);
            break;

        default:
            /* No MBC, the cartridge is a single 32KB ROM */
            break;
    }
}

void cart_ram_bank_select(uint8_t bank)
{
    switch (gb_cart.mbc) {
        case GB_MBC_1:
            /* In mode 1, cartridge 0x4000-0x5fff selects the RAM bank */
            cart_rom_hi();
            GB_CART_MEM[0] = (uint8_t) (bank & 0x03);
            break;

        case GB_MBC_3:
            /* Values 0x08-0x0c would select the RTC registers, never reached
             * since cart_probe() clamps the RAM banks to 4 for this MBC. */
            cart_rom_hi();
            GB_CART_MEM[0] = (uint8_t) (bank & 0x03);
            break;

        case GB_MBC_5:
            cart_rom_hi();
            GB_CART_MEM[0] = (uint8_t) (bank & 0x0f);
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
        case CART_RAM_SIZE_8KB:   return 1;
        case CART_RAM_SIZE_32KB:  return 4;
        case CART_RAM_SIZE_128KB: return 16;
        case CART_RAM_SIZE_64KB:  return 8;
        default:                  return 0;   /* No RAM */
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
        case CART_ROM_SIZE_1_1MB: return 72;
        case CART_ROM_SIZE_1_2MB: return 80;
        case CART_ROM_SIZE_1_5MB: return 96;
        default:                  return 2;
    }
}

static const gb_cart_type_t* type_lookup(uint8_t code)
{
    uint8_t i;

    for (i = 0; i < (uint8_t) (sizeof(s_types) / sizeof(s_types[0])); i++) {
        if (s_types[i].code == code) {
            return &s_types[i];
        }
    }

    return 0;
}

/**
 * @brief Name the cartridge types that are recognized but not supported.
 */
static const char* type_unsupported_name(uint8_t code)
{
    switch (code) {
        case CART_TYPE_MMM01:
        case CART_TYPE_MMM01_RAM:
        case CART_TYPE_MMM01_RAM_BATT: return "MMM01";
        case CART_TYPE_MBC6:           return "MBC6";
        case CART_TYPE_MBC7:           return "MBC7";
        case CART_TYPE_CAMERA:         return "POCKET CAMERA";
        case CART_TYPE_TAMA5:          return "TAMA5";
        case CART_TYPE_HUC3:           return "HuC3";
        case CART_TYPE_HUC1:           return "HuC1";
        default:    return 0;
    }
}

const char* cart_type_name(void)
{
    const gb_cart_type_t* type = type_lookup(gb_cart.type);

    if (type) {
        return type->name;
    }
    return "UNSUPPORTED";
}

/**
 * @brief Clamp the ROM bank count to what the mapper can actually address
 */
static void cart_rom_banks_clamp(void)
{
    switch (gb_cart.mbc) {
        case GB_MBC_2:
            if (gb_cart.rom_banks > 16) {
                gb_cart.rom_banks = 16;
            }
            break;
        case GB_MBC_1:
        case GB_MBC_3:
            if (gb_cart.rom_banks > 128) {
                gb_cart.rom_banks = 128;
            }
            break;
        case GB_MBC_NONE:
            /* No banking, only the 32KB of the cartridge are reachable */
            if (gb_cart.rom_banks > 2) {
                gb_cart.rom_banks = 2;
            }
            break;
        default:
            /* MBC5 addresses up to 512 banks, nothing to clamp */
            break;
    }
}

uint8_t cart_probe(void)
{
    const gb_cart_type_t* type;
    const char* unsupported;
    uint8_t* p;
    uint8_t i;

    cart_rom_lo();

    gb_cart.type = GB_CART_MEM[0x147];
    type = type_lookup(gb_cart.type);

    if (type == 0) {
        /* The cartridge may have been left in MBC1 banking mode 1 by another
         * program (the adapter program itself used to do that): the low 16KB
         * of the cartridge is then remapped to bank 0x20, 0x40 or 0x60 and
         * the header we just read is not the real one. Force mode 0 and try
         * again, once. */
        cart_mbc1_mode0();
        cart_rom_lo();
        gb_cart.type = GB_CART_MEM[0x147];
        type = type_lookup(gb_cart.type);
    }

    /* Game name, 15 characters at offset 0x134, not necessarily NUL terminated */
    p = GB_CART_MEM + 0x134;
    for (i = 0; i < 15; i++) {
        uint8_t c = *p++;
        if (c == 0) {
            break;
        }
        s_name[i] = (char) c;
    }
    while (i && s_name[i - 1] == ' ') {
        i--;
    }
    s_name[i] = '\0';

    gb_cart.cgb  = GB_CART_MEM[0x143];
    gb_cart.ram_banks = 0;
    gb_cart.ram_bank_size = GB_RAM_BANK_SIZE;

    if (type == 0) {
        unsupported = type_unsupported_name(gb_cart.type);
        printf("Unsupported cartridge type 0x%x", gb_cart.type);
        if (unsupported) {
            printf(" (%s)", unsupported);
        }
        printf(", exiting...\n");
        gb_cart.mbc = GB_MBC_UNKNOWN;
        return 1;
    }

    gb_cart.mbc = type->mbc;

    if (gb_cart.mbc == GB_MBC_2) {
        /* MBC2 has 512 bytes of 4-bit RAM built in the mapper itself */
        gb_cart.ram_banks = 1;
        gb_cart.ram_bank_size = GB_MBC2_RAM_SIZE;
    } else {
        gb_cart.ram_banks = ram_banks_from_size(GB_CART_MEM[0x149]);
        switch (gb_cart.mbc) {
            case GB_MBC_1:
            case GB_MBC_3:
                if (gb_cart.ram_banks > 4) {
                    /* 2 bits of RAM bank, 32KB at most */
                    gb_cart.ram_banks = 4;
                }
                break;
            case GB_MBC_5:
                if (gb_cart.ram_banks > GB_RAM_BANKS_MAX) {
                    gb_cart.ram_banks = GB_RAM_BANKS_MAX;
                }
                break;
            default:
                if (gb_cart.ram_banks > 1) {
                    /* No MBC: the 8KB of RAM is always at cartridge 0xa000 */
                    gb_cart.ram_banks = 1;
                }
                break;
        }
    }

    gb_cart.rom_banks = rom_banks_from_size(GB_CART_MEM[0x148]);
    cart_rom_banks_clamp();

    return 0;
}

void cart_print_info(void)
{
    printf("%s%s\n", s_name, (gb_cart.cgb & 0x80) ? " [CGB]" : "");
    printf("Type: 0x%x %s\n", gb_cart.type, cart_type_name());
    printf("ROM: %u KB, %u banks\n",
           (uint16_t) (gb_cart.rom_banks * 16), gb_cart.rom_banks);
    if (gb_cart.ram_banks == 0) {
        printf("RAM: none\n");
    } else if (gb_cart.ram_bank_size == GB_MBC2_RAM_SIZE) {
        printf("RAM: 512 B\n");
    } else {
        printf("RAM: %u KB, %u banks\n",
               (uint16_t) (gb_cart.ram_banks * 8), gb_cart.ram_banks);
    }
}
