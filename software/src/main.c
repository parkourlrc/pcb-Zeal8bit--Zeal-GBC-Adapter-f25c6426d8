/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <stdint.h>

#include "zos_errors.h"
#include "zos_sys.h"
#include "zos_vfs.h"

#include "args.h"
#include "gbcart.h"
#include "gbstream.h"
#include "gbdump.h"
#include "gbrestore.h"

int main(int argc, char** argv)
{
    uint8_t err;

    if (argc < 1 || argv[0] == 0 || argv[0][0] == '\0') {
        args_usage();
        return 1;
    }

    err = args_parse(argv[0]);
    if (err == 2) {
        return 0;
    }
    if (err) {
        args_usage();
        return 1;
    }

    if (cart_probe()) {
        return 1;
    }

    cart_print_info();

    if (gb_args.cmd == GB_CMD_INFO) {
        return 0;
    }

    if (gb_args.cmd == GB_CMD_RESTORE) {
        err = restore_ram(gb_args.in, gb_args.yes);
        cart_quiesce();
        return err;
    }

    if (stream_open(gb_args.out, gb_args.dev)) {
        return 1;
    }

    if (gb_args.cmd == GB_CMD_ROM) {
        err = dump_rom();
    } else {
        err = dump_ram();
    }

    stream_close();

    /* Leave the cartridge in a state where its header is readable again */
    cart_quiesce();

    return err;
}
