#include "mixerTools.h"

#if TW_MIXER_SCENES

#include "core/interfacePopups.h"
#include "core/interfaceMenuPopup.h"
#include "fileManager.h"
#include "mtConfig.h"
#include "mtPadsBacklight.h"
#include "mtSequencer.h"
#include "mtStructs.h"

#include <algorithm>
#include <cr_section_macros.h>
#include <cstdio>
#include <cstring>

cMixerTools mixerTools;

namespace
{
struct Shown // what the screen's controls point at
{
    char value[8][14], line[4][48];
    strFrameData frame;
    strLabelData more;
};
__NOINIT(EXTERNAL_RAM) alignas(8) uint8_t shownMemory[sizeof(Shown)];
Shown& s = *reinterpret_cast<Shown*>(shownMemory); // initDisplayControls() fills it
char (&value)[8][14] = s.value;
char (&line)[4][48] = s.line;

const uint16_t kPlaces[8][4] = {
    { 1, 424, 98, 55 },   { 101, 424, 98, 55 }, { 201, 424, 98, 55 }, { 301, 424, 98, 55 },
    { 401, 424, 98, 55 }, { 501, 424, 98, 55 }, { 601, 424, 98, 55 }, { 701, 424, 98, 55 },
};
const char* const kNames[2][8] = {
    { "Ducked By", "Notes Of", "Amount", "Hold", "Return", "Part", "Ducks", "More" },
    { "Snapshot", "Store", "Recall", "When", "Fade", "Clear", "Brings", "More" },
};
constexpr int kSynthsAt = 8, kInstruments = kSampleInstrumentsCount + kMidiInstrumentsCount + kSynthInstrumentsCount;

void nameOf(char* to, size_t size, int target) { snprintf(to, size, target < kSynthsAt ? "Track %d" : "Synth %d", target < kSynthsAt ? target + 1 : target - kSynthsAt + 1); }

void instrumentName(char* to, size_t size, int i)
{
    if (isSampleInstrument(i))
        snprintf(to, size, "Instr. %d", i + 1);
    else if (isSynthInstrument(i))
        snprintf(to, size, "Synth %d", instrumentIdxToSynthIdx(i) + 1);
    else
        snprintf(to, size, "MIDI %d", instrumentIdxToMidiChannel(i) + 1);
}

void functButton(uint8_t button, uint8_t state)
{
    if (state == buttonPress)
        mixerTools.press(button - interfaceButton0);
}
void functJog(int16_t value) { mixerTools.turn(value); }
void functLeft() { mixerTools.move(-1); }
void functRight() { mixerTools.move(1); }
void functUp() { mixerTools.turn(1); }
void functDown() { mixerTools.turn(-1); }
void functPlay()
{
    if (sequencer.getSeqState() != Sequencer::SEQ_STATE_STOP)
        sequencer.stop();
    else if (ModuleBase::buttons->isButtonPressed(interfaceButtonShift))
        sequencer.playSong();
    else
        sequencer.playPattern();
}
void functPads(uint8_t pad, uint8_t state, int16_t)
{
    if (state == buttonPress && pad < mixer_scenes::kScenes)
        mixerTools.choose(pad, true);
}
void functMenu(uint8_t state)
{
    if (state == buttonPress)
        mtMenuPopup.showModulePopup(&mixerTools);
    else if (state == buttonRelease)
        mtMenuPopup.hideModulePopup(&mixerTools);
}
void functSwitchModule(uint8_t button) { ModuleBase::eventFunct(eventSwitchModule, &mixerTools, &button, 0); }
} // namespace

void cMixerTools::start(uint32_t which)
{
    moduleRefresh = 1;
    page = which == kSnapshots ? kSnapshots : kDucking;
    sureToStore = false;
    for (int b = interfaceButtonParams; b <= interfaceButtonSong; b++)
        ip->setButtonObj(b, buttonPress, functSwitchModule);
    ip->setButtonObj(interfaceButtonPattern, buttonPress, functSwitchModule);
    ip->setButtonObj(interfaceButtonMiniMenu, functMenu);
    for (int b = 0; b < 8; b++)
        ip->setButtonObj(interfaceButton0 + b, functButton);
    ip->setButtonObj(interfaceButtonLeft, buttonPress, functLeft);
    ip->setButtonObj(interfaceButtonRight, buttonPress, functRight);
    ip->setButtonObj(interfaceButtonUp, buttonPress, functUp);
    ip->setButtonObj(interfaceButtonDown, buttonPress, functDown);
    ip->setButtonObj(interfaceButtonPlay, buttonPress, functPlay);
    ip->setPotObj(interfacePot0, functJog);
    ip->setPadsGlobal(functPads);
    showPage();
}

void cMixerTools::stop()
{
    moduleRefresh = 0;
    padsBacklight.clearGlobalPads(1, 1, 1);
    if (newFileManager.getStatus() == fmIdle)
        mixer_scenes::flush(); // otherwise a moment later, by itself
}

