#pragma once
#include <stddef.h>
#include "types.h"

// Builds the contents of zelda3_assets.dat from a US ROM image (headered or
// not). Returns a malloc'd buffer, or NULL with a message in |err|.
uint8 *AssetsExtract_FromRom(const uint8 *rom, size_t rom_len, size_t *out_len, char *err, size_t err_size);
