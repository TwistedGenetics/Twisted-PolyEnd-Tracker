#include "breakLab.h"
#include "MoreSlices.h"
#include "breakLabMemory.h"

#include "core/graphicProcessing.h"
#include "core/interface.h"
#include "core/interfaceMenuPopup.h"
#include "core/interfacePopups.h"
#include "patternEditor/patternEditor.h"
#include "samplePlayback/samplePlayback.h"

#include "VoiceStreamManager.h"
#include "breakDrums.h"
#include "breakLayer.h"
#include "mtEffectAkaizer.h"
#include "sliceShape.h"
#include "fileManager.h"
#include "mtAudioEngine.h"
#include "mtPadBoard.h"
#include "padToBeatNoteConverter.h"
#include "mtPadsBacklight.h"
#include "mtSequencer.h"

#include <algorithm>
#include <cr_section_macros.h>
#include <cstdio>
#include <cstring>
#include <new>

using namespace breaklab;

extern int16_t* externalRamEffectsBuff;

cBreakLab breakLab;

static_assert(kMaxSlices == MAX_SLICE_NUMBER, "Break Lab fills an instrument's slices");
static_assert(sizeof(Plan::slice) >= Sequencer::MAXSTEP + 1, "Break Lab plans a whole pattern");

namespace
{
constexpr uint32_t kMaxLength = EDIT_BUFF_SIZE / 2; // samples, as the Sample Editor
constexpr uint32_t kClosest = 64;                   // samples between two markers
constexpr int kAllSource = 99;                      // the voice that plays the whole break: no pad has this number

const uint8_t kCuts[] = { 0, 4, 8, 16, 32, 64 }; // 0: at the hits
constexpr int kCutsCount = sizeof(kCuts);

// Kept while the Tracker is on, so that going back to the same sample continues where it was left.
struct Session
{
    Slices slices;
    Plan plan;
    strSlicePoints points;
    strZoomParams zoom;
    strFrameData frame;
    strLabelData more;
    uint32_t length, hash, renderedTo;
    int16_t instrument;
    bool stereo, saveNext;
    // TG-155
    uint16_t cycle;       // of the stretch, in samples
    bool keepTime;        // every hit stays in its place
    int8_t only;          // the hit that is being made to be heard (-1: the whole break)
    uint8_t voice;        // that will play it
    uint32_t outLength;   // of what was made
    Slices undo;          // before Reset or To All
    uint8_t undoButton;   // the button that brings it back (0: none)
    uint8_t cut, sensitivity, fade, beats, slice, quantise;
    uint8_t firstPad;     // the slice on the first pad
    float foundBpm;
    // TG-014, 030
    DrumSound drum[kMaxSlices];
    uint32_t drumFrom[kMaxSlices], drumTo[kMaxSlices]; // where each was listened to
    uint8_t drumKind[kMaxSlices];                      // with those chosen by hand
    uint8_t beatStyle, beatTake;
    char value[8][16];
    char panel[4][24];
    char message[3][40];
    // Keep Slices: what the instrument had before, so that pressing it again puts it back
    struct Before
    {
        uint16_t slices[MAX_SLICE_NUMBER], kept[MAX_SLICE_NUMBER];
        uint8_t sliceNumber, selectedSlice, playMode, keptNumber;
        bool valid;
    } before;
};
// Plain memory: a constructor would write to external RAM before main() has switched it on (IR-013)
__NOINIT(EXTERNAL_RAM) alignas(Session) uint8_t sessionMemory[sizeof(Session)];
Session& s = reinterpret_cast<Session&>(sessionMemory);
Renderer renderer[strSampleMemory::Channel::kCount];
__NOINIT(EXTERNAL_RAM) alignas(ShapedBreak) uint8_t shapedMemory[sizeof(ShapedBreak)]; // as the session above
ShapedBreak& shaped = reinterpret_cast<ShapedBreak&>(shapedMemory);
// The shape of the stretch's grains lies behind the longest break that can be made, which is shorter by as much
constexpr uint32_t kWindowSamples = ShapedBreak::kWindow * sizeof(double) / sizeof(int16_t);
constexpr uint32_t kMaxShaped = (kMaxLength - kWindowSamples) & ~7u;
bool sessionValid = false;

// TG-025: the instrument whose hits are laid under these. As the groove below it stays when another sample is opened
constexpr uint8_t kLayerOff = 0, kLayerUnder = 1, kLayerInstead = 2;
struct Layer
{
    LayerHits hits;
    LayerMix mix;
    DrumSound sound[kMaxSlices]; // of its hits
    uint32_t hash, markers; // what the hits were found in
    int8_t instrument;      // below 0: off
    int8_t listened;        // the instrument the hits are of
    int8_t level;           // dB
    uint8_t on[4];          // by drum, as DrumSound: kLayerOff, kLayerUnder or kLayerInstead
    bool usable, stereo;
    int8_t at, last;        // the hit that is being laid under
    bool mixing, byShaped; // made by `shaped`: it knows the places
    uint32_t start; // where the slice begins in what was made (UINT32_MAX: the whole break was made)
    uint32_t outAt; // where this hit goes
    uint32_t clipped;
    int16_t block[2][LayerMix::kRead];
};
__NOINIT(EXTERNAL_RAM) alignas(Layer) uint8_t layerMemory[sizeof(Layer)];
Layer& layer = reinterpret_cast<Layer&>(layerMemory);
bool layerThere = false;

// TG-026, 027: stays when another sample is opened, so the feel of one break can go to any pattern
Groove groove;
bool grooveValid = false;
uint8_t grooveAmount = 100;
bool grooveAll = false;

// A mono sample, and any sample on the Original Tracker, has one buffer for both channels
int16_t* source(int channel) { return externalRamEffectsBuff + (s.stereo ? channel : 0) * EDIT_BUFF_SIZE; }
int16_t* rendered(int channel) { return source(channel) + EDIT_BUFF_SIZE / 2; }

// of the sample's own values: half, when it was imported so (played an octave down)
float sampleRate() { return (float)akaizer::SampleRate(AUDIO_SAMPLE_RATE_EXACT, mtProject.instrument[s.instrument].tuneResample).rate; }
int inMs(uint32_t frames) { return (int)(frames * 1000.0 / (double)sampleRate()); }

uint32_t fadeSamples() { return s.fade * 44 >> (mtProject.instrument[s.instrument].tuneResample <= -12 ? 1 : 0); }
uint32_t sliceEnd(int i) { return i + 1 < s.slices.count ? s.slices.position[i + 1] : s.length; }

// The sample itself lies where its copy would go
bool reachesBuffers(int i)
{
    const strSampleMemory& memory = mtProject.sampleMemory[i];
    const uint32_t frames = memory.isStreamed ? memory.ramFrames : mtProject.instrument[i].sample.length;
    for (const int16_t* start : memory.address)
        if (start != nullptr && start + frames > externalRamEffectsBuff)
            return true;
    return false;
}

void say(const char* a, const char* b = nullptr);

bool layerOn() { return layer.instrument >= 0 && layer.instrument != s.instrument; }

// Finds the hits of the other sample, unless they are known. Uses the place where a break is made
bool layerReady()
{
    if (!layerOn())
        return false;
    const int i = layer.instrument;
    const strInstrument& instrument = mtProject.instrument[i];
    uint32_t markers = instrument.sliceNumber;
    for (int k = 0; k < instrument.sliceNumber && k < kMaxSlices; k++)
        markers = markers * 16777619u ^ sliceAt(instrument, k);
    if (layer.listened == i && layer.hash == mtProject.sampleMemory[i].sampleHash && layer.markers == markers)
        return layer.usable;
    layer.listened = (int8_t)i;
    layer.hash = mtProject.sampleMemory[i].sampleHash;
    layer.markers = markers;
    layer.usable = false;
    layer.hits.count = 0;
    if (!instrument.isActive || instrument.sample.type != mtSampleTypeWaveFile || instrument.sample.length < 200 || reachesBuffers(i))
        return false;
    layer.stereo = SAMPLE_CHANNELS == 2 && newFileManager.isInstrumentStereo(i);
    const uint32_t length = instrument.sample.length;
    const int count = std::min<int>(instrument.sliceNumber, kMaxSlices);
    LayerHits& h = layer.hits;
    h.any = count == 0;
    for (int k = 0; k < count; k++)
    {
        const uint32_t from = fromInstrument(sliceAt(instrument, k), length);
        const uint32_t to = k + 1 < count ? fromInstrument(sliceAt(instrument, k + 1), length) : length;
        if (to <= from + kClosest || to > length)
            continue;
        h.from[h.count] = from;
        h.to[h.count++] = to;
    }
    if (h.any)
    {
        h.from[0] = 0;
        h.to[0] = length;
        h.count = 1;
    }
    const float rate = (float)akaizer::SampleRate(AUDIO_SAMPLE_RATE_EXACT, instrument.tuneResample).rate;
    mtPadBoard.releaseAllInstruments();
    for (int k = 0; k < h.count; k++)
    {
        const uint32_t n = std::min<uint32_t>(h.to[k] - h.from[k], (uint32_t)(rate * 0.08f) + 1);
        const uint32_t before = std::min<uint32_t>(h.from[k], (uint32_t)(rate * 0.02f));
        if (!voiceStreamManager.readInstrumentFramesBlocking(i, 0, h.from[k] - before, before + n, rendered(0)))
            return false;
        layer.sound[k] = hearDrum(rendered(0) + before, n, before, rate);
    }
    nameDrums(layer.sound, h.count);
    for (int k = 0; k < h.count; k++)
        h.kind[k] = (uint8_t)layer.sound[k].kind;
    return layer.usable = h.count > 0;
}

// What was made gets its other hits. single: only that slice, which begins at `start`
void layerBegin(int single, uint32_t start, bool byShaped)
{
    layer.byShaped = byShaped;
    layer.clipped = 0;
    layer.mixing = false;
    layer.at = (int8_t)(single < 0 ? 0 : single);
    layer.last = (int8_t)(single < 0 ? s.slices.count - 1 : single);
    layer.start = start;
}

// True: all of them are there
bool layerStep(int blocks)
{
    if (!layerReady())
        return true;
    while (blocks > 0 && layer.at <= layer.last)
    {
        const int i = layer.at;
        if (!layer.mixing)
        {
            const Drum drum = (Drum)s.drumKind[i];
            int nth = 0;
            for (int k = 0; k < i; k++)
                nth += s.drumKind[k] == s.drumKind[i];
            const int hit = layer.on[(int)drum] ? layer.hits.pick(drum, nth) : -1;
            if (hit < 0)
            {
                layer.at++;
                continue;
            }
            const uint32_t room = layer.byShaped ? shaped.room(i) : sliceEnd(i) - s.slices.position[i];
            const uint32_t begin = layer.start != UINT32_MAX ? layer.start : layer.byShaped ? shaped.position(i) : s.slices.position[i];
            const int tunes = mtProject.instrument[layer.instrument].tuneResample - mtProject.instrument[s.instrument].tuneResample;
            layer.mix.start(layer.hits.from[hit], layer.hits.to[hit], room, tunes == 0 ? 1.0 : pow(2.0, tunes / 12.0), layer.level);
            layer.outAt = begin;
            layer.mixing = true;
            if (layer.on[(int)drum] == kLayerInstead)
                for (int c = 0; c < (s.stereo ? 2 : 1); c++)
                    takeOut(rendered(c) + begin, room);
        }
        if (layer.mix.done())
        {
            layer.mixing = false;
            layer.at++;
            continue;
        }
        uint32_t first, count;
        layer.mix.needs(first, count);
        for (int c = 0; c < (layer.stereo ? 2 : 1); c++)
            if (!voiceStreamManager.readInstrumentFramesBlocking(layer.instrument, c, first, count, layer.block[c]))
            {
                say("Can't read the layer's sample");
                layer.instrument = -1;
                return true;
            }
        if (layer.stereo && !s.stereo)
            for (uint32_t k = 0; k < count; k++)
                layer.block[0][k] = (int16_t)((layer.block[0][k] + layer.block[1][k]) / 2);
        for (int c = 0; c < (s.stereo ? 2 : 1); c++)
            layer.clipped += layer.mix.mix(rendered(c) + layer.outAt + layer.mix.at, layer.block[layer.stereo ? c : 0], first, count);
        layer.mix.next();
        blocks--;
    }
    return layer.at > layer.last;
}

void say(const char* a, const char* b)
{
    if (b != nullptr)
        mtPopups.show(0, a, b);
    else
        mtPopups.show(0, a);
}

const uint16_t kPlaces[8][4] = {
    { 1, 424, 98, 55 },   { 101, 424, 98, 55 }, { 201, 424, 98, 55 }, { 301, 424, 98, 55 },
    { 401, 424, 98, 55 }, { 501, 424, 98, 55 }, { 601, 424, 98, 55 }, { 701, 424, 98, 55 },
};
constexpr int kPages = 6;
constexpr int kStretchPage = 3, kSoundPage = 4, kLayerPage = 5;
constexpr int kStretch = kStretchPage * 8, kLength = kStretch + 1, kCycle = kStretch + 2, kKeepTime = kStretch + 3, kPlayHit = kStretch + 4,
              kResetHit = kStretch + 5, kResetAll = kStretch + 6;
constexpr int kPitch = kSoundPage * 8, kFilter = kPitch + 1, kBits = kPitch + 2, kAttack = kPitch + 3, kDecay = kPitch + 4,
              kToAll = kPitch + 5, kPlayHit2 = kPitch + 6;
const char* const kDrumNames[4] = { "Other", "Kick", "Snare", "Hat" };
const char* const kNames[kPages][8] = {
    { "Slice", "Move", "Cut By", "Sensitivity", "Gain", "Reverse", "Lock", "More" },
    { "Zoom", "Crossfade", "Tempo", "Timing", "To Pattern", "Keep Slices", "Save New", "More" },
    { "Get Groove", "Amount", "Tracks", "Apply", "Drum", "Beat", "Write Beat", "More" },
    { "Stretch", "Length", "Cycle", "Keep Time", "Play Slice", "Reset Slice", "Reset All", "More" },
    { "Pitch", "Filter", "Bits", "Attack", "Decay", "To All", "Play Slice", "More" },
    { "Layer", "Level", "Kicks", "Snares", "Hats", "Others", "Play Slice", "More" },
};
} // namespace

