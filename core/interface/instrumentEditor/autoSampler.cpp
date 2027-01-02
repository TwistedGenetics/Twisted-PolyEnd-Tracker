#include "autoSampler.h"

#ifdef PLATFORM_IMX

#include "KeyZoneStore.h"
#include "KeyZones.h"
#include "Recorder.h"
#include "TrackerImpl.h"
#include "core/interfacePopups.h"
#include "fileManager.h"
#include "fileManagerDefs.h"
#include "mtAudioEngine.h"
#include "mtMidi.h"
#include "mtSequencer.h"
#include "mtStructs.h"
#include "sampleRecorder/sampleRecorder.h"

#include <algorithm>
#include <cr_section_macros.h>
#include <cstdio>
#include <cstring>

cAutoSampler autoSampler;
using namespace auto_sample;

namespace
{
constexpr uint32_t kQuietMs = 150;
constexpr uint32_t kQuiet = kRate / 1000 * 120; // of the take that is surely before the note
constexpr char kFolder[] = "Samples/Multisamples";
struct Shown // what the screen's controls point at
{
    char value[8][14], line[4][52], title[32], folder[64], name[SAMPLE_NAME_SIZE + 1], said[2][52];
    strFrameData frame;
    strLabelData more;
    key_zones::Source source[kMostTakes];
};
__NOINIT(EXTERNAL_RAM) alignas(8) uint8_t shownMemory[sizeof(Shown)];
Shown& s = *reinterpret_cast<Shown*>(shownMemory); // initDisplayControls() fills it

const uint16_t kPlaces[8][4] = {
    { 1, 424, 98, 55 },   { 101, 424, 98, 55 }, { 201, 424, 98, 55 }, { 301, 424, 98, 55 },
    { 401, 424, 98, 55 }, { 501, 424, 98, 55 }, { 601, 424, 98, 55 }, { 701, 424, 98, 55 },
};
const char* const kNames[2][8] = {
    { "Lowest", "Highest", "Every", "Layers", "Channel", "Try It", "Record", "More" },
    { "Hold", "Tail", "Loops", "Stereo", "", "Try It", "Back", "More" },
};

void functButton(uint8_t button, uint8_t state)
{
    if (button == interfaceButton5 && state != buttonHold)
        autoSampler.tryNote(state == buttonPress);
    else if (state == buttonPress)
        autoSampler.press(button - interfaceButton0);
}
void functJog(int16_t value) { autoSampler.turn(value); }
void functLeft() { autoSampler.move(-1); }
void functRight() { autoSampler.move(1); }
void functUp() { autoSampler.turn(1); }
void functDown() { autoSampler.turn(-1); }
void functSwitchModule(uint8_t button)
{
    if (autoSampler.isBusy())
        mtPopups.show(0, "Recording", "Press Stop first");
    else
        ModuleBase::eventFunct(eventSwitchModule, &autoSampler, &button, 0);
}
const char* kindOfSource() { return sampleRecorder.recorderConfig.source == cSampleRecorder::sourceTypeUsb ? "USB" : "Line In"; }
// In file names C4 is 60, as noteInName() and most synthesisers have it. On the screen that is the Tracker's own C5.
// A note goes out as from a pattern, with the middle C setting: so the recorded instrument plays what the synthesiser played
void noteName(char (&to)[8], int note)
{
    static const char* const kSteps[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    snprintf(to, sizeof(to), "%s%d", kSteps[note % 12], note / 12 - 1);
}
} // namespace

// ---------------------------------------------------------------- the screen

void cAutoSampler::start(uint32_t)
{
    moduleRefresh = 1;
    page = 0;
    step = Step::kSetUp;
    memoryUsed = stopAsked = trying = false;
    sounding = 255;
    if (sequencer.getSeqState() != Sequencer::SEQ_STATE_STOP)
        sequencer.stop();
    // As the Sample Recorder has it: nothing of the Tracker itself plays into the recording
    engine.blockAllNoteOn();
    sequencer.setSynthMute(Sequencer::MuteState::kMuted);
    engine.blockDelayRefresh();
    engine.clearDelay();
    engine.clearReverb();
    engine.setLimiterSidechain(0);
    if (sampleRecorder.recorderConfig.source != cSampleRecorder::sourceTypeUsb)
    {
        Sgtl5000* codec = TrackerImpl::getInstance()->getPlatform()->getCodecAudio();
        TrackerImpl::getInstance()->getPlatform()->getRadio()->enableLineInput(false);
        codec->setInputType(Sgtl5000::InputType::kLineIn);
        codec->setLineInLevel(sampleRecorder.recorderConfig.gainLineIn * 15 / 100);
    }
    for (int b = interfaceButtonParams; b <= interfaceButtonSong; b++)
        ip->setButtonObj(b, buttonPress, functSwitchModule);
    ip->setButtonObj(interfaceButtonPattern, buttonPress, functSwitchModule);
    for (int b = 0; b < 8; b++)
        ip->setButtonObj(interfaceButton0 + b, functButton);
    ip->setButtonObj(interfaceButtonLeft, buttonPress, functLeft);
    ip->setButtonObj(interfaceButtonRight, buttonPress, functRight);
    ip->setButtonObj(interfaceButtonUp, buttonPress, functUp);
    ip->setButtonObj(interfaceButtonDown, buttonPress, functDown);
    ip->setPotObj(interfacePot0, functJog);
    showPage();
}

void cAutoSampler::stop()
{
    moduleRefresh = 0;
    keyUp();
    if (recorder.isRecordingActive())
        recorder.stop();
    step = Step::kSetUp;
    engine.unblockDelayRefresh();
    engine.unblockAllNoteOn();
    engine.resetLimiter();
    engine.setInputConfigOutsideRecorderInterfaceModule();
    sequencer.setSynthMute(Sequencer::MuteState::kUnmuted);
    if (memoryUsed) // taken off the screen in the middle
        memoryUsed = !newFileManager.reloadSamplesFromWorkspace();
}

void cAutoSampler::initDisplayControls()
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

void cAutoSampler::showPage()
{
    titleBar->show(true);
    snprintf(s.title, sizeof(s.title), "Record a Synthesiser");
    titleBar->setTitle(s.title);
    s.more.dotIndicator.current = page;
    for (int i = 0; i < 8; i++)
    {
        display.setControlText(label[i], isBusy() ? (i == 6 ? "Stop" : "") : kNames[page][i]);
        display.setControlStyle2(label[i], controlStyleCenterX | controlStyleCenterY | controlStyleFont3);
        display.setControlValue(label[i], isBusy() ? i == 6 : kNames[page][i][0] != 0);
        display.setControlShow(label[i]);
    }
    if (!isBusy())
    {
        display.setAddControlStyle(label[7], controlStyleSpecialFx2);
        display.setControlData(label[7], &s.more);
        display.setControlColors(label[7], display.getTheme().moreButtonColors);
    }
    display.setControlValue(background, 127);
    display.setControlShow(background);
    display.refreshControl(background);
    display.setControlShow(frame);
    wantRefresh = true;
}

void cAutoSampler::showValues()
{
    const auto set = [](int k, const char* format, auto... args) { snprintf(s.value[k], sizeof(s.value[k]), format, args...); };
    const auto say = [](int k, const char* format, auto... args) { snprintf(s.line[k], sizeof(s.line[k]), format, args...); };
    for (auto& v : s.value)
        v[0] = 0;
    for (auto& l : s.line)
        l[0] = 0;
    if (isBusy())
    {
        const char* const a = mtNotes[plan.note(std::min<int>(take, plan.takes() - 1))];
        say(0, "%d of %d", std::min(take + 1, plan.takes()), plan.takes());
        if (step == Step::kLoading)
            say(1, "Loading the samples");
        else if (plan.layers > 1)
            say(1, "%s, velocity %d", a, plan.velocity(take));
        else
            say(1, "%s", a);
        if (tooLoud)
            say(2, "Too loud: turn the synthesiser down");
        else if (silent > 0)
            say(2, "%d not heard", silent);
        say(3, stopAsked ? "Stopping after this one" : "Stop keeps what is recorded");
    }
    else
    {
        if (page == 0)
        {
            set(0, "%s", mtNotes[plan.low]);
            set(1, "%s", mtNotes[plan.high]);
            plan.every == 12 ? set(2, "octave") : plan.every == 1 ? set(2, "semitone") : set(2, "%d semit.", plan.every);
            set(3, "%d", plan.layers);
            set(4, "%d", plan.channel);
        }
        else
        {
            set(0, "%d.%d s", plan.hold / 10, plan.hold % 10);
            set(1, "%d.%d s", plan.tail / 10, plan.tail % 10);
            set(2, plan.loop ? "On" : "Off");
            set(3, plan.stereo ? "On" : "Off");
        }
        int from = 0;
        const int places = freePlaces(from), takes = plan.takes();
        const uint32_t need = plan.bytes() / 104858, free = freeMemory() / 104858; // tenths of a megabyte
        takes > kMostTakes ? say(0, "%d samples: 16 are the most", takes) : say(0, "%d samples, %d:%02d minutes at most", takes, plan.seconds() / 60, plan.seconds() % 60);
        places < takes ? say(1, "Only %d free instruments in a row", places) : say(1, "into instruments %d to %d", from + 1, from + takes);
        say(2, need > free ? "Up to %d.%d MB: %d.%d MB are free" : "up to %d.%d MB, %d.%d MB are free", (int)need / 10, (int)need % 10, (int)free / 10, (int)free % 10);
        say(3, "%s, MIDI notes out on channel %d", kindOfSource(), plan.channel);
    }
    for (int k = 0; k < 7; k++)
    {
        display.setControlText2(label[k], s.value[k]);
        display.refreshControl(label[k]);
    }
    display.refreshControl(label[7]);
    for (int k = 0; k < 4; k++)
    {
        display.setControlText(text[k], s.line[k]);
        display.setControlShow(text[k]);
        display.refreshControl(text[k]);
    }
    display.setControlValue(frame, isBusy() ? 6 : selected[page]);
    display.refreshControl(frame);
}

void cAutoSampler::move(int by)
{
    if (isBusy())
        return;
    selected[page] = (uint8_t)((selected[page] + 8 + by) % 8);
    wantRefresh = true;
}

void cAutoSampler::turn(int value)
{
    if (isBusy() || value == 0)
        return;
    const auto to = [value](uint8_t& what, int low, int high) { what = (uint8_t)std::clamp<int>(what + value, low, high); };
    if (page == 0)
        switch (selected[0])
        {
            case 0: to(plan.low, 12, plan.high); break;
            case 1: to(plan.high, plan.low, 120); break;
            case 2: to(plan.every, 1, 24); break;
            case 3: to(plan.layers, 1, 4); break;
            case 4: to(plan.channel, 1, 16); break;
            default: break;
        }
    else
        switch (selected[1])
        {
            case 0: to(plan.hold, 2, 100); break;
            case 1: to(plan.tail, 2, 100); break;
            case 2: plan.loop = value > 0; break;
            case 3: plan.stereo = value > 0; break;
            default: break;
        }
    wantRefresh = true;
}

void cAutoSampler::press(int button)
{
    if (isBusy())
    {
        if (button == 6 && step != Step::kLoading)
            stopAsked = true;
        wantRefresh = true;
        return;
    }
    if (button == 7)
    {
        page ^= 1;
        return showPage();
    }
    selected[page] = (uint8_t)button;
    if (button == 6 && page == 0)
        return begin();
    if (button == 6)
    {
        eventFunct(eventActivateZones, this, 0, 0);
        return;
    }
    wantRefresh = true;
}

void cAutoSampler::tryNote(bool on)
{
    if (isBusy())
        return;
    keyUp();
    if (on)
    {
        sounding = (uint8_t)plan.low;
        sendMidiNoteOn(sounding, 127, plan.channel, false);
    }
}

void cAutoSampler::keyUp()
{
    if (sounding != 255)
        sendMidiNoteOff(sounding, 0, plan.channel, false);
    sounding = 255;
}

// ---------------------------------------------------------------- recording

int cAutoSampler::freePlaces(int& from) const
{
    // behind the chosen instrument first, else the longest row
    int best = 0;
    from = 0;
    const int wanted = std::min<int>(mtProject.values.lastUsedInstrument, kSampleInstrumentsCount - 1);
    for (int i = 0; i < kSampleInstrumentsCount;)
    {
        int n = 0;
        while (i + n < kSampleInstrumentsCount && mtProject.instrument[i + n].isActive == 0)
            n++;
        if (n > 0 && wanted >= i && wanted < i + n && i + n - wanted >= plan.takes())
            return from = wanted, i + n - wanted;
        if (n > best)
            best = n, from = i;
        i += n + 1;
    }
    return best;
}

uint32_t cAutoSampler::freeMemory() const
{
    const uint32_t used = newFileManager.getSampleMemorySize(0, kSampleInstrumentsCount - 1);
    return used < SAMPLE_MEMORY_SIZE ? SAMPLE_MEMORY_SIZE - used : 0;
}

Audio cAutoSampler::audio() const { return { recorder.getAddress(AudioInput::InputChannels::kLeft), recorder.getAddress(AudioInput::InputChannels::kRight), recorder.getLength() }; }

void cAutoSampler::begin()
{
    int from = 0;
    const int places = freePlaces(from), takes = plan.takes();
    const char* why = nullptr;
    if (takes > kMostTakes)
        why = "16 samples are the most. Use a larger Every";
    else if (places < takes)
        why = "Not enough free instruments in a row";
    else if (plan.bytes() > freeMemory())
        why = "Not enough memory: shorter Hold, or mono";
    else if (sampleRecorder.recorderConfig.source != cSampleRecorder::sourceTypeUsb && sampleRecorder.recorderConfig.source != cSampleRecorder::sourceTypeLineIn)
        why = "Choose Line In or USB in the Sample Recorder";
    else if (newFileManager.getStatus() != fmIdle || newFileManager.getCurrentOperation() != fmNoOperation)
        why = "The card is busy. Try again in a moment";
    if (why != nullptr)
        return mtPopups.show(0, "Can't record yet", why);
    // A folder of its own, never one that is there
    FileSystem* fs = newFileManager.getFileSystem();
    for (const char* f : { "Samples", kFolder })
        if (!fs->exists(f))
            fs->mkdir(0, f);
    for (number = 1; number < 255; number++)
    {
        snprintf(s.folder, sizeof(s.folder), "%s/Synth %d", kFolder, number);
        if (!fs->exists(s.folder))
            break;
    }
    if (number == 255)
        return mtPopups.show(0, "Can't record yet", "Tidy up Samples/Multisamples first");
    fs->mkdir(0, s.folder);
    if (!fs->exists(s.folder))
        return mtPopups.show(0, "Can't record yet", "The card can't be written");
    first = (uint8_t)from;
    take = done = silent = 0;
    stopAsked = tooLoud = false;
    recorder.setFullMemoryCallback([] {}); // it stops by itself: seen in update()
    nextTake();
    showPage();
}

void cAutoSampler::nextTake()
{
    memoryUsed = true; // the project's samples are read again at the end
    Recorder::Config c;
    c.destinationBufferAddress = externalRamSampleMemory;
    c.destinationBufferSize = std::min<uint32_t>(SAMPLE_MEMORY_SIZE, (uint32_t)(plan.hold + plan.tail + 10) * (kRate / 10) * (plan.stereo ? 4u : 2u));
    c.destinationChannels = plan.stereo ? 2 : 1;
    c.sourceChannels = 2;
    c.source = sampleRecorder.recorderConfig.source == cSampleRecorder::sourceTypeUsb ? Recorder::Config::Source::kUsb : Recorder::Config::Source::kI2s;
    recorder.setConfig(c);
    recorder.record();
    step = Step::kQuiet;
    since = 0;
    wantRefresh = true;
}

void cAutoSampler::takeDone()
{
    keyUp();
    if (recorder.isRecordingActive())
        recorder.stop();
    Audio a = audio();
    const Cut cut = trim(a, kQuiet);
    loop = Loop();
    if (!cut.heard)
    {
        silent++;
        take++;
        if (done == 0 && silent >= 2)
            return finish("Nothing heard: cable, channel, level?");
        return take >= plan.takes() || stopAsked ? finish(nullptr) : nextTake();
    }
    tooLoud |= cut.loudest >= 32700;
    uint32_t to = cut.to;
    const uint32_t up = std::min(a.length, (uint32_t)(kQuietMs + plan.hold * 100u) * (kRate / 1000)); // when the key went up
    if (plan.loop && up > cut.from + kRate / 4)
        to = std::min(a.length, up);
    // crop() counts in 65,535ths: what it made is what counts from here on
    recorder.crop((uint16_t)((uint64_t)cut.from * 65535u / a.length), (uint16_t)std::min<uint64_t>(65535u, (uint64_t)to * 65535u / a.length + 1));
    a = audio();
    if (plan.loop)
    {
        loop = makeLoop(a, a.length * 2 / 5, a.length - 128);
        if (loop.found) // nothing behind the loop is ever played
        {
            const uint32_t end = std::min(a.length, place(loop.to, a.length) + 200);
            fadeOut({ a.left, a.right, a.length }, std::min<uint32_t>(a.length - end, 64));
        }
    }
    if (!loop.found)
        fadeOut(a, kRate / 200);
    step = Step::kWaiting;
    since = 0;
}

bool cAutoSampler::save()
{
    char n[8];
    noteName(n, plan.note(take));
    plan.layers > 1 ? snprintf(s.name, sizeof(s.name), "Synth %d %s v%d", number, n, take % plan.layers + 1) : snprintf(s.name, sizeof(s.name), "Synth %d %s", number, n);
    const Audio a = audio();
    return newFileManager.saveRecordedSound(s.folder, s.name, (int8_t)(first + done), a.left, a.right, a.length);
}

void cAutoSampler::saved()
{
    const int slot = first + done;
    strInstrument& in = mtProject.instrument[slot];
    if (loop.found)
    {
        in.playMode = playModeLoopForward;
        in.startPoint = 0;
        in.loopPoint1 = loop.from;
        in.loopPoint2 = loop.to;
        in.endPoint = MAX_16BIT;
        in.envelope[envAmp].release = 300;
    }
    newFileManager.setInstrumentStructChanged((uint8_t)slot);
    s.source[done] = { (uint8_t)slot, (uint8_t)plan.note(take) };
    done++;
    take++;
    take >= plan.takes() || stopAsked ? finish(nullptr) : nextTake();
}

// The samples of the project are read again, the new ones with them
void cAutoSampler::finish(const char* why)
{
    keyUp();
    if (recorder.isRecordingActive())
        recorder.stop();
    if (done > 0)
    {
        key_zones::set(first, done > 1 ? key_zones::build(s.source, done) : key_zones::Map{});
        key_zone_store::changed();
        mtProject.values.lastUsedInstrument = first;
        snprintf(s.said[0], sizeof(s.said[0]), "%d samples, instrument %d", done, first + 1);
        why != nullptr ? snprintf(s.said[1], sizeof(s.said[1]), "%s", why)
        : silent > 0   ? snprintf(s.said[1], sizeof(s.said[1]), "%d notes were not heard", silent)
        : tooLoud      ? snprintf(s.said[1], sizeof(s.said[1]), "Some are too loud: they distort")
                       : snprintf(s.said[1], sizeof(s.said[1]), "Files: Multisamples, Synth %d", number);
    }
    else
    {
        snprintf(s.said[0], sizeof(s.said[0]), "Nothing was recorded");
        snprintf(s.said[1], sizeof(s.said[1]), "%s", why != nullptr ? why : "The project is as it was");
        newFileManager.getFileSystem()->removeDirWithFiles(s.folder); // empty
    }
    step = Step::kLoading;
    since = 0;
    wantRefresh = true;
}

void cAutoSampler::update()
{
    const uint8_t status = newFileManager.getStatus();
    switch (step)
    {
        case Step::kSetUp: break;
        case Step::kQuiet:
            if (since >= kQuietMs)
            {
                sounding = (uint8_t)plan.note(take);
                sendMidiNoteOn(sounding, (uint8_t)plan.velocity(take), plan.channel, false);
                step = Step::kHeld;
                since = 0;
            }
            break;
        case Step::kHeld:
            if (since >= plan.hold * 100u || !recorder.isRecordingActive())
            {
                keyUp();
                step = Step::kTail;
                since = 0;
                wantRefresh = true;
            }
            break;
        case Step::kTail:
        {
            // With a loop only so long that the next note doesn't hear this one
            static uint32_t looked = 0;
            const Audio a = audio();
            if (since < 20)
                looked = 0;
            const bool look = since / 100 != looked;
            looked = since / 100;
            if (!recorder.isRecordingActive() || since >= plan.tail * 100u || (look && since > 250 && isOver(a, humOf(a, kQuiet))))
                takeDone();
            break;
        }
        case Step::kWaiting:
            if (status == fmIdle && newFileManager.getCurrentOperation() == fmNoOperation)
            {
                if (save())
                    step = Step::kSaving;
                else
                    finish("The card can't be written");
            }
            else if (since > 8000)
                finish("The card stays busy");
            break;
        case Step::kSaving:
            if (status == fmSaveRecordedSoundEnd)
            {
                newFileManager.clearStatus();
                // The recorder's own saving doesn't look whether the card took it
                char path[sizeof(s.folder) + sizeof(s.name) + 8];
                snprintf(path, sizeof(path), "%s/%s.wav", s.folder, s.name);
                FileSystem* fs = newFileManager.getFileSystem();
                const uint32_t want = recorder.getLength() * (plan.stereo ? 4u : 2u) + 44u;
                if (!fs->exists(path) || fs->getFileSize(path) != want)
                {
                    mtProject.instrument[first + done].isActive = 0;
                    newFileManager.setInstrumentStructChanged((uint8_t)(first + done));
                    finish("The card is full");
                }
                else
                    saved();
            }
            else if (status >= fmError && status != fmSavingImportingRecordedSound)
            {
                newFileManager.clearStatus();
                mtProject.instrument[first + done].isActive = 0;
                finish("The card is full or faulty");
            }
            break;
        case Step::kLoading:
            if (memoryUsed)
            {
                if (status == fmIdle && newFileManager.getCurrentOperation() == fmNoOperation && newFileManager.reloadSamplesFromWorkspace())
                    memoryUsed = false;
            }
            else if (status == fmReloadSamplesEnd || status >= fmError || (status == fmIdle && since > 3000))
            {
                newFileManager.clearStatus();
                step = Step::kSetUp;
                mtPopups.show(0, s.said[0], s.said[1]);
                if (done > 0)
                {
                    eventFunct(eventActivateZones, this, 0, 0);
                    return;
                }
                showPage();
            }
            break;
    }
    if (wantRefresh)
    {
        wantRefresh = false;
        showValues();
        display.synchronizeRefresh();
    }
}
#endif
