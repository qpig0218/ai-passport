#pragma once

#include <stddef.h>
#include <stdint.h>

uint16_t pitch_step_q8(int preset);
size_t pitch_source_index(uint16_t step_q8, size_t output_index);
size_t pitch_output_frames(uint16_t step_q8, size_t input_frames);
