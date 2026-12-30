#include "OneCallBuffer.h"
#include <cr_section_macros.h>

__NOINIT(EXTERNAL_RAM) alignas(32) uint8_t oneCallBuffer[kOneCallBufferBytes];