//======================================================================================================== buttons
static void functButton(uint8_t button, uint8_t state)
{
    if (state == buttonPress)
        breakLab.press(button - interfaceButton0);
}
static void functJog(int16_t value) { breakLab.turn(value); }
// With Shift 16 at once, which also takes the pads to the slices behind 48 and back (TG-013)
static void functLeft() { breakLab.selectSliceBy(breakLab.withShift() ? -16 : -1); }
static void functRight() { breakLab.selectSliceBy(breakLab.withShift() ? 16 : 1); }
static void functAdd() { breakLab.addSlice(); }
static void functRemove() { breakLab.removeSlice(); }
static void functPlay() { breakLab.playAll(); }
static void functPads(uint8_t pad, uint8_t state, int16_t)
{
    if (state == buttonPress)
    {
        padsBacklight.setFrontLayer(1, mtConfig.values.padsLightFront, pad);
        breakLab.playSlice(breakLab.firstPadSlice() + pad, pad);
    }
    else if (state == buttonRelease)
    {
        padsBacklight.setFrontLayer(0, 0, pad);
        breakLab.stopSound(pad);
    }
}
static void functMiniMiddle(uint8_t, uint8_t state)
{
    if (state == buttonPress)
        breakLab.playSlice(s.slice, kAllSource);
    else if (state == buttonRelease)
        breakLab.stopSound(kAllSource);
}
static void functMenu(uint8_t state)
{
    if (state == buttonPress)
        mtMenuPopup.showModulePopup(&breakLab);
    else if (state == buttonRelease)
        mtMenuPopup.hideModulePopup(&breakLab);
}
static void functSwitchModule(uint8_t button) { breakLab.leave(button); }

