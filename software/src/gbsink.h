/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include <stdint.h>

#include "zos_vfs.h"

/* Never ask a driver to transfer more than this in one call */
#define SINK_CHUNK_SIZE 8192

typedef struct {
    zos_dev_t dev;
    uint8_t   serial;   /* 1 if the output is a serial device */
    uint16_t  attr;     /* Saved UART attributes, serial only */
} gb_sink_t;

/**
 * @brief Open the destination given on the command line.
 *
 * @returns 0 on success, 1 on error (an error message is printed).
 */
uint8_t sink_open(gb_sink_t* sink, const char* file, const char* device);

/**
 * @brief Open a file for writing, truncating it if it exists.
 */
uint8_t sink_open_file(gb_sink_t* sink, const char* path);

/**
 * @brief Open a serial device to dump the cartridge to.
 */
uint8_t sink_open_serial(gb_sink_t* sink, const char* path);

/**
 * @brief Write a whole buffer to the sink.
 *
 * @returns 0 on success, 1 on error.
 */
uint8_t sink_write(gb_sink_t* sink, const void* data, uint16_t size);

/**
 * @brief Read one byte from the sink, serial devices only.
 *
 * @returns 0 on success, 1 on error.
 */
uint8_t sink_read_byte(gb_sink_t* sink, uint8_t* byte);

/**
 * @brief Enable or disable the raw mode of the serial device.
 *
 * The raw mode prevents the driver from converting the \n characters and
 * from interpreting special characters, which would corrupt the data.
 *
 * @returns 0 on success, 1 on error.
 */
uint8_t sink_set_raw(gb_sink_t* sink, uint8_t enable);

/**
 * @brief Close the sink, restoring the serial attributes if needed.
 */
void sink_close(gb_sink_t* sink);
