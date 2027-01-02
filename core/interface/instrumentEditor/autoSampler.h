#pragma once
// Twisted (v1.27.0, TG-120): records a hardware synthesiser note by note over MIDI and the line input (or USB), cuts, loops, names and
// maps the takes: a multisample instrument without editing. Opened from the zones screen with Record.
#ifdef PLATFORM_IMX
#include "core/modulesBase.h"
#include "autoSample.h"
#include "elapsedMillis.h"

class cAutoSampler : public ModuleBase
{
  public:
    void update() override;
    void start(uint32_t options) override;
    void stop() override;
    void initDisplayControls() override;
    void destroyDisplayControls() override {}

    void press(int button);
    void turn(int value);
    void move(int by);
    void tryNote(bool on); // the lowest, to set the level
    bool isBusy() const { return step != Step::kSetUp; }

  private:
    enum class Step : uint8_t
    {
        kSetUp,
        kQuiet,   // recorded before the note is sent
        kHeld,
        kTail,
        kSaving,
        kLoading, // the project's samples come back, and the new ones
        kWaiting, // for the file manager, before kSaving
    };
    void begin();
    void nextTake();
    void takeDone();
    bool save();
    void saved();
    void finish(const char* why);
    void keyUp();
    void showPage();
    void showValues();
    int freePlaces(int& first) const; // in a row
    uint32_t freeMemory() const;
    auto_sample::Audio audio() const;

    auto_sample::Plan plan;
    Step step = Step::kSetUp;
    elapsedMillis since;
    bool wantRefresh = false, memoryUsed = false, stopAsked = false, trying = false, tooLoud = false;
    uint8_t page = 0, selected[2] = { 0, 0 }, take = 0, done = 0, silent = 0, first = 0, number = 0, sounding = 255;
    auto_sample::Loop loop;
    hControl label[8], text[4];
    hControl frame = -1, background = -1;
};
extern cAutoSampler autoSampler;
#endif