void cBreakLab::leave(uint8_t button)
{
    mtPadBoard.releaseAllInstruments();
    if (s.length > 0 && newFileManager.samplesReachEditBuffers())
    {
        if (!newFileManager.reloadSamplesFromWorkspace())
            return say("The card is busy, try again");
        job = Job::leaving; // other instruments' samples were where Break Lab worked: read them again first
        s.renderedTo = button;
        ip->blockAllInputs();
        refresh();
        return;
    }
    eventFunct(eventSwitchModule, this, &button, 0);
}

//======================================================================================================== start
bool cBreakLab::canOpen()
{
    const int i = mtProject.values.lastUsedInstrument;
    if (i >= kSampleInstrumentsCount || !mtProject.instrument[i].isActive ||
        mtProject.instrument[i].sample.type != mtSampleTypeWaveFile || mtProject.instrument[i].sample.length < 1000)
        say("Break Lab needs a sample");
    else if (mtProject.instrument[i].sample.length > kMaxLength)
        say("Sample too long for Break Lab", "44 seconds at most");
    else if (sequencer.getSeqState() != Sequencer::SEQ_STATE_STOP)
        say("Stop playback first");
    else if (newFileManager.getStatus() != fmIdle || newFileManager.getCurrentOperation() != fmNoOperation)
        say("The card is busy, try again");
    else if (reachesBuffers(i))
        say("Sample memory too full for Break Lab", "Load this sample as Stream");
    else
        return true;
    return false;
}

void cBreakLab::start(uint32_t)
{
    moduleRefresh = 1;
    job = Job::none;

    ip->unblockAllInputs();
    for (int b = interfaceButtonParams; b <= interfaceButtonSong; b++)
        ip->setButtonObj(b, buttonPress, functSwitchModule);
    ip->setButtonObj(interfaceButtonPattern, buttonPress, functSwitchModule);
    ip->setButtonObj(interfaceButtonMiniMenu, functMenu);
    for (int b = 0; b < 8; b++)
        ip->setButtonObj(interfaceButton0 + b, functButton);
    ip->setButtonObj(interfaceButtonLeft, buttonPress, functLeft);
    ip->setButtonObj(interfaceButtonRight, buttonPress, functRight);
    ip->setButtonObj(interfaceButtonInsert, buttonPress, functAdd);
    ip->setButtonObj(interfaceButtonDelete, buttonPress, functRemove);
    ip->setButtonObj(interfaceButtonPlay, buttonPress, functPlay);
    ip->setButtonObj(interfaceButtonMiniMiddle, functMiniMiddle);
    ip->setPotObj(interfacePot0, functJog);
    ip->setPadsGlobal(functPads);

    engine.blockDelayRefresh();
    engine.disableLineInImpact();

    const bool there = mtProject.values.lastUsedInstrument < kSampleInstrumentsCount;
    const int i = there ? mtProject.values.lastUsedInstrument : 0;
    const strInstrument& instrument = mtProject.instrument[i];
    const strSampleMemory& memory = mtProject.sampleMemory[i];
    const uint32_t length = std::min(instrument.sample.length, kMaxLength);

    const bool same = sessionValid && s.instrument == i && s.length == length && s.hash == memory.sampleHash;
    if (!same)
    {
        remember(); // the sample before, when Save New opened this one
        s.slices = Slices();
        s.zoom = strZoomParams();
        s.cut = 0;
        s.sensitivity = 50;
        s.fade = 2;
        s.beats = 0;
        s.slice = 0;
        s.firstPad = 0;
        s.quantise = 0;
        s.before.valid = false;
        s.cycle = kCycleDefault;
        s.keepTime = false;
        s.beatStyle = 0;
        s.beatTake = 0;
        s.instrument = i;
        s.length = length;
        s.hash = memory.sampleHash;
        // the markers the instrument has already
        for (int k = 0; k < instrument.sliceNumber && k < kMaxSlices; k++)
            s.slices.insert(fromInstrument(sliceAt(instrument, k), length), kClosest);
        recall();
    }
    if (!layerThere)
    {
        layerThere = true;
        new (layerMemory) Layer();
        layer.instrument = layer.listened = -1;
        layer.on[1] = layer.on[2] = kLayerUnder; // kicks and snares
    }
    s.points = strSlicePoints();
    s.points.kinds = s.drumKind;
    for (int k = 0; k < kMaxSlices; k++)
        s.drumFrom[k] = s.drumTo[k] = 0; // listen again
    s.renderedTo = 0;
    s.undoButton = 0;
    new (shapedMemory) ShapedBreak();
    s.foundBpm = 0.0f;
    s.saveNext = false;
    s.stereo = SAMPLE_CHANNELS == 2 && newFileManager.isInstrumentStereo(i);
    sessionValid = false; // until the sample is here

    bool loaded = there && instrument.isActive && instrument.sample.length <= kMaxLength && !reachesBuffers(i) &&
                  voiceStreamManager.readInstrumentFramesBlocking(i, 0, 0, length, source(0));
    if (loaded && s.stereo)
        loaded = voiceStreamManager.readInstrumentFramesBlocking(i, 1, 0, length, source(1));
    if (!loaded)
    {
        s.length = 0;
        s.slices = Slices();
        say("Can't read the sample");
    }
    else
    {
        sessionValid = true;
        twistedHitFinder.start(source(0), length);
        job = Job::listening;
    }
    showPage();
    refresh();
}

void cBreakLab::stop()
{
    moduleRefresh = 0;
    remember();
    mtPadBoard.releaseAllInstruments();
    padsBacklight.clearGlobalPads(1, 1, 1);
    engine.unblockDelayRefresh();
    engine.enableLineInImpact();
    engine.resetLimiter();
}

//======================================================================================================== screen
void cBreakLab::initDisplayControls()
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
    s.more.dotIndicator.count = kPages;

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
        l.x = 700;
        l.y = 50 + 90 * i;
        l.w = 196;
        l.h = 70;
        l.style = controlStyleCenterX | controlStyleCenterY | controlStyleFont4;
        panel[i] = display.createControl<cLabel>(&l);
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

    strControlProperties w;
    w.style = 0;
    w.colors = nullptr;
    w.x = 0;
    w.y = 75 + (300 - MAX_16BIT / 300) / 2;
    w.w = 600;
    w.h = MAX_16BIT / 300;
    w.data = &s.points;
    markers = display.createControl<cSlicePoints>(&w);
    cSamplePlayback::spectrum[0].init();
    w.data = &cSamplePlayback::spectrum[0];
    wave = display.createControl<cSpectrum>(&w);
}

void cBreakLab::showPage()
{
    titleBar->show(true);
    titleBar->setTitle("Break Lab");
    titleBar->showCurrentInstrumentOnRightLabel();
    mtPopups.hideInfoPopup();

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

    cSamplePlayback::spectrum[0].pointsLimit = strTrackerSpectrum::k300;
    display.setControlValue(background, 127);
    display.setControlShow(background);
    display.refreshControl(background);
    display.setControlShow(wave);
    display.setControlShow(markers);
    display.setControlValue(frame, selected[page]);
    display.setControlShow(frame);
    display.refreshControl(frame);
    wantRefresh = true;
}

void cBreakLab::refresh() { wantRefresh = true; }

void cBreakLab::drawWave()
{
    strSpectrumParams p;
    p.address = source(0);
    p.length = s.length;
    s.zoom.zoomPosition = s.slices.count > 0 ? toInstrument(s.slices.position[s.slice], s.length) : 0;
    GP.processSpectrum(&p, &s.zoom, &cSamplePlayback::spectrum[0]);
    display.refreshControl(wave);

    hearDrums();
    s.points.sliceCount = s.slices.count;
    s.points.selected = s.slice;
    for (int i = 0; i < s.slices.count; i++)
    {
        const int32_t at = toInstrument(s.slices.position[i], s.length);
        s.points.slice[i] = at >= s.zoom.zoomStart && at <= s.zoom.zoomEnd
                              ? (int16_t)((at - s.zoom.zoomStart) * 599 / std::max<int>(s.zoom.zoomWidth, 1))
                              : -1;
        s.points.isSliceZerocrossed[i] = false;
    }
    display.refreshControl(markers);
}

