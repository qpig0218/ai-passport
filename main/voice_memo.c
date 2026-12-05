#include "voice_memo.h"

size_t voice_memo_nbytes(void)
{
    return (size_t)VOICE_MEMO_HZ * (size_t)VOICE_MEMO_SECONDS * sizeof(int16_t);
}
