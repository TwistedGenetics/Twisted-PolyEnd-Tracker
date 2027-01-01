#ifndef INTERFACE_BREAKLAB_H_
#define INTERFACE_BREAKLAB_H_

// Twisted: Break Lab (TG-011 to 013, 016, 017, 019, 021, 028). Opened from Sample Playback in the Slice modes.
// It works on a copy of the sample in the Sample Editor's buffers: the instrument changes only with Keep Slices or
// To Pattern (its slice markers), and gain, reverse and crossfades are only ever written to a new instrument.

#include "core/modulesBase.h"

class cBreakLab : public ModuleBase
{
  public:
    virtual void update();
    virtual void start(uint32_t options);
    virtual void stop();
    virtual void initDisplayControls();
    virtual void destroyDisplayControls() {}

    static bool canOpen(); // shows why, when it can't

    void showPage();
    void refresh(); // waveform, markers, values and panel
    void press(int button);
    void turn(int value);
    void selectSlice(int slice);
    void addSlice();
    void removeSlice();
    void playSlice(int slice, int source);
    bool withShift();
    int firstPadSlice();
    void selectSliceBy(int steps);
    void playAll();
    void stopSound(int source);
    void leave(uint8_t button);

    bool busy() const { return job != Job::none; }

  private:
    enum class Job : uint8_t
    {
        none,
        listening,
        rendering,
        saving,
        leaving,
    };
    void remember();
    void recall();
    void cut();
    void moveSlice(int value);
    void changeGain(int value);
    void changeTempo(int value);
    bool keepSlices();
    bool keptUnchanged() const;
    bool canUndoKeep() const;
    void undoKeep();
    void toPattern();
    void getGroove();
    void applyGroove();
    void hearDrums();
    void changeDrum(int value);
    void writeTemplate();
    void saveAsNew();
    void beginSave();
    void updateSave();
    float tempo() const;
    void showValues();
    void showShapeValues();
    bool pressShape(int button);
    void turnShape(int what, int value);
    void beginBreak();
    bool beginShaped(int only);
    void playRendered();
    void drawWave();

    Job job = Job::none;
    bool wantRefresh = false;
    uint8_t page = 0;
    uint8_t selected[6] = { 0, 0, 0, 0, 0, 0 };

    hControl label[8];
    hControl panel[4];
    hControl frame = -1, wave = -1, markers = -1, background = -1;
};

extern cBreakLab breakLab;

#endif /* INTERFACE_BREAKLAB_H_ */