float cBreakLab::tempo() const
{
    return s.beats > 0 ? 60.0f * sampleRate() * s.beats / s.length : s.foundBpm;
}

void cBreakLab::showValues()
{
    const int i = s.slice;
    const bool any = s.slices.count > 0;
    const float bpm = tempo();
    const int bpm10 = (int)(bpm * 10.0f + 0.5f);
    auto value = [&](int k, const char* format, auto... args) { snprintf(s.value[k], sizeof(s.value[k]), format, args...); };

    for (auto& v : s.value)
        v[0] = 0;
    if (page == 0)
    {
        value(0, "%d", any ? i + 1 : 0);
        value(1, "%d ms", any ? inMs(s.slices.position[i]) : 0);
        s.cut < kCutsCount && kCuts[s.cut] > 0 ? value(2, kCuts[s.cut] > kMaxSlices ? "%d, hits" : "%d parts", kCuts[s.cut]) : value(2, "Hits");
        value(3, "%d", s.sensitivity);
        value(4, "%+d dB", any ? s.slices.gain[i] : 0);
        value(5, "%s", any && s.slices.reversed(i) ? "On" : "Off");
        value(6, "%s", any && s.slices.locked(i) ? "On" : "Off");
    }
    else if (page == kLayerPage)
    {
        const bool ready = layerReady();
        !layerOn() ? value(0, "Off") : value(0, ready ? "Instr. %d" : "%d: can't", layer.instrument + 1);
        value(1, "%+d dB", layer.level);
        const int order[4] = { 1, 2, 3, 0 };
        for (int k = 0; k < 4; k++)
        {
            const int found = ready ? layer.hits.of((Drum)order[k]) : 0;
            const uint8_t how = layer.on[order[k]];
            how == kLayerOff ? value(2 + k, "Off") : how == kLayerInstead ? value(2 + k, "Replace") : ready ? value(2 + k, "On, %d", found) : value(2 + k, "On");
        }
    }
    else if (page >= kStretchPage)
    {
        showShapeValues();
    }
    else if (page == 2)
    {
        grooveValid ? value(0, "%d hits", groove.hits) : value(0, "None");
        value(1, "%d %%", grooveAmount);
        const int track = cPatternEditor::trackerPattern.actualTrack;
        grooveAll ? value(2, "All") : value(2, "Track %d", track + 1);
        value(3, "Pattern %d", mtProject.values.actualPattern);
        value(4, any && s.slices.drum(i) ? "%s, set" : "%s", any ? kDrumNames[s.drumKind[i]] : "");
        value(5, "%s", kTemplates[s.beatStyle].name);
        value(6, "Track %d", track + 1);
    }
    else
    {
        const int zoom10 = (int)(s.zoom.zoomValue * 10.0f + 0.5f);
        value(0, "%d.%d x", zoom10 / 10, zoom10 % 10);
        value(1, "%d ms", s.fade);
        s.beats > 0 ? value(2, "%d beats", s.beats) : value(2, "Auto");
        value(3, "%s", s.quantise ? "1/16" : "Exact");
        display.setControlText(label[5], canUndoKeep() ? "Undo Keep" : kNames[1][5]);
    }
    for (int k = 0; k < 7; k++)
    {
        display.setControlText2(label[k], s.value[k]);
        display.refreshControl(label[k]);
    }
    display.refreshControl(label[7]);

    auto line = [&](int k, const char* format, auto... args) { snprintf(s.panel[k], sizeof(s.panel[k]), format, args...); };
    line(0, any ? "%d of %d" : "No slices", i + 1, s.slices.count);
    line(1, !any ? "" : s.slices.reversed(i) ? "%+d dB rev" : "%+d dB", any ? s.slices.gain[i] : 0);
    line(2, any && s.slices.locked(i) ? "%s, locked" : "%s", any ? kDrumNames[s.drumKind[i]] : "");
    if (job == Job::listening)
        line(3, "Listening");
    else if (job != Job::none)
        line(3, "%s", job == Job::saving ? "Saving" : "Working");
    else if (bpm10 > 0)
        line(3, "%d.%d BPM", bpm10 / 10, bpm10 % 10);
    else
        line(3, "No tempo");
    for (int k = 0; k < 4; k++)
    {
        display.setControlText(panel[k], s.panel[k]);
        display.setControlShow(panel[k]);
        display.refreshControl(panel[k]);
    }
}

//======================================================================================================== work in steps
void cBreakLab::update()
{
    if (job == Job::listening)
    {
        twistedHitFinder.step(256);
        if (twistedHitFinder.done())
        {
            job = Job::none;
            s.foundBpm = findTempo(twistedHitFinder, s.length, sampleRate()).bpm;
            if (s.slices.count == 0)
                cut();
            wantRefresh = true;
        }
    }
    else if (job == Job::rendering)
    {
        bool ready;
        if (s.slices.shaped())
        {
            shaped.step(4096);
            ready = shaped.done();
        }
        else
        {
            const uint32_t n = std::min<uint32_t>(8192, s.length - s.renderedTo);
            for (int c = 0; c < (s.stereo ? 2 : 1); c++)
                renderer[c].process(rendered(c) + s.renderedTo, s.renderedTo, n);
            s.renderedTo += n;
            ready = s.renderedTo >= s.length;
        }
        if (ready && layerStep(8))
        {
            job = Job::none;
            wantRefresh = true;
            if (s.saveNext)
                beginSave();
            else
            {
                playRendered();
                if (layerOn() && layer.clipped > 0)
                    say("Too loud in places with the layer", "Turn Level or Gain down");
            }
        }
    }
    else if (job == Job::saving)
    {
        updateSave();
    }
    else if (job == Job::leaving)
    {
        const auto status = newFileManager.getStatus();
        if (status == fmReloadSamplesEnd || status >= fmError)
        {
            newFileManager.clearStatus();
            ip->unblockAllInputs();
            job = Job::none;
            uint8_t button = (uint8_t)s.renderedTo;
            eventFunct(eventSwitchModule, this, &button, 0);
            return;
        }
    }

    if (wantRefresh)
    {
        wantRefresh = false;
        if (s.length > 0)
            drawWave();
        showValues();
        display.synchronizeRefresh();
    }
}

//======================================================================================================== kept with the project
#if TW_BREAK_MEMORY
static uint32_t instrumentMarkers()
{
    const strInstrument& instrument = mtProject.instrument[s.instrument];
    const int count = std::min<int>(instrument.sliceNumber, kMaxSlices);
    uint32_t h = 2166136261u; // as sum() over the 48 of before
    for (int i = 0; i < count; i++)
        for (const int b : { sliceAt(instrument, i) & 255, sliceAt(instrument, i) >> 8 })
            h = (h ^ static_cast<uint32_t>(b)) * 16777619u;
    return h + count;
}

void cBreakLab::remember()
{
    if (!sessionValid || s.length == 0)
        return;
    BreakLabMemory now = {}, before = {};
    now.id = BreakLabMemory::kId;
    now.hash = s.hash;
    now.length = s.length;
    now.markers = instrumentMarkers();
    now.cut = s.cut;
    now.sensitivity = s.sensitivity;
    now.fade = s.fade;
    now.beats = s.beats;
    now.quantise = s.quantise;
    now.slice = s.slice;
    now.count = s.slices.count;
    now.cycle = s.cycle;
    now.keepTime = s.keepTime;
    for (int i = 0; i < s.slices.count; i++)
    {
        now.position[i] = s.slices.position[i];
        now.gain[i] = s.slices.gain[i];
        now.flags[i] = s.slices.flags[i];
        now.shape[i] = s.slices.shape[i];
    }
    now.seal();
    if (before.read(s.instrument) && memcmp(&before, &now, sizeof(now)) == 0)
        return;
    if (now.write(s.instrument))
        newFileManager.setProjectStructChanged();
}

