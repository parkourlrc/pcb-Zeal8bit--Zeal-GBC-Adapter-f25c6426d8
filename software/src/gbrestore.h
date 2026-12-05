/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include <stdint.h>

/**
 * @brief Write a save file back to the save RAM of the probed cartridge.
 *
 * The file size is checked against the RAM size declared in the cartridge
 * header, the user is asked for a confirmation (unless -y was given) and the
 * RAM content is compared with the file once written.
 *
 * @param path File to restore.
 * @param yes  Skip the confirmation.
 *
 * @returns 0 on success, 1 on error.
 */
uint8_t restore_ram(const char* path, uint8_t yes);
