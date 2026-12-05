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

#include "gbsink.h"

uint8_t sink_open(gb_sink_t* sink, const char* file, const char* device)
{
    if (file) {
        return sink_open_file(sink, file);
    }
    return sink_open_serial(sink, device);
}

uint8_t sink_open_file(gb_sink_t* sink, const char* path)
{
    sink->serial = 0;
    sink->attr = 0;
    sink->dev = open(path, O_WRONLY | O_CREAT | O_TRUNC);

    if (sink->dev < 0) {
        printf("Cannot open %s for writing\n", path);
        return 1;
    }

    return 0;
}

uint8_t sink_open_serial(gb_sink_t* sink, const char* path)
{
    zos_err_t err;

    sink->serial = 1;
    sink->attr = 0;
    sink->dev = open(path, O_RDWR);

    if (sink->dev < 0) {
        printf("Error opening %s\n", path);
        return 1;
    }

    err = ioctl(sink->dev, SERIAL_CMD_GET_ATTR, (void*) &sink->attr);
    if (err != ERR_SUCCESS) {
        printf("Get attr error %d\n", err);
        close(sink->dev);
        return 1;
    }

    return 0;
}

uint8_t sink_write(gb_sink_t* sink, const void* data, uint16_t size)
{
    const uint8_t* buf = (const uint8_t*) data;
    uint16_t chunk;

    while (size) {
        chunk = (size > SINK_CHUNK_SIZE) ? SINK_CHUNK_SIZE : size;
        if (write(sink->dev, buf, &chunk) != ERR_SUCCESS || chunk == 0) {
            printf("Write error\n");
            return 1;
        }
        buf += chunk;
        size -= chunk;
    }

    return 0;
}

uint8_t sink_read_byte(gb_sink_t* sink, uint8_t* byte)
{
    uint16_t size = 1;

    if (read(sink->dev, byte, &size) != ERR_SUCCESS || size != 1) {
        return 1;
    }
    return 0;
}

uint8_t sink_set_raw(gb_sink_t* sink, uint8_t enable)
{
    uint16_t attr;

    if (!sink->serial) {
        return 0;
    }

    attr = sink->attr;
    if (enable) {
        attr |= SERIAL_ATTR_MODE_RAW;
    }

    if (ioctl(sink->dev, SERIAL_CMD_SET_ATTR, (void*) &attr) != ERR_SUCCESS) {
        printf("Set attr error\n");
        return 1;
    }

    return 0;
}

void sink_close(gb_sink_t* sink)
{
    if (sink->dev >= 0) {
        if (sink->serial) {
            /* Restore the attributes the device had before we touched them */
            sink_set_raw(sink, 0);
        }
        close(sink->dev);
        sink->dev = -1;
    }
}