// Markers that were changed in Sample Playback meanwhile win: then only the slices that are still there get theirs back
void cBreakLab::recall()
{
    BreakLabMemory was;
    if (s.length == 0 || !was.read(s.instrument) || was.hash != s.hash || was.length != s.length)
        return;
    s.cut = was.cut < kCutsCount ? was.cut : 0;
    s.sensitivity = was.sensitivity;
    s.fade = was.fade;
    s.beats = was.beats;
    s.quantise = was.quantise != 0;
    s.cycle = (uint16_t)was.cycle;
    s.keepTime = was.keepTime != 0;
    if (was.markers == instrumentMarkers())
    {
        s.slices.count = was.count;
        memcpy(s.slices.position, was.position, sizeof(was.position));
        memcpy(s.slices.gain, was.gain, sizeof(was.gain));
        memcpy(s.slices.flags, was.flags, sizeof(was.flags));
        std::copy_n(was.shape, was.count, s.slices.shape);
        s.slice = was.slice < was.count ? was.slice : 0;
        return;
    }
    for (int i = 0; i < s.slices.count; i++)
        for (int k = 0; k < was.count; k++)
            if (std::max(s.slices.position[i], was.position[k]) - std::min(s.slices.position[i], was.position[k]) < kClosest)
            {
                s.slices.gain[i] = was.gain[k];
                s.slices.flags[i] = was.flags[k];
                s.slices.shape[i] = was.shape[k];
            }
}
#else
void cBreakLab::remember() {}
void cBreakLab::recall() {}
#endif

//======================================================================================================== slices
void cBreakLab::cut()
{
    if (busy() || s.length == 0)
        return;
    s.undoButton = 0;
    if (kCuts[s.cut] == 0)
        sliceHits(s.slices, twistedHitFinder, s.sensitivity);
    else
        sliceGrid(s.slices, twistedHitFinder, s.length, kCuts[s.cut]);
    s.slice = std::min<int>(s.slice, std::max(s.slices.count - 1, 0));
    refresh();
}

// one click of the jog, one hit; ten with Shift (TG-156)
bool cBreakLab::withShift() { return buttons->isButtonPressed(interfaceButtonShift); }

int cBreakLab::firstPadSlice()
{
    s.firstPad = PadToBeatNoteConverter::firstSlice(s.firstPad, s.slice, s.slices.count);
    return s.firstPad;
}

void cBreakLab::selectSliceBy(int steps) { selectSlice(s.slice + steps); }

void cBreakLab::selectSlice(int slice)
{
    s.slice = std::clamp<int>(slice, 0, std::max(s.slices.count - 1, 0));
    (void)firstPadSlice();
    refresh();
}

void cBreakLab::moveSlice(int value)
{
    if (s.slices.count == 0)
        return;
    s.undoButton = 0;
    const int i = s.slice;
    const int32_t step = std::max<int32_t>(1, (int32_t)(s.length / (600.0f * std::max(s.zoom.zoomValue, 1.0f))));
    const int64_t low = i > 0 ? (int64_t)s.slices.position[i - 1] + kClosest : 0;
    const int64_t high = (int64_t)sliceEnd(i) - kClosest;
    if (high < low)
        return;
    s.slices.position[i] = (uint32_t)std::clamp<int64_t>((int64_t)s.slices.position[i] + (int64_t)value * step, low, high);
    s.slices.flags[i] |= Slices::kLocked; // placed by hand: cutting again leaves it there
    refresh();
}

void cBreakLab::addSlice()
{
    if (busy() || s.length == 0)
        return;
    s.undoButton = 0;
    if (s.slices.count >= kMaxSlices)
    {
        say("64 slices is the most");
        return;
    }
    const uint32_t from = s.slices.count > 0 ? s.slices.position[s.slice] : 0;
    const uint32_t at = s.slices.count > 0 ? from + (sliceEnd(s.slice) - from) / 2 : 0;
    const bool first = s.slices.count == 0;
    if (s.slices.insert(at, kClosest))
    {
        s.slice += first ? 0 : 1;
        s.slices.flags[s.slice] |= Slices::kLocked;
        refresh();
    }
}

void cBreakLab::removeSlice()
{
    if (busy() || s.slices.count == 0)
        return;
    s.undoButton = 0;
    s.slices.remove(s.slice);
    selectSlice(s.slice > 0 ? s.slice - 1 : 0);
}

void cBreakLab::changeGain(int value)
{
    if (s.slices.count == 0)
        return;
    s.undoButton = 0;
    s.slices.gain[s.slice] = (int8_t)std::clamp(s.slices.gain[s.slice] + value, -24, 12);
    refresh();
}

void cBreakLab::changeTempo(int value)
{
    s.beats = (uint8_t)std::clamp(s.beats + value, 0, 128);
    refresh();
}

//======================================================================================================== buttons and jog
void cBreakLab::press(int button)
{
    if (busy())
        return;
    if (button == 7)
    {
        page = (uint8_t)((page + 1) % kPages);
        showPage();
        return;
    }
    if (s.length == 0)
        return;

    if (page == kLayerPage)
    {
        const int drum = button == 5 ? 0 : button - 1;
        if (button == 6)
        {
            if (s.slices.count > 0)
                playSlice(s.slice, kAllSource);
            return;
        }
        if (button >= 2)
            layer.on[drum] = (uint8_t)((layer.on[drum] + 1) % 3);
        else
        {
            selected[page] = (uint8_t)button;
            display.setControlValue(frame, button);
            display.refreshControl(frame);
        }
        refresh();
        return;
    }
    if (page >= kStretchPage)
    {
        if (!pressShape(page * 8 + button))
        {
            selected[page] = (uint8_t)button;
            display.setControlValue(frame, button);
            display.refreshControl(frame);
        }
        refresh();
        return;
    }
    if (page == 2 && button == 6)
        return writeTemplate();
    if (page == 2 && button == 0)
        getGroove();
    if (page == 2 && button == 2)
        grooveAll = !grooveAll;
    if (page == 2 && button == 3)
        return applyGroove();

    const bool any = s.slices.count > 0;
    const uint8_t flag = button == 5 ? Slices::kReversed : Slices::kLocked;
    if (page == 0 && button >= 5)
    {
        s.undoButton = 0;
        if (any)
            s.slices.flags[s.slice] ^= flag;
        refresh();
        return;
    }
    if (page == 1 && button == 4)
        return toPattern();
    if (page == 1 && button == 5)
    {
        if (canUndoKeep())
        {
            undoKeep();
            say("The instrument's own slices are back");
        }
        else if (keepSlices())
            say("Slices kept", s.slices.edited() || layerOn() ? "Save New for what you did to them" : nullptr);
        refresh();
        return;
    }
    if (page == 1 && button == 6)
        return saveAsNew();
    if (page == 1 && button == 3)
        s.quantise ^= 1;

    selected[page] = (uint8_t)button;
    display.setControlValue(frame, button);
    display.refreshControl(frame);
    refresh();
}

void cBreakLab::turn(int value)
{
    if (busy() || s.length == 0)
        return;
    const int what = page * 8 + selected[page];
    if (page == kLayerPage)
    {
        if (selected[page] == 1)
            layer.level = (int8_t)std::clamp(layer.level + value, -24, 12);
        else // the instruments with a sample of their own, and Off
        {
            const int by = value > 0 ? 1 : -1;
            int i = layer.instrument + by;
            while (i >= 0 && i < kSampleInstrumentsCount &&
                   (i == s.instrument || !mtProject.instrument[i].isActive || mtProject.instrument[i].sample.type != mtSampleTypeWaveFile))
                i += by;
            if (i < kSampleInstrumentsCount)
                layer.instrument = (int8_t)std::max(i, -1);
        }
        refresh();
        return;
    }
    if (page >= kStretchPage)
        return turnShape(what, value);
    switch (what)
    {
        case 0: selectSliceBy(twBrowseSteps((int16_t)value)); break;
        case 1: moveSlice(value); break;
        case 2:
            s.cut = (uint8_t)std::clamp(s.cut + (value > 0 ? 1 : -1), 0, kCutsCount - 1);
            cut();
            break;
        case 3:
            s.sensitivity = (uint8_t)std::clamp(s.sensitivity + value, 0, 100);
            s.cut = 0;
            cut();
            break;
        case 4: changeGain(value); break;
        case 8:
            GP.spectrumChangeZoom((int16_t)value, s.length, &s.zoom);
            refresh();
            break;
        case 9:
            s.fade = (uint8_t)std::clamp(s.fade + value, 0, 20);
            refresh();
            break;
        case 10: changeTempo(value); break;
        case 11:
            s.quantise = value > 0;
            refresh();
            break;
        case 17:
            grooveAmount = (uint8_t)std::clamp(grooveAmount + value, 0, 100);
            refresh();
            break;
        case 18:
            grooveAll = value > 0;
            refresh();
            break;
        case 20: changeDrum(value > 0 ? 1 : -1); break;
        case 21:
            s.beatStyle = (uint8_t)std::clamp<int>(s.beatStyle + twBrowseSteps((int16_t)value), 0, kTemplateCount - 1);
            s.beatTake = 0;
            refresh();
            break;
        default: break;
    }
}

