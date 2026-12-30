#pragma once
#include "Platform.h"
extern unsigned testMs; extern FileSystem* testCard;
struct Clock { uint32_t millis() { return testMs; } uint32_t micros() { return testMs * 1000u + 1; } };
struct Tracker { Clock c; static Tracker* getInstance() { static Tracker t; return &t; } Tracker* getPlatform() { return this; } FileSystem* getFileSystem() { return testCard; } Clock* getTimer() { return &c; } };
