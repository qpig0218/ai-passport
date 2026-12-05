#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define TESLA_VIN_LEN 17

bool tesla_vin_ok(const char vin[TESLA_VIN_LEN]);
const char *tesla_vin_charset(void);
char tesla_vin_cycle(char current, int delta);
void tesla_local_name(const uint8_t sha1_prefix[8], char out[19]);