//======================================================================================================== TG-155 single hits
void cBreakLab::showShapeValues()
{
    const bool any = s.slices.count > 0;
    const Shape h = any ? s.slices.shape[s.slice] : Shape();
    const SliceTime t = sliceTime(h, any ? sliceEnd(s.slice) - s.slices.position[s.slice] : 0, tempo(), sampleRate());
    auto value = [&](int k, const char* format, auto... args) { snprintf(s.value[k], sizeof(s.value[k]), format, args...); };
    if (page == kStretchPage)
    {
        value(0, "%d %%", (int)(t.percent + 0.5));
        value(1, "%s", kNoteLengths[h.length].name);
        value(2, "%d", s.cycle);
        value(3, "%s", s.keepTime ? "On" : "Off");
        value(4, "%d ms", inMs(t.frames));
        display.setControlText(label[5], s.undoButton == kResetHit ? "Undo Reset" : kNames[page][5]);
        display.setControlText(label[6], s.undoButton == kResetAll ? "Undo Reset" : kNames[page][6]);
        return;
    }
    value(0, h.pitch ? "%+d" : "%d", h.pitch);
    h.filter == 0 ? value(1, "Off") : value(1, "%s %d", h.filter < 0 ? "Low" : "High", h.filter < 0 ? -h.filter : h.filter);
    h.bits == 16 ? value(2, "Off") : value(2, "%d bit", h.bits);
    value(3, "%d ms", h.attack);
    h.decay == 0 ? value(4, "Off") : value(4, "%d %%", h.decay);
    value(6, "%d ms", inMs(t.frames));
    display.setControlText(label[5], s.undoButton == kToAll ? "Undo To All" : kNames[page][5]);
}

// True: the button did something. False: the jog now turns its value
bool cBreakLab::pressShape(int what)
{
    const bool any = s.slices.count > 0;
    if (what == kKeepTime)
    {
        s.keepTime = !s.keepTime;
        return true;
    }
    if (what == kPlayHit || what == kPlayHit2)
    {
        if (any)
            playSlice(s.slice, kAllSource);
        return true;
    }
    if (what != kResetHit && what != kResetAll && what != kToAll)
        return false;
    if (s.undoButton == what)
    {
        s.slices = s.undo;
        s.undoButton = 0;
        s.slice = std::min<int>(s.slice, std::max(s.slices.count - 1, 0));
        say("Back as it was");
        return true;
    }
    if (!any)
        return true;
    s.undo = s.slices;
    s.undoButton = (uint8_t)what;
    if (what == kToAll) // the sound, not the length: a hat rarely wants a snare's stretch
    {
        const Shape& h = s.slices.shape[s.slice];
        for (int i = 0; i < s.slices.count; i++)
        {
            Shape& to = s.slices.shape[i];
            to.pitch = h.pitch;
            to.filter = h.filter;
            to.bits = h.bits;
            to.attack = h.attack;
            to.decay = h.decay;
        }
        say("Pitch, filter, bits, attack and decay", "copied to every slice");
        return true;
    }
    for (int i = what == kResetAll ? 0 : s.slice; i < (what == kResetAll ? s.slices.count : s.slice + 1); i++)
    {
        s.slices.shape[i] = Shape();
        s.slices.gain[i] = 0;
        s.slices.flags[i] &= (uint8_t)~Slices::kReversed;
    }
    say(what == kResetAll ? "Every slice sounds as recorded" : "This slice sounds as recorded");
    return true;
}

void cBreakLab::turnShape(int what, int value)
{
    if (what == kCycle)
    {
        s.cycle = (uint16_t)std::clamp<int>(s.cycle + value * 10, kCycleMin, kCycleMax);
        return refresh();
    }
    if (s.slices.count == 0)
        return;
    Shape& h = s.slices.shape[s.slice];
    const Shape was = h;
    switch (what)
    {
        case kStretch:
            if (h.length > 0) // go on from the length that was chosen
                h.stretch = (uint16_t)std::clamp((int)(sliceTime(h, sliceEnd(s.slice) - s.slices.position[s.slice], tempo(), sampleRate()).percent + 0.5), kStretchMin, kStretchMax);
            h.length = 0;
            h.stretch = (uint16_t)std::clamp<int>(h.stretch + value, kStretchMin, kStretchMax);
            break;
        case kLength:
            if (tempo() <= 0.0f)
                return say("No steady tempo found", "Set Tempo to the number of beats");
            h.length = (uint8_t)std::clamp<int>(h.length + twBrowseSteps((int16_t)value), 0, kNoteLengthCount - 1);
            break;
        case kPitch: h.pitch = (int8_t)std::clamp<int>(h.pitch + value, -24, 24); break;
        case kFilter: h.filter = (int8_t)std::clamp<int>(h.filter + value, -100, 100); break;
        case kBits: h.bits = (uint8_t)std::clamp<int>(h.bits + value, 4, 16); break;
        case kAttack: h.attack = (uint8_t)std::clamp<int>(h.attack + value, 0, 100); break;
        case kDecay: h.decay = (uint8_t)std::clamp<int>(h.decay + value, 0, 100); break;
        default: return;
    }
    if (memcmp(&was, &h, sizeof(h)) != 0)
        s.undoButton = 0;
    refresh();
}

//======================================================================================================== sound
void cBreakLab::playSlice(int slice, int voice)
{
    if (busy() || slice >= s.slices.count)
        return;
    const uint32_t from = s.slices.position[slice], count = sliceEnd(slice) - from;
    int16_t *left = source(0), *right = source(1);
    const bool layered = layerReady();
    if (s.slices.shaped())
        mtPadBoard.releaseAllInstruments(); // one at a time: they are all made in the same place
    if (!s.slices.shape[slice].plain()) // it takes a moment to make: a short one now, a long one in steps
    {
        mtPadBoard.stopInstrument(voice);
        if (slice != s.slice)
            selectSlice(slice);
        s.voice = (uint8_t)voice;
        if (!beginShaped(slice))
            return;
        if (shaped.length() < 44100)
        {
            while (!shaped.done())
                shaped.step(44100);
            while (!layerStep(64))
                ;
            playRendered();
            return;
        }
        s.saveNext = false;
        job = Job::rendering;
        refresh();
        return;
    }
    if (s.slices.edited() || layered) // hear the slice as it will be saved
    {
        for (int c = 0; c < (s.stereo ? 2 : 1); c++)
        {
            renderer[c].start(source(c), s.length, s.slices, fadeSamples());
            renderer[c].process(rendered(c) + from, from, count);
        }
        layerBegin(slice, from, false);
        while (!layerStep(64))
            ;
        left = rendered(0);
        right = rendered(1);
    }
    mtPadBoard.stopInstrument(voice);
    mtPadBoard.startNoteWithoutInstrument(kC5Note + mtProject.instrument[s.instrument].tuneResample,
                                          { left + from, right + from },
                                          count,
                                          DEFAULT_INSTRUMENT_VOLUME,
                                          voice);
    if (slice != s.slice)
        selectSlice(slice);
}

void cBreakLab::stopSound(int voice) { mtPadBoard.stopInstrument(voice); }

