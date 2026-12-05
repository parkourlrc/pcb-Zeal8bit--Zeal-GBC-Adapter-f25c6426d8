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
#include "gbsink.h"
#include "gbdump.h"
#include "gbrestore.h"

static gb_args_t s_args;
static gb_sink_t s_sink;

int main(int argc, char** argv)
{
    uint8_t err;

    if (argc < 1 || argv[0] == 0 || argv[0][0] == '\0') {
        args_usage();
        return 1;
    }

    err = args_parse(&s_args, argv[0]);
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

    if (s_args.cmd == GB_CMD_INFO) {
        return 0;
    }

    if (s_args.cmd == GB_CMD_RESTORE) {
        err = restore_ram(s_args.in, s_args.yes);
        cart_quiesce();
        return err;
    }

    if (sink_open(&s_sink, s_args.out, s_args.dev)) {
        return 1;
    }

    if (s_args.cmd == GB_CMD_ROM) {
        err = dump_rom(&s_sink);
    } else {
        err = dump_ram(&s_sink);
    }

    sink_close(&s_sink);

    /* Leave the cartridge in a state where its header is readable again */
    cart_quiesce();

    return err;
}
