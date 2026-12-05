/* SPDX-FileCopyrightText: 2023-2026 Zeal 8-bit Computer <contact@zeal8bit.com>
 *
 * SPDX-License-Identifier: CC0-1.0
 */

#pragma once

#include <stdint.h>

#include "gbsink.h"

/**
 * @brief Dump the save RAM of the probed cartridge to the given sink.
 *
 * @returns 0 on success, 1 on error.
 */
uint8_t dump_ram(gb_sink_t* sink);