void cBreakLab::playAll()
{
    if (busy() || s.length == 0)
        return;
    const int voice = mtPadBoard.getVoiceTakenByPad(kAllSource);
    if (voice >= 0 && instrumentPlayer[voice].getWaveStartAddressIfPlaying(0) != nullptr)
    {
        stopSound(kAllSource);
        return;
    }
    mtPadBoard.releaseAllInstruments();
    s.voice = kAllSource;
    if (s.slices.shaped() && !beginShaped(-1))
        return;
    beginBreak();
    s.saveNext = false;
    job = Job::rendering;
    refresh();
}

void cBreakLab::beginBreak()
{
    for (int c = 0; c < 2; c++)
        renderer[c].start(source(c), s.length, s.slices, fadeSamples());
    s.renderedTo = 0;
    layerReady();
    layerBegin(-1, UINT32_MAX, s.slices.shaped());
    if (!s.slices.shaped())
        s.outLength = s.length;
}

// TG-155: the whole break, or one hit of it, with what is done to each hit
bool cBreakLab::beginShaped(int only)
{
    layerReady();
    layerBegin(only, only < 0 ? UINT32_MAX : 0, true);
    int16_t* const out[2] = { rendered(0), rendered(1) };
    const ShapedBreak::Source from = { { source(0), source(1) }, s.stereo ? 2 : 1, s.length,    tempo(), sampleRate(),
                                       fadeSamples(),            s.cycle,          s.keepTime && only < 0, mtProject.instrument[s.instrument].tuneResample };
    s.outLength = 0;
    if (!shaped.start(from, s.slices, only, out, kMaxShaped, reinterpret_cast<double*>(rendered(0) + kMaxShaped)))
    {
        say("The new break would be too long", "44 seconds at most");
        return false;
    }
    s.outLength = shaped.length();
    return s.outLength > 0;
}

void cBreakLab::playRendered()
{
    mtPadBoard.startNoteWithoutInstrument(kC5Note + mtProject.instrument[s.instrument].tuneResample,
                                          { rendered(0), rendered(1) },
                                          s.outLength,
                                          DEFAULT_INSTRUMENT_VOLUME,
                                          s.voice);
}

//======================================================================================================== results
// The instrument still has the markers that Keep Slices or To Pattern gave it
bool cBreakLab::keptUnchanged() const
{
    const strInstrument& instrument = mtProject.instrument[s.instrument];
    if (!s.before.valid || instrument.sliceNumber != s.before.keptNumber)
        return false;
    for (int i = 0; i < s.before.keptNumber; i++)
        if (sliceAt(instrument, i) != s.before.kept[i])
            return false;
    return true;
}

// ... and there is nothing newer here to keep: the button undoes
bool cBreakLab::canUndoKeep() const
{
    if (!keptUnchanged() || s.slices.count != s.before.keptNumber)
        return false;
    for (int i = 0; i < s.slices.count; i++)
        if (toInstrument(s.slices.position[i], s.length) != s.before.kept[i])
            return false;
    return true;
}

void cBreakLab::undoKeep()
{
    strInstrument& instrument = mtProject.instrument[s.instrument];
    for (int i = 0; i < kMaxSlices; i++)
        sliceAt(instrument, i) = s.before.slices[i];
    instrument.sliceNumber = s.before.sliceNumber;
    instrument.selectedSlice = s.before.selectedSlice;
    instrument.playMode = s.before.playMode;
    s.before.valid = false;
    if (mtProject.sampleMemory[s.instrument].isStreamed)
        voiceStreamManager.refreshInstrumentSliceCache(s.instrument);
    newFileManager.setInstrumentStructChanged(s.instrument);
}

bool cBreakLab::keepSlices()
{
    if (s.slices.count == 0)
    {
        say("There are no slices");
        return false;
    }
    strInstrument& instrument = mtProject.instrument[s.instrument];
    Session::Before& b = s.before;
    if (!keptUnchanged()) // kept twice: undo still goes back to what was there before the first time
    {
        for (int i = 0; i < kMaxSlices; i++)
            b.slices[i] = sliceAt(instrument, i);
        b.sliceNumber = instrument.sliceNumber;
        b.selectedSlice = instrument.selectedSlice;
        b.playMode = instrument.playMode;
    }
    for (int i = 0; i < s.slices.count; i++)
        sliceAt(instrument, i) = toInstrument(s.slices.position[i], s.length);
    for (int i = 0; i < kMaxSlices; i++)
        b.kept[i] = sliceAt(instrument, i);
    b.keptNumber = s.slices.count;
    b.valid = true;
    MoreSlices::warn(instrument.sliceNumber, s.slices.count);
    instrument.sliceNumber = s.slices.count;
    instrument.selectedSlice = s.slice;
    if (instrument.playMode != playModeSlice)
        instrument.playMode = playModeBeatSlice;
    if (mtProject.sampleMemory[s.instrument].isStreamed)
        voiceStreamManager.refreshInstrumentSliceCache(s.instrument);
    newFileManager.setInstrumentStructChanged(s.instrument);
    return true;
}

// TG-028. A step that has anything in its note column already is left alone, and the pattern's own undo takes it back.
void cBreakLab::toPattern()
{
    const float bpm = tempo();
    const int track = cPatternEditor::trackerPattern.actualTrack;
    if (s.slices.edited() || layerOn())
        return say("Save New first", "What you did to the slices is only here");
    if (bpm <= 0.0f)
        return say("No steady tempo found", "Set Tempo to the number of beats");
    if (track < 0 || track >= kSampleTracks)
        return say("Choose track 1 to 8", "in the Pattern screen first");
    if (!keepSlices())
        return;
    mtProject.instrument[s.instrument].playMode = playModeBeatSlice; // the notes are Beat Slice notes

    auto& column = sequencer.getActualPattern()->track[track];
    s.plan.make(s.slices, source(0), s.length, bpm, sampleRate(), s.quantise, column.length + 1);
    newFileManager.storePatternUndoRevision();
    int written = 0, taken = 0;
    for (int i = 0; i <= column.length; i++)
    {
        if (s.plan.slice[i] < 0)
            continue;
        auto& step = column.step[i];
        if (!step.isNoteEmpty())
        {
            taken++;
            continue;
        }
        step.note = (int8_t)(FIRST_BEAT_SLICE_NOTE + s.plan.slice[i]);
        step.instrument = (uint8_t)s.instrument;
        step.micromove = (int8_t)microMove(s.plan.micro[i]);
        written++;
    }
    newFileManager.setPatternStructChanged(mtProject.values.actualPattern);
    refresh();

    snprintf(s.message[0], sizeof(s.message[0]), "%d slices on track %d", written, track + 1);
    s.message[1][0] = 0;
    if (taken > 0)
        snprintf(s.message[1], sizeof(s.message[1]), "%d steps had a note: kept", taken);
    else if (s.plan.beyond > 0)
        snprintf(s.message[1], sizeof(s.message[1]), "%d are past the pattern's end", s.plan.beyond);
    else if (s.plan.crowded > 0)
        snprintf(s.message[1], sizeof(s.message[1]), "%d shared a step: left out", s.plan.crowded);
    say(s.message[0], s.message[1][0] ? s.message[1] : nullptr);
}

// For the Pattern Tools: the timing of the break, the volumes stay
bool twBreakGroove(PatternTools::Groove& to)
{
    if (!grooveValid)
        return false;
    for (int i = 0; i < PatternTools::Groove::kPlaces; i++)
    {
        to.late[i] = (uint8_t)((groove.late[i] * (PatternTools::kTicks - 1) + 50) / 100);
        to.accent[i] = PatternTools::Groove::kNothing;
    }
    return true;
}

void cBreakLab::getGroove()
{
    const float bpm = tempo();
    if (bpm <= 0.0f)
        return say("No steady tempo found", "Set Tempo to the number of beats");
    Groove g;
    if (!g.make(twistedHitFinder, s.sensitivity, bpm, sampleRate()))
        return say("Too few hits for a groove", "Turn Sensitivity up");
    groove = g;
    grooveValid = true;
    snprintf(s.message[0], sizeof(s.message[0]), "Groove of %d hits", g.hits);
    snprintf(s.message[1], sizeof(s.message[1]), g.most() > 0 ? "Up to %d %% of a step late" : "Straight: all hits on the grid", g.most());
    say(s.message[0], s.message[1]);
}

