#include "pitch.h"

uint16_t pitch_step_q8(int preset)
{
    if (preset == 1) return 384;
    if (preset == 2) return 192;
    return 256;
}

size_t pitch_source_index(uint16_t step_q8, size_t output_index)
{
    if (step_q8 == 0) step_q8 = 256;
    return (output_index * step_q8) >> 8;
}

size_t pitch_output_frames(uint16_t step_q8, size_t input_frames)
{
    if (step_q8 == 0) step_q8 = 256;
    if (input_frames == 0) return 0;
    return (input_frames << 8) / step_q8;
}
