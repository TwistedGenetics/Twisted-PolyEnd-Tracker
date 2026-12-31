// The plugin file has no maths library of its own: these pass the calls on to the Tracker's.
// Include after tracker_plugin.h and before the ported engine. On a computer (tests) the normal library is used.
#pragma once
#include <stddef.h>
#include <stdint.h>
#if defined(__arm__)
// Named as local first: otherwise calls go through a table of fixed addresses, which is wrong wherever the Tracker puts the file.
#define TW_LOCAL __attribute__((visibility("hidden")))
extern "C" {
TW_LOCAL float sinf(float); TW_LOCAL float cosf(float); TW_LOCAL float tanf(float); TW_LOCAL float tanhf(float);
TW_LOCAL float expf(float); TW_LOCAL float powf(float, float); TW_LOCAL float exp2f(float); TW_LOCAL float log2f(float);
TW_LOCAL float sqrtf(float); TW_LOCAL float fabsf(float); TW_LOCAL float floorf(float);
TW_LOCAL void* memcpy(void*, const void*, size_t); TW_LOCAL void* memset(void*, int, size_t);
}
#endif
#include "tracker_plugin.h"
#include <math.h>
#include <stddef.h>
#include <stdint.h>

static const PtfxHostApi* s_host = 0;

#if defined(__arm__)
extern "C" {
float sinf(float x) { return s_host->sinf(x); }
float cosf(float x) { return s_host->cosf(x); }
float tanf(float x) { return s_host->tanf(x); }
float tanhf(float x) { return s_host->tanhf(x); }
float expf(float x) { return s_host->expf(x); }
float powf(float x, float y) { return s_host->powf(x, y); }
float exp2f(float x) { return s_host->expf(x * 0.69314718056f); }
float log2f(float x) { return s_host->logf(x) * 1.44269504089f; }
float sqrtf(float x) { return __builtin_sqrtf(x); }
float fabsf(float x) { return __builtin_fabsf(x); }
float floorf(float x) {
  if (!(x > -8388608.f && x < 8388608.f)) return x;
  const float t = (float)(int32_t)x;
  return t > x ? t - 1.f : t;
}
void* memcpy(void* d, const void* s, size_t n) {
  char* a = (char*)d; const char* b = (const char*)s;
  while (n--) *a++ = *b++;
  return d;
}
void* memset(void* d, int v, size_t n) { char* a = (char*)d; while (n--) *a++ = (char)v; return d; }
}
#endif

static inline int16_t to_pcm(float x) {
  x *= 32768.f;
  if (!(x > -32768.f)) return -32768;  // also catches a broken value
  if (x > 32767.f) return 32767;
  return (int16_t)(int32_t)(x + (x < 0.f ? -0.5f : 0.5f));
}