// Every note gets the micro-move of its 1/16; notes, volumes and effects stay. The pattern's own undo takes it back.
void cBreakLab::applyGroove()
{
    if (!grooveValid)
        return say("No groove yet", "Press Get Groove first");
    const int one = cPatternEditor::trackerPattern.actualTrack;
    const int tracks = getProjectMaxTracks();
    if (!grooveAll && (one < 0 || one >= tracks))
        return say("Choose a track", "in the Pattern screen first");
    newFileManager.storePatternUndoRevision();
    int moved = 0;
    for (int track = grooveAll ? 0 : one; track <= (grooveAll ? tracks - 1 : one); track++)
    {
        auto& column = sequencer.getActualPattern()->track[track];
        for (int i = 0; i <= column.length; i++)
        {
            auto& step = column.step[i];
            if (step.isNoteEmpty())
                continue;
            step.micromove = (int8_t)groove.micro(i, grooveAmount);
            moved++;
        }
    }
    newFileManager.setPatternStructChanged(mtProject.values.actualPattern);
    refresh();
    snprintf(s.message[0], sizeof(s.message[0]), "%d notes in pattern %d", moved, mtProject.values.actualPattern);
    say(s.message[0], grooveAmount == 0 ? "All on the grid" : "Undo in the Pattern screen");
}

// TG-014: only slices that are new or have moved are listened to
void cBreakLab::hearDrums()
{
    for (int i = 0; i < s.slices.count; i++)
    {
        const uint32_t from = s.slices.position[i], to = sliceEnd(i);
        if (s.drumFrom[i] != from || s.drumTo[i] != to)
        {
            s.drum[i] = hearDrum(source(0) + from, to - from, from, sampleRate());
            s.drumFrom[i] = from;
            s.drumTo[i] = to;
        }
    }
    nameDrums(s.drum, s.slices.count);
    for (int i = 0; i < s.slices.count; i++)
        s.drumKind[i] = (uint8_t)(s.slices.drum(i) ? s.slices.drum(i) : (int)s.drum[i].kind);
}

// By hand: kick, snare, hat; then as it sounds again
void cBreakLab::changeDrum(int value)
{
    if (s.slices.count == 0)
        return;
    s.undoButton = 0;
    s.slices.setDrum(s.slice, std::clamp(s.slices.drum(s.slice) + value, 0, 3));
    refresh();
}

// TG-030: two bars, repeated to the end of the track. The notes this break has there already make way, others stay. Pressed
// again: the same beat with other kicks, snares and hats of the break
void cBreakLab::writeTemplate()
{
    const int track = cPatternEditor::trackerPattern.actualTrack;
    if (track < 0 || track >= kSampleTracks)
        return say("Choose track 1 to 8", "in the Pattern screen first");
    if (s.slices.edited() || layerOn())
        return say("Save New first", "What you did to the slices is only here");
    hearDrums();
    Kit kit;
    kit.make(s.drum, s.slices.count, s.drumKind);
    if (kit.count[0] == 0 || kit.count[1] == 0)
        return say(kit.count[0] == 0 ? "No kick in these slices" : "No snare in these slices", "Choose one with Drum");
    if (!keepSlices())
        return;
    mtProject.instrument[s.instrument].playMode = playModeBeatSlice; // the notes are Beat Slice notes

    auto& column = sequencer.getActualPattern()->track[track];
    newFileManager.storePatternUndoRevision();
    int written = 0, taken = 0;
    for (int i = 0; i <= column.length; i++)
    {
        auto& step = column.step[i];
        const bool own = !step.isNoteEmpty() && step.note >= 0 && step.instrument == s.instrument;
        const TemplateNote n = templateNote(kit, s.beatStyle, i, s.beatTake);
        if (!step.isNoteEmpty() && !own)
        {
            taken += n.slice >= 0;
            continue;
        }
        if (own)
        {
            step.note = Sequencer::STEP_NOTE_EMPTY;
            step.volume = Sequencer::STEP_VELO_DEFAULT;
        }
        if (n.slice < 0)
            continue;
        step.note = (int8_t)(FIRST_BEAT_SLICE_NOTE + n.slice);
        step.instrument = (uint8_t)s.instrument;
        step.volume = n.volume;
        written++;
    }
    newFileManager.setPatternStructChanged(mtProject.values.actualPattern);
    refresh();
    snprintf(s.message[0], sizeof(s.message[0]), "%s, take %d%s, track %d", kTemplates[s.beatStyle].name, s.beatTake + 1, (s.beatTake & 1) && column.length >= 63 ? " with fill" : "", track + 1);
    if (taken > 0)
        snprintf(s.message[1], sizeof(s.message[1]), "%d steps had another note: kept", taken);
    else
        snprintf(s.message[1], sizeof(s.message[1]), "%d notes. Again: another take", written);
    say(s.message[0], s.message[1]);
    s.beatTake++;
}

// The new break goes to the first empty instrument, the original stays as it is.
void cBreakLab::saveAsNew()
{
    if (s.slices.count == 0)
        return say("There are no slices");
    if (newFileManager.getStatus() != fmIdle || newFileManager.getCurrentOperation() != fmNoOperation)
        return say("The card is busy, try again");
    int slot = 0;
    while (slot < kSampleInstrumentsCount && mtProject.instrument[slot].isActive)
        slot++;
    if (slot == kSampleInstrumentsCount)
        return say("No empty instrument slot");
    if (s.slices.shaped() && !beginShaped(-1))
        return;
    beginBreak();
    if (mtProject.used_memory + s.outLength * 2 * (s.stereo ? 2 : 1) > mtProject.max_memory)
        return say("Not enough sample memory");

    mtPadBoard.releaseAllInstruments();
    s.saveNext = true;
    job = Job::rendering;
    ip->blockAllInputs();
    refresh();
}

void cBreakLab::beginSave()
{
    s.saveNext = false;
    int slot = 0;
    while (slot < kSampleInstrumentsCount && mtProject.instrument[slot].isActive)
        slot++;
    const strInstrument& old = mtProject.instrument[s.instrument];
    if (slot < kSampleInstrumentsCount)
    {
        strInstrument& dst = mtProject.instrument[slot];
        newFileManager.setDefaultActiveInstrument(&dst);
        snprintf(dst.sample.file_name, SAMPLE_NAME_SIZE, "%.24s lab", old.sample.file_name);
        for (int i = 0; i < s.slices.count; i++)
            sliceAt(dst, i) = toInstrument(s.slices.shaped() ? shaped.position(i) : s.slices.position[i], s.outLength);
        dst.sliceNumber = s.slices.count;
        dst.selectedSlice = s.slice;
        dst.playMode = playModeBeatSlice;
        dst.tuneResample = old.tuneResample;
        dst.isActive = 1;
        if (newFileManager.importSampleFromSampleEditor(
              rendered(0), rendered(1), s.outLength, (uint8_t)slot))
        {
            s.renderedTo = slot;
            job = Job::saving;
            return;
        }
        dst.isActive = 0;
    }
    ip->unblockAllInputs();
    say("Saving failed", "The original is unchanged");
}

void cBreakLab::updateSave()
{
    const auto status = newFileManager.getStatus();
    if (status == fmImportSampleFromSampleEditorEnd)
    {
        newFileManager.clearStatus();
        newFileManager.reloadSamplesFromWorkspace();
    }
    else if (status == fmReloadSamplesEnd)
    {
        newFileManager.clearStatus();
        ip->unblockAllInputs();
        mtProject.values.lastUsedInstrument = (int8_t)s.renderedTo;
        snprintf(s.message[2], sizeof(s.message[2]), "Saved as instrument %d", (int)s.renderedTo + 1);
        start(0); // now on the new instrument
        say(s.message[2], layerOn() && layer.clipped > 0 ? "Too loud in places with the layer" : nullptr);
        layer.instrument = -1; // it is in the new sample now
    }
    else if (status >= fmError)
    {
        newFileManager.clearStatus();
        ip->unblockAllInputs();
        job = Job::none;
        refresh();
        say("Saving failed", "The original is unchanged");
    }
}