void cMixerTools::initDisplayControls()
{
    strControlProperties p;
    s.frame = strFrameData();
    s.frame.placesCount = 8;
    for (int i = 0; i < 8; i++)
        s.frame.places[i] = kPlaces[i];
    p.style = 0;
    p.value = 0;
    p.colors = nullptr;
    p.data = &s.frame;
    frame = display.createControl<cFrame>(&p);

    s.more = strLabelData();
    s.more.dotIndicator.count = 2;
    strControlProperties l;
    for (int i = 0; i < 8; i++)
    {
        l.value = 1;
        l.colors = display.getTheme().activeLabelsColors;
        l.style = controlStyleCenterX | controlStyleCenterY | controlStyleFont3;
        l.x = 100 * i + 50;
        l.y = 424;
        l.w = 94;
        l.h = 55;
        label[i] = display.createControl<cLabel>(&l);
    }
    for (int i = 0; i < 4; i++)
    {
        l.x = 400;
        l.y = 65 + 88 * i;
        l.w = 780;
        l.h = 60;
        l.style = controlStyleCenterX | controlStyleCenterY | controlStyleFont4;
        text[i] = display.createControl<cLabel>(&l);
    }
    l.text = nullptr;
    l.colors = nullptr;
    l.value = 255;
    l.style = controlStyleNoTransparency | controlStyleShow;
    l.x = 0;
    l.y = 425;
    l.w = 800;
    l.h = 54;
    background = display.createControl<cBgLabel>(&l);
}

void cMixerTools::showPage()
{
    titleBar->show(true);
    titleBar->setTitle(page == kDucking ? "Ducking" : "Mixer Snapshots");
    s.more.dotIndicator.current = page;
    for (int i = 0; i < 8; i++)
    {
        display.setControlText(label[i], kNames[page][i]);
        display.setControlStyle2(label[i], controlStyleCenterX | controlStyleCenterY | controlStyleFont3);
        display.setControlValue(label[i], 1);
        display.setControlShow(label[i]);
    }
    display.setAddControlStyle(label[7], controlStyleSpecialFx2);
    display.setControlData(label[7], &s.more);
    display.setControlColors(label[7], display.getTheme().moreButtonColors);
    display.setControlValue(background, 127);
    display.setControlShow(background);
    display.refreshControl(background);
    display.setControlShow(frame);
    refresh();
}

void cMixerTools::press(int button)
{
    if (button != 1)
        sureToStore = false;
    if (button == 7)
    {
        page ^= 1;
        return showPage();
    }
    selected[page] = (uint8_t)button;
    if (page == kDucking)
    {
        if (button == 6)
            turn((mixer_scenes::duck().targets >> target & 1) ? -1 : 1);
    }
    else if (button == 1)
        store();
    else if (button == 2)
        choose(scene, true);
    else if (button == 5)
        mixer_scenes::clear(scene);
    refresh();
}

void cMixerTools::store()
{
    if (mixer_scenes::used(scene) && !sureToStore)
    {
        sureToStore = true;
        mtPopups.show(0, "Press Store again", "to replace this snapshot");
        return;
    }
    sureToStore = false;
    mixer_scenes::store(scene);
}

void cMixerTools::choose(int which, bool come)
{
    sureToStore = false;
    scene = (uint8_t)which;
    if (come && !mixer_scenes::recall(which))
        mtPopups.show(0, "This snapshot is empty");
    if (page == kDucking && come)
    {
        page = kSnapshots;
        return showPage();
    }
    refresh();
}

void cMixerTools::turn(int value)
{
    if (value == 0)
        return;
    sureToStore = false;
    const auto by = [value](auto& what, int low, int high) { what = (uint8_t)std::clamp<int>(what + value, low, high); };
    if (page == kDucking)
    {
        ducking::Settings duck = mixer_scenes::duck();
        switch (selected[page])
        {
            case 0: by(duck.source, 0, 8); break;
            case 1: by(duck.instrument, 0, kInstruments); break;
            case 2: by(duck.amount, 0, 100); break;
            case 3: by(duck.hold, 0, 50); break;
            case 4: by(duck.release, 1, 200); break;
            case 5: by(target, 0, ducking::kTargets - 1); break;
            case 6: duck.targets = (uint16_t)(value > 0 ? duck.targets | 1 << target : duck.targets & ~(1 << target)); break;
            default: break;
        }
        const ducking::Settings was = mixer_scenes::duck();
        if (memcmp(&duck, &was, sizeof(duck)) != 0)
            mixer_scenes::setDuck(duck);
    }
    else
    {
        int when = (int)mixer_scenes::when(), fade = mixer_scenes::fade();
        switch (selected[page])
        {
            case 3: when = std::clamp(when + value, 0, (int)mixer_scenes::When::count - 1); break;
            case 4: fade = std::clamp<int>(fade + value, 0, std::size(mixer_scenes::kFades) - 1); break;
            case 6:
                if (const int to = std::clamp((int)mixer_scenes::brings() + value, 0, (int)mixer_scenes::Brings::count - 1); to != (int)mixer_scenes::brings())
                    mixer_scenes::setBrings((mixer_scenes::Brings)to);
                break;
            default: by(scene, 0, mixer_scenes::kScenes - 1); break;
        }
        if (when != (int)mixer_scenes::when() || fade != mixer_scenes::fade())
            mixer_scenes::setRecall((mixer_scenes::When)when, fade);
    }
    refresh();
}

