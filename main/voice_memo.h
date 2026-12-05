#pragma once

#include <stddef.h>
#include <stdint.h>

/* Matches the BSP demo path: 16 kHz, 16-bit, mono. Two seconds is 64 KiB,
 * short of the 96 KiB three-second demo buffer that often fails to allocate
 * on an ESP32-C3 with no PSRAM. */
#define VOICE_MEMO_HZ 16000
#define VOICE_MEMO_SECONDS 2

size_t voice_memo_nbytes(void);
