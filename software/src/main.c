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
#include "gbsink.h"
#include "gbdump.h"

int main(int argc, char** argv)
{
    gb_sink_t sink;
    uint8_t   err;

    (void) argc;
    (void) argv;

    if (cart_probe()) {
        return 1;
    }

    cart_print_info();

    if (sink_open_serial(&sink, "#SER0")) {
        return 1;
    }

    err = dump_ram(&sink);

    sink_close(&sink);

    /* Leave the cartridge with its save RAM disabled */
    cart_ram_disable();

    return err;
}
