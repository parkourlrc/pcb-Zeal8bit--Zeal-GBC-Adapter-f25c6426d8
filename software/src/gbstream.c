/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <stdint.h>

#include "zos_errors.h"
#include "zos_sys.h"
#include "zos_vfs.h"
#include "zos_serial.h"

#include "gbstream.h"

gb_stream_t gb_stream;

uint8_t stream_open(const char* file, const char* device)
{
    if (file) {
        return stream_open_file(file);
    }
    return stream_open_serial(device);
}

uint8_t stream_open_file(const char* path)
{
    gb_stream.serial = 0;
    gb_stream.attr = 0;
    gb_stream.dev = open(path, O_WRONLY | O_CREAT | O_TRUNC);

    if (gb_stream.dev < 0) {
        printf("Cannot open %s for writing\n", path);
        return 1;
    }

    return 0;
}

uint8_t stream_open_serial(const char* path)
{
    zos_err_t err;

    gb_stream.serial = 1;
    gb_stream.attr = 0;
    gb_stream.dev = open(path, O_RDWR);

    if (gb_stream.dev < 0) {
        printf("Error opening %s\n", path);
        return 1;
    }

    err = ioctl(gb_stream.dev, SERIAL_CMD_GET_ATTR, (void*) &gb_stream.attr);
    if (err != ERR_SUCCESS) {
        printf("Get attr error %d\n", err);
        close(gb_stream.dev);
        return 1;
    }

    return 0;
}

uint8_t stream_write(const void* data, uint16_t size)
{
    const uint8_t* buf = (const uint8_t*) data;
    uint16_t chunk;

    while (size) {
        chunk = (size > STREAM_CHUNK_SIZE) ? STREAM_CHUNK_SIZE : size;
        if (write(gb_stream.dev, buf, &chunk) != ERR_SUCCESS || chunk == 0) {
            printf("Write error\n");
            return 1;
        }
        buf += chunk;
        size -= chunk;
    }

    return 0;
}

uint8_t stream_read_byte(uint8_t* byte)
{
    uint16_t size = 1;

    if (read(gb_stream.dev, byte, &size) != ERR_SUCCESS || size != 1) {
        return 1;
    }
    return 0;
}

uint8_t stream_set_raw(uint8_t enable)
{
    uint16_t attr;

    if (!gb_stream.serial) {
        return 0;
    }

    attr = gb_stream.attr;
    if (enable) {
        attr |= SERIAL_ATTR_MODE_RAW;
    }

    if (ioctl(gb_stream.dev, SERIAL_CMD_SET_ATTR, (void*) &attr) != ERR_SUCCESS) {
        printf("Set attr error\n");
        return 1;
    }

    return 0;
}

void stream_close(void)
{
    if (gb_stream.dev >= 0) {
        if (gb_stream.serial) {
            /* Restore the attributes the device had before we touched them */
            stream_set_raw(0);
        }
        close(gb_stream.dev);
        gb_stream.dev = -1;
    }
}
