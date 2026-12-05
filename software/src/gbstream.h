/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include <stdint.h>

#include "zos_vfs.h"

/* Never ask a driver to transfer more than this in one call */
#define STREAM_CHUNK_SIZE 8192

typedef struct {
    zos_dev_t dev;
    uint8_t   serial;   /* 1 if the output is a serial device */
    uint16_t  attr;     /* Saved UART attributes, serial only */
} gb_stream_t;

/* The only stream the program writes to, global to save code and stack */
extern gb_stream_t gb_stream;

/**
 * @brief Open the destination given on the command line.
 *
 * @returns 0 on success, 1 on error (an error message is printed).
 */
uint8_t stream_open(const char* file, const char* device);

/**
 * @brief Open a file for writing, truncating it if it exists.
 */
uint8_t stream_open_file(const char* path);

/**
 * @brief Open a serial device to dump the cartridge to.
 */
uint8_t stream_open_serial(const char* path);

/**
 * @brief Write a whole buffer to the stream.
 *
 * @returns 0 on success, 1 on error.
 */
uint8_t stream_write(const void* data, uint16_t size);

/**
 * @brief Read one byte from the stream, serial devices only.
 *
 * @returns 0 on success, 1 on error.
 */
uint8_t stream_read_byte(uint8_t* byte);

/**
 * @brief Enable or disable the raw mode of the serial device.
 *
 * The raw mode prevents the driver from converting the \n characters and
 * from interpreting special characters, which would corrupt the data.
 *
 * @returns 0 on success, 1 on error.
 */
uint8_t stream_set_raw(uint8_t enable);

/**
 * @brief Close the stream, restoring the serial attributes if needed.
 */
void stream_close(void);
