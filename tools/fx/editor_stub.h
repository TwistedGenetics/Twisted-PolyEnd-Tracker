// Twisted: stand-ins for the firmware around mtEffect.cpp and mtEffectAkaizer.cpp (test_akaizer_editor.py)
#pragma once
#include <algorithm>
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>
#define __NOINIT(x)
#define AUDIO_SAMPLE_RATE_EXACT 44117.64706f
constexpr int kSampleInstrumentsCount = 48, MAX_16BIT = 65535;
constexpr uint32_t EDIT_BUFF_SIZE = 15 * 256 * 1024;
struct strInstrument { uint8_t isActive = 0; struct { uint32_t length = 0; int16_t* address = nullptr; } sample; int8_t tuneResample = 0; };
struct strSampleMemory { int16_t* address[2] = {}; bool isStreamed = false, isStereo = false; };
struct Project { struct { uint8_t lastUsedInstrument = 0; float globalTempo = 165; } values; strInstrument instrument[48]; strSampleMemory sampleMemory[48]; };
inline Project mtProject;
struct FileManager { bool stereo = false; bool isInstrumentStereo(int) { return stereo; } };
inline FileManager newFileManager;
struct Popups { void show(int, const char* t) { printf("popup: %s\n", t); } };
inline Popups mtPopups;
struct Streams { bool readInstrumentFramesBlocking(int i, int c, uint32_t from, uint32_t n, int16_t* to) { memcpy(to, mtProject.sampleMemory[i].address[c] + from, n * 2); return true; } };
inline Streams voiceStreamManager;
