#pragma once

#include <stdbool.h>

bool carrier_valid(const char *text);
const char *code39_pattern(char symbol);
int code39_units(const char *text);
