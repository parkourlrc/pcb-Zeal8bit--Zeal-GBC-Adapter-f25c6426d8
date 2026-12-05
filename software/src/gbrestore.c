/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <stdint.h>

#include "zos_errors.h"
#include "zos_sys.h"
#include "zos_vfs.h"

#include "gbcart.h"
#include "gbrestore.h"

/* Size of the chunks used to verify the written content, the smaller it is
 * the less RAM it uses, but the more syscalls are performed. */
#define VERIFY_CHUNK_SIZE 256

/* Static, as the Z80 stack and its accesses are slow. The syscalls also
 * refuse buffers crossing a virtual page boundary, so the stat structure and
 * the verification buffer are carved out of a 256-byte aligned area. */
#define SCRATCH_ALIGN 256
static uint8_t     s_scratch[2 * SCRATCH_ALIGN + (SCRATCH_ALIGN - 1)];
static uint8_t*    s_scratch_aligned;
static zos_stat_t* s_stat;
static uint8_t*    s_chunk;
static uint8_t     s_answer;
static int32_t     s_offset;

static void scratch_init(void)
{
    s_scratch_aligned = (uint8_t*) (((uint16_t) s_scratch + (SCRATCH_ALIGN - 1))
                                    & ~(uint16_t) (SCRATCH_ALIGN - 1));
    s_stat  = (zos_stat_t*) s_scratch_aligned;
    s_chunk = s_scratch_aligned + SCRATCH_ALIGN;
}

/**
 * @brief Print a byte count as KB, or bytes if it is smaller than 1KB.
 */
static void print_size(uint32_t size)
{
    if (size >= 1024) {
        printf("%u KB", (uint16_t) (size >> 10));
    } else {
        printf("%u B", (uint16_t) size);
    }
}

/**
 * @brief Read size bytes from the file.
 *
 * The size of the file is checked before writing anything, and the buffer
 * never crosses a page boundary, so the kernel reads it all in one go. Only
 * an EOF can cut it short.
 *
 * @returns 0 on success, 1 on error.
 */
static uint8_t file_read(zos_dev_t dev, void* buf, uint16_t size)
{
    uint16_t chunk = size;

    if (read(dev, buf, &chunk) != ERR_SUCCESS || chunk != size) {
        return 1;
    }

    return 0;
}

/**
 * @brief Ask the user for a confirmation on the standard input.
 */
static uint8_t restore_confirm(void)
{
    uint16_t size = 1;

    printf("All the save data will be overwritten, continue? [y/N] ");
    if (read(DEV_STDIN, &s_answer, &size) != ERR_SUCCESS || size != 1) {
        return 0;
    }
    printf("\n");

    return (uint8_t) (s_answer == 'y' || s_answer == 'Y');
}

/**
 * @brief Compare the cartridge RAM content with the file it was written from.
 *
 * @returns The number of banks that did not match.
 */
static uint8_t restore_verify(zos_dev_t dev, const gb_cart_t* cart)
{
    uint8_t* mem;
    uint8_t* card;
    uint8_t* p;
    uint8_t  bank;
    uint8_t  errors = 0;
    uint8_t  mask;
    uint16_t offset;
    uint16_t i;
    uint16_t chunk;

    /* MBC2 only stores 4 bits per byte */
    mask = (cart->ram_bank_size == GB_MBC2_RAM_SIZE) ? 0x0f : 0xff;

    s_offset = 0;
    if (seek(dev, &s_offset, SEEK_SET) != ERR_SUCCESS) {
        printf("Cannot rewind the file\n");
        return cart->ram_banks;
    }

    for (bank = 0; bank < cart->ram_banks; bank++) {
        cart_ram_bank_select(bank);
        p = cart_ram();
        for (offset = 0; offset < cart->ram_bank_size; offset += VERIFY_CHUNK_SIZE) {
            chunk = (uint16_t) (cart->ram_bank_size - offset);
            if (chunk > VERIFY_CHUNK_SIZE) {
                chunk = VERIFY_CHUNK_SIZE;
            }
            if (file_read(dev, s_chunk, chunk)) {
                printf("Cannot read the file back\n");
                return cart->ram_banks;
            }
            /* Walk both buffers instead of adding the offset to every index */
            mem = s_chunk;
            card = p + offset;
            for (i = 0; i < chunk; i++) {
                if ((*mem & mask) != (*card & mask)) {
                    errors++;
                    break;
                }
                mem++;
                card++;
            }
        }
    }

    return errors;
}

uint8_t restore_ram(const char* path, uint8_t yes)
{
    const gb_cart_t* cart = cart_get();
    zos_dev_t dev;
    uint32_t expected;
    uint8_t  bank;
    uint8_t* p;
    uint8_t  errors;

    if (cart->ram_banks == 0) {
        printf("No save RAM on this cartridge\n");
        return 1;
    }

    scratch_init();

    expected = (uint32_t) cart->ram_banks * cart->ram_bank_size;

    dev = open(path, O_RDONLY);
    if (dev < 0) {
        printf("Cannot open %s\n", path);
        return 1;
    }

    if (dstat(dev, s_stat) != ERR_SUCCESS) {
        printf("Cannot get the size of %s\n", path);
        close(dev);
        return 1;
    }

    if (s_stat->s_size != expected) {
        printf("Invalid size: the file is ");
        print_size(s_stat->s_size);
        printf(", the cartridge needs ");
        print_size(expected);
        printf("\n");
        close(dev);
        return 1;
    }

    printf("Restoring ");
    print_size(expected);
    printf(" of save RAM from %s\n", path);

    if (!yes && !restore_confirm()) {
        printf("Aborted, nothing was written\n");
        close(dev);
        return 1;
    }

    cart_ram_enable();

    if (cart->mbc == GB_MBC_1 && cart->ram_banks > 1) {
        cart_mbc1_mode1();
    }

    for (bank = 0; bank < cart->ram_banks; bank++) {
        cart_ram_bank_select(bank);
        p = cart_ram();
        if (file_read(dev, p, cart->ram_bank_size)) {
            printf("Error while writing bank %u\n", bank);
            cart_ram_disable();
            close(dev);
            return 1;
        }
        printf("Bank %u/%u written\n", bank + 1, cart->ram_banks);
    }

    printf("Verifying...\n");
    errors = restore_verify(dev, cart);

    cart_ram_disable();
    close(dev);

    if (errors) {
        printf("%u bank(s) do not match, the cartridge RAM may be faulty\n", errors);
        return 1;
    }

    printf("Save restored and verified\n");

    return 0;
}
