/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#include <stdio.h>
#include <stdint.h>
#include <string.h>

#include "args.h"

/* Parsed command line, global to save code and stack */
gb_args_t gb_args;

/**
 * @brief Isolate the next token of a space separated string, in place.
 *
 * @returns The token, or NULL if there is none left.
 */
static char* next_token(char** cursor)
{
    char* str = *cursor;
    char* start;

    while (*str == ' ') {
        str++;
    }

    if (*str == '\0') {
        *cursor = str;
        return 0;
    }

    start = str;
    while (*str != '\0' && *str != ' ') {
        str++;
    }
    if (*str != '\0') {
        *str = '\0';
        str++;
    }

    *cursor = str;
    return start;
}

void args_usage(void)
{
    printf("Usage: gbdump <command> [options]\n");
    printf("Commands:\n");
    printf("  info          Show the cartridge header\n");
    printf("  rom           Dump the whole cartridge ROM\n");
    printf("  ram           Dump the save RAM\n");
    printf("  restore       Write a save file back to the cartridge\n");
    printf("Options:\n");
    printf("  -o <file>     Dump to a file\n");
    printf("  -d <device>   Dump to a serial device, e.g. #SER0\n");
    printf("  -i <file>     Save file to restore\n");
    printf("  -y            Do not ask for confirmation\n");
}

uint8_t args_parse(char* line)
{
    char*   cursor = line;
    char*   tok;
    uint8_t has_cmd = 0;

    gb_args.out = 0;
    gb_args.dev = 0;
    gb_args.in  = 0;
    gb_args.cmd = GB_CMD_INFO;
    gb_args.yes = 0;

    while ((tok = next_token(&cursor)) != 0) {
        if (tok[0] == '-') {
            if (strcmp(tok, "-o") == 0) {
                gb_args.out = next_token(&cursor);
                if (gb_args.out == 0) {
                    return 1;
                }
            } else if (strcmp(tok, "-d") == 0) {
                gb_args.dev = next_token(&cursor);
                if (gb_args.dev == 0) {
                    return 1;
                }
            } else if (strcmp(tok, "-i") == 0) {
                gb_args.in = next_token(&cursor);
                if (gb_args.in == 0) {
                    return 1;
                }
            } else if (strcmp(tok, "-y") == 0) {
                gb_args.yes = 1;
            } else if (strcmp(tok, "-h") == 0 || strcmp(tok, "--help") == 0) {
                args_usage();
                return 2;
            } else {
                printf("Unknown option %s\n", tok);
                return 1;
            }
            continue;
        }

        if (has_cmd) {
            printf("Unexpected argument %s\n", tok);
            return 1;
        }
        has_cmd = 1;

        if (strcmp(tok, "info") == 0) {
            gb_args.cmd = GB_CMD_INFO;
        } else if (strcmp(tok, "rom") == 0) {
            gb_args.cmd = GB_CMD_ROM;
        } else if (strcmp(tok, "ram") == 0) {
            gb_args.cmd = GB_CMD_RAM;
        } else if (strcmp(tok, "restore") == 0) {
            gb_args.cmd = GB_CMD_RESTORE;
        } else {
            printf("Unknown command %s\n", tok);
            return 1;
        }
    }

    if (!has_cmd) {
        return 1;
    }

    switch (gb_args.cmd) {
        case GB_CMD_INFO:
            if (gb_args.out || gb_args.dev || gb_args.in) {
                printf("The info command takes no option\n");
                return 1;
            }
            break;

        case GB_CMD_RESTORE:
            if (gb_args.in == 0) {
                printf("Give the save file to restore with -i <file>\n");
                return 1;
            }
            if (gb_args.out || gb_args.dev) {
                printf("The restore command only takes -i <file>\n");
                return 1;
            }
            break;

        default:
            if (gb_args.in) {
                printf("-i is only used by the restore command\n");
                return 1;
            }
            if ((gb_args.out == 0) == (gb_args.dev == 0)) {
                printf("Give either -o <file> or -d <device>\n");
                return 1;
            }
            break;
    }

    return 0;
}
