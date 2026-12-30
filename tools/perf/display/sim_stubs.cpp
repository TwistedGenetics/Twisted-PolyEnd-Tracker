// Twisted (CE-001): what the display code refers to and does not use in the simulation
#include "TrackerImpl.h"
#include "mtStructs.h"
uint8_t externalRamScratchBuff[SHARED_SCRATCH_MEMORY_SIZE];
strMtProject mtProject; strMtConfig mtConfig;
TrackerImpl* TrackerImpl::getInstance() { return nullptr; }
Platform* TrackerImpl::getPlatform() { return nullptr; }
#include "Tracker.h"
#include "display.h"
Timer* simTimer = nullptr; // set by display_sim.cpp
#define NONE(type, name) type* name() override { return nullptr; }
struct SimPlatform final : Platform
{
    void setPowerMode(bool) override {} void resetMCU() override {} void runBootloader(char*) override {} void setPowerButtonCallback(PowerButtonCallback) override {}
    bool getPowerButtonState() override { return false; } bool readForceStartUp() override { return false; } Timer* getTimer() override { return simTimer; }
    NONE(Sgtl5000, getCodecAudio) NONE(Radio, getRadio) NONE(SwitchGroup, getButtons) NONE(SwitchGroup, getPads) NONE(Leds, getLeds) NONE(Battery, getBattery) NONE(Encoder, getEncoder)
    NONE(DisplayDriver, getDisplayDriver) NONE(UsbAudio, getUsbAudio) NONE(UartMidi, getUartMidi) NONE(UsbMidi, getUsbMidi) NONE(ConfigManager, getConfigManager) NONE(FileSystem, getFileSystem)
    NONE(CrcCalculator, getCrcCalculator) NONE(SystemInfo, getSystemInfo) NONE(Usb, getUsb)
} simPlatform;
struct SimTracker final : Tracker
{
    void init(Platform*) override {} void update() override {} void updateAudioBuffers(void*, void*, int) override {} void updateInputAudioBuffers(void*, void*, int) override {}
    void (*getStartDisplayFunc())(Platform*) override { return nullptr; } Platform* getPlatform() override { return &simPlatform; }
} simTracker;
Tracker* Tracker::getInstance() { return &simTracker; }
void cDisplay::doScreenShot() {}
