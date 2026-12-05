/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include <stdint.h>

/* Commands the program accepts */
#define GB_CMD_INFO     0
#define GB_CMD_ROM      1
#define GB_CMD_RAM      2
#define GB_CMD_RESTORE  3

typedef struct {
    char*   out;    /* Destination file, -o */
    char*   dev;    /* Destination serial device, -d */
    char*   in;     /* Source file, -i */
    uint8_t cmd;    /* GB_CMD_x */
    uint8_t yes;    /* -y, do not ask for confirmation */
} gb_args_t;

/* Parsed command line, global to save code and stack */
extern gb_args_t gb_args;

/**
 * @brief Parse the command line given to the program.
 *
 * Zeal 8-bit OS gives the whole command line as a single, writable string.
 * It is modified in place to isolate the tokens.
 *
 * @returns 0 on success, 1 on error, 2 if the help was asked.
 */
uint8_t args_parse(char* line);

/**
 * @brief Print the command line usage.
 */
void args_usage(void);