void cMixerTools::showValues()
{
    const auto set = [](int k, const char* format, auto... args) { snprintf(value[k], sizeof(value[k]), format, args...); };
    const auto say = [](int k, const char* format, auto... args) { snprintf(line[k], sizeof(line[k]), format, args...); };
    for (auto& v : value)
        v[0] = 0;
    for (auto& l : line)
        l[0] = 0;
    padsBacklight.clearGlobalPads(0, 1, 1);
    if (page == kDucking)
    {
        const ducking::Settings duck = mixer_scenes::duck();
        duck.source == 0 ? set(0, "Off") : set(0, "Track %d", duck.source);
        duck.instrument == 0 ? set(1, "Any") : instrumentName(value[1], sizeof(value[1]), duck.instrument - 1);
        set(2, "%d %%", duck.amount);
        set(3, "%d ms", duck.hold * 10);
        set(4, "%d ms", duck.release * 10);
        nameOf(value[5], sizeof(value[5]), target);
        set(6, "%s", duck.targets >> target & 1 ? "Yes" : "No");
        if (duck.source == 0)
        {
            say(1, "Ducking is off");
            say(2, "Ducked By: choose the kick's track");
        }
        else
        {
            duck.instrument == 0 ? say(0, "Each note on track %d turns down", duck.source) : say(0, "%s on track %d turns down", value[1], duck.source);
            int at = 0;
            for (int i = 0; i < 8; i++)
                if (duck.targets >> i & 1)
                    at += snprintf(line[1] + at, sizeof(line[1]) - at, at ? " %d" : "Tracks %d", i + 1);
            if (at == 0)
                say(1, duck.targets ? "no tracks" : "nothing yet: see Part, Ducks");
            at = 0;
            for (int i = kSynthsAt; i < ducking::kTargets; i++)
                if (duck.targets >> i & 1)
                    at += snprintf(line[2] + at, sizeof(line[2]) - at, at ? " %d" : "Synths %d", i - kSynthsAt + 1);
            say(3, "to %d %% for %d ms, back in %d ms", 100 - duck.amount, duck.hold * 10, duck.release * 10);
        }
    }
    else
    {
        static const char* const kWhen[] = { "Now", "Next Bar", "Pattern" };
        const bool there = mixer_scenes::used(scene);
        set(0, "%d, %s", scene + 1, there ? "used" : "empty");
        set(3, "%s", kWhen[(int)mixer_scenes::when()]);
        const int steps = mixer_scenes::kFades[mixer_scenes::fade()];
        steps == 0 ? set(4, "Off") : set(4, steps == 1 ? "%d step" : "%d steps", steps);
        static const char* const kBrings[][2] = { { "Mixer", "Levels and mutes of the mixer" }, { "All", "Levels, mutes and the synths' macros" }, { "Macros", "The synths' macros" } };
        set(6, "%s", kBrings[(int)mixer_scenes::brings()][0]);
        int at = 0;
        for (int i = 0; i < mixer_scenes::kScenes; i++)
            if (mixer_scenes::used(i))
            {
                at += snprintf(line[0] + at, sizeof(line[0]) - at, at ? " %d" : "Stored: %d", i + 1);
                padsBacklight.setBackLayer(1, mtConfig.values.padsLightBack, i);
            }
        if (at == 0)
            say(0, "Nothing stored yet");
        shownWaiting >= 0 ? say(1, "Snapshot %d comes next", shownWaiting + 1) : shownLast >= 0 ? say(1, "Snapshot %d is on", shownLast + 1) : say(1, "%s", kBrings[(int)mixer_scenes::brings()][1]);
        say(3, "Pads 1 to 8 recall a snapshot");
        if (shownLast >= 0)
            padsBacklight.setFrontLayer(1, mtConfig.values.padsLightFront, shownLast);
    }
    for (int k = 0; k < 7; k++)
    {
        display.setControlText2(label[k], value[k]);
        display.refreshControl(label[k]);
    }
    display.refreshControl(label[7]);
    for (int k = 0; k < 4; k++)
    {
        display.setControlText(text[k], line[k]);
        display.setControlShow(text[k]);
        display.refreshControl(text[k]);
    }
    display.setControlValue(frame, selected[page]);
    display.refreshControl(frame);
}

void cMixerTools::update()
{
    if (page == kSnapshots && (shownWaiting != mixer_scenes::waiting() || shownLast != mixer_scenes::last()))
        wantRefresh = true;
    if (!wantRefresh)
        return;
    wantRefresh = false;
    shownWaiting = mixer_scenes::waiting();
    shownLast = mixer_scenes::last();
    showValues();
    display.synchronizeRefresh();
}

#endif
