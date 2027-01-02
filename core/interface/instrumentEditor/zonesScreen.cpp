#include "zonesScreen.h"

#ifdef PLATFORM_IMX

#include "KeyZoneStore.h"
#include "Multisample.h"
#include "core/interfaceMenuPopup.h"
#include "core/interfacePopups.h"
#include "mtPadBoard.h"
#include "fileManager.h"
#include "instrumentEditor/instrumentEditor.h"
#include "mtConfig.h"
#include "mtPadsBacklight.h"
#include "mtSequencer.h"
#include "mtStructs.h"
#include "zoneView.h"

#include <algorithm>
#include <cmath>
#include <cr_section_macros.h>
#include <cstdio>
#include <cstring>

cZonesScreen zonesScreen;

using key_zones::Map;
using key_zones::Zone;

namespace
{
struct Shown // what the screen's controls point at
{
    char value[8][14], line[4][48], title[48], said[2][48];
    strFrameData frame;
    strLabelData more;
    strZoneView view;
    char card[multisample::kNameSize];
};
__NOINIT(EXTERNAL_RAM) alignas(8) uint8_t shownMemory[sizeof(Shown)];
Shown& s = *reinterpret_cast<Shown*>(shownMemory); // initDisplayControls() fills it

const uint16_t kPlaces[8][4] = {
    { 1, 424, 98, 55 },   { 101, 424, 98, 55 }, { 201, 424, 98, 55 }, { 301, 424, 98, 55 },
    { 401, 424, 98, 55 }, { 501, 424, 98, 55 }, { 601, 424, 98, 55 }, { 701, 424, 98, 55 },
};
const char* const kNames[3][8] = {
    { "Zone", "Sample", "Lowest", "Highest", "Root", "Softest", "Loudest", "More" },
    { "Last", "Auto Map", "Add Zone", "Remove", "Record", "Same Sound", "Clear All", "More" },
    { "On Card", "Load", "Save", "Duplicate", "", "", "", "More" },
};

void functButton(uint8_t button, uint8_t state)
{
    if (state == buttonPress && !zonesScreen.isBusy())
        zonesScreen.press(button - interfaceButton0);
}
void functJog(int16_t value) { zonesScreen.turn(value); }
void functLeft() { zonesScreen.move(-1); }
void functRight() { zonesScreen.move(1); }
void functUp() { zonesScreen.turn(1); }
void functDown() { zonesScreen.turn(-1); }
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
    const uint8_t note = mtPadBoard.getNoteFromPad(pad, false);
    if (state == buttonPress)
    {
        padsBacklight.setFrontLayer(1, mtConfig.values.padsLightFront, pad);
        zonesScreen.heard(note);
        sequencer.handleNoteOn(Sequencer::GRID_OUTSIDE_PATTERN, note, -1, pad);
    }
    else if (state == buttonRelease)
    {
        padsBacklight.setFrontLayer(0, 0, pad);
        sequencer.handleNoteOff(Sequencer::GRID_OUTSIDE_PATTERN, note, 0, pad);
    }
}
void functMenu(uint8_t state)
{
    if (state == buttonPress)
        mtMenuPopup.showModulePopup(&zonesScreen);
    else if (state == buttonRelease)
        mtMenuPopup.hideModulePopup(&zonesScreen);
}
void functSwitchModule(uint8_t button)
{
    if (!zonesScreen.isBusy())
        ModuleBase::eventFunct(eventSwitchModule, &zonesScreen, &button, 0);
}

bool isHere(int instrument) { return instrument >= 0 && instrument < kSampleInstrumentsCount && mtProject.instrument[instrument].isActive == 1; }
const char* nameOf(int instrument) { return mtProject.instrument[instrument].sample.file_name; }

size_t stemOf(const char* name) // "Piano C4": 6
{
    size_t n = 0;
    while (name[n] != '\0' && name[n] != '_' && name[n] != '-' && name[n] != '#' && !(name[n] >= '0' && name[n] <= '9') &&
           !(n > 0 && name[n - 1] == ' ' && name[n] >= 'A' && name[n] <= 'G' && strchr("0123456789#bs-", name[n + 1]) != nullptr && name[n + 1] != '\0'))
        n++;
    return n;
}
} // namespace

void cZonesScreen::start(uint32_t)
{
    moduleRefresh = 1;
    page = 0;
    loading = false;
    chosen = 0;
    played = 255;
    sure = false;
    head = (uint8_t)std::min<int>(mtProject.values.lastUsedInstrument, kSampleInstrumentsCount - 1);
    zone = 0;
    last = (uint8_t)lastLikeHead();
    if (key_zones::get(head).count == 0 && last > head) // nothing yet, and there is something to map
        page = 1, selected[1] = 1;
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

void cZonesScreen::stop()
{
    moduleRefresh = 0;
    padsBacklight.clearGlobalPads(1, 1, 1);
    sequencer.stopManualNotes();
    if (newFileManager.getStatus() == fmIdle)
        key_zone_store::flush(); // otherwise a moment later, by itself
}

void cZonesScreen::initDisplayControls()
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
    s.more.dotIndicator.count = 3;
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
    s.view = strZoneView();
    strControlProperties v;
    v.x = 10;
    v.y = 98;
    v.w = 780;
    v.h = 200;
    v.colors = nullptr;
    v.style = 0;
    v.data = &s.view;
    picture = display.createControl<ZoneView>(&v);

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

void cZonesScreen::showPage()
{
    titleBar->show(true);
    snprintf(s.title, sizeof(s.title), "Multisample: %.30s", nameOf(head));
    titleBar->setTitle(s.title);
    s.more.dotIndicator.current = page;
    for (int i = 0; i < 8; i++)
    {
        display.setControlText(label[i], kNames[page][i]);
        display.setControlStyle2(label[i], controlStyleCenterX | controlStyleCenterY | controlStyleFont3);
        display.setControlValue(label[i], kNames[page][i][0] != 0);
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

int cZonesScreen::lastLikeHead() const
{
    int to = head;
    if (!isHere(head))
        return to;
    const size_t stem = stemOf(nameOf(head));
    while (to + 1 < kSampleInstrumentsCount && to - head + 1 < key_zones::kZones && isHere(to + 1) && stemOf(nameOf(to + 1)) == stem && strncasecmp(nameOf(head), nameOf(to + 1), stem) == 0 &&
           (stem > 0 || key_zones::noteInName(nameOf(to + 1)) >= 0))
        to++;
    return to;
}

void cZonesScreen::store(const Map& map)
{
    key_zones::set(head, map);
    key_zone_store::changed();
    zone = (uint8_t)std::clamp<int>(zone, 0, std::max(0, map.count - 1));
    refresh();
}

// The note of each sample: from its name, else by listening, else the middle
void cZonesScreen::autoMap()
{
    if (last <= head || !isHere(head))
    {
        mtPopups.show(0, "Nothing to map", "Put the samples into the next instruments");
        return;
    }
    key_zones::Source source[key_zones::kZones];
    uint8_t level[key_zones::kZones];
    int count = 0, heardThem = 0, unknown = 0;
    for (int i = head; i <= last && count < key_zones::kZones; i++)
    {
        if (!isHere(i))
            continue;
        int note = key_zones::noteInName(nameOf(i));
        if (note < 0)
        {
            float root = 0.0f;
            const char* why = nullptr;
            if (twFindRoot(i, root, why))
                note = (int)std::lround(root), heardThem++;
            else
                note = key_zones::kHome, unknown++;
        }
        // What the sample sounds like on the Tracker's middle C is its note and its Tune: a tuned one is a C already
        note = std::clamp<int>(note + mtProject.instrument[i].tune, key_zones::kLowest, key_zones::kHighest);
        level[count] = (uint8_t)std::min(key_zones::levelInName(nameOf(i)), 255);
        source[count++] = { (uint8_t)i, (uint8_t)note };
    }
    for (int i = 1; i < count; i++) // layers: the softest first
        for (int k = i; k > 0 && level[k] < level[k - 1]; k--)
        {
            std::swap(level[k], level[k - 1]);
            std::swap(source[k], source[k - 1]);
        }
    zone = 0;
    store(key_zones::build(source, count));
    snprintf(s.said[0], sizeof(s.said[0]), "%d samples mapped", count);
    if (unknown > 0)
        snprintf(s.said[1], sizeof(s.said[1]), "%d without a clear note: set Root by hand", unknown);
    else if (heardThem > 0)
        snprintf(s.said[1], sizeof(s.said[1]), "%d by listening, %d by name", heardThem, count - heardThem);
    else
        snprintf(s.said[1], sizeof(s.said[1]), "by the notes in their names");
    mtPopups.show(0, s.said[0], s.said[1]);
}

// The head's envelopes, filter, volume and sends for every sample of it. Their audio, tuning and loops stay
void cZonesScreen::copySound()
{
    const Map& m = key_zones::get(head);
    const strInstrument& from = mtProject.instrument[head];
    int changed = 0;
    for (int i = 0; i < m.count; i++)
    {
        const int k = m.zone[i].instrument;
        if (k == head || !isHere(k))
            continue;
        strInstrument& to = mtProject.instrument[k];
        memcpy(to.envelope, from.envelope, sizeof(to.envelope));
        memcpy(to.lfo, from.lfo, sizeof(to.lfo));
        to.cutOff = from.cutOff;
        to.resonance = from.resonance;
        to.filterType = from.filterType;
        to.filterEnable = from.filterEnable;
        to.volume = from.volume;
        to.panning = from.panning;
        to.reverbSend = from.reverbSend;
        to.delaySend = from.delaySend;
        newFileManager.setInstrumentStructChanged(k);
        changed++;
    }
    snprintf(s.said[0], sizeof(s.said[0]), "%d samples sound like the first", changed);
    mtPopups.show(0, s.said[0], "Envelopes, filter, volume, sends");
}

void cZonesScreen::findRoot()
{
    Map m = key_zones::get(head);
    if (m.count == 0)
        return;
    Zone& z = m.zone[zone];
    float root = 0.0f;
    const char* why = nullptr;
    if (!twFindRoot(z.instrument, root, why))
        return mtPopups.show(0, why);
    z.root = (uint8_t)std::clamp<int>((int)std::lround(root) + mtProject.instrument[z.instrument].tune, key_zones::kLowest, key_zones::kHighest);
    store(m);
}

void cZonesScreen::look()
{
    onCard = (int16_t)multisample::onCard(chosen, s.card);
    if (chosen >= onCard)
    {
        chosen = 0;
        multisample::onCard(0, s.card);
    }
    refresh();
}

void cZonesScreen::toCard(int button)
{
    if (button < 1 || button > 3)
        return refresh();
    if (sequencer.getSeqState() != Sequencer::SEQ_STATE_STOP)
        return mtPopups.show(0, "Stop playback first");
    if (newFileManager.getStatus() != fmIdle || newFileManager.getCurrentOperation() != fmNoOperation)
        return mtPopups.show(0, "The card is busy", "Try again in a moment");
    if (button == 1 && onCard == 0)
        return mtPopups.show(0, "None on the card yet", "Save puts them in Instruments/Multisamples");
    mtPopups.show(0, button == 1 ? "Loading" : button == 2 ? "Saving" : "Duplicating", "This can take a moment");
    display.processDisplayUpdateImmediate();
    sequencer.stopManualNotes();
    char name[multisample::kNameSize];
    const auto r = button == 1 ? multisample::load(s.card, head + 1) : button == 2 ? multisample::save(head, name) : multisample::duplicate(head);
    if (!r.ok)
        return mtPopups.show(0, button == 1 ? "Not loaded" : button == 2 ? "Not saved" : "Not duplicated", r.why);
    if (button == 2)
    {
        snprintf(s.said[0], sizeof(s.said[0]), "Saved: %s", name);
        mtPopups.show(0, s.said[0], "in Instruments/Multisamples");
        return look();
    }
    head = (uint8_t)r.head;
    mtProject.values.lastUsedInstrument = head;
    zone = 0;
    last = (uint8_t)lastLikeHead();
    loading = newFileManager.reloadSamplesFromWorkspace();
    snprintf(s.said[0], sizeof(s.said[0]), "Instrument %d", head + 1);
    page = 0;
    showPage();
}

void cZonesScreen::heard(int note)
{
    played = (uint8_t)note;
    refresh();
    const Map& m = key_zones::get(head);
    for (int i = 0; i < m.count; i++)
        if (m.zone[i].takes(note, 100))
        {
            zone = (uint8_t)i;
            return refresh();
        }
}

void cZonesScreen::press(int button)
{
    if (button == 7)
    {
        sure = false;
        page = (uint8_t)((page + 1) % 3);
        if (page == 2)
            look();
        return showPage();
    }
    if (page == 0 && button == 4 && selected[0] == 4) // Root a second time: it listens
        findRoot();
    selected[page] = (uint8_t)button;
    if (page == 2)
        return toCard(button);
    if (page == 1)
    {
        Map m = key_zones::get(head);
        const bool replaces = (button == 1 && m.count > 0) || button == 5 || (button == 6 && m.count > 0);
        if (replaces && !sure)
        {
            sure = true;
            mtPopups.show(0, button == 1 ? "Press again to map anew" : button == 5 ? "Press again: all samples" : "Press again: no zones", button == 5 ? "get the first one's envelopes, filter, sends" : "The samples stay as they are");
            return refresh();
        }
        sure = false;
        switch (button)
        {
            case 1: autoMap(); break;
            case 2:
                if (m.count >= key_zones::kZones)
                    mtPopups.show(0, "16 zones are the most");
                else
                {
                    Zone z{ key_zones::kLowest, key_zones::kHighest, 0, 100, key_zones::kHome, head };
                    if (m.count > 0) // above the last one
                    {
                        z = m.zone[zone];
                        z.low = z.high;
                    }
                    m.zone[m.count++] = z;
                    zone = (uint8_t)(m.count - 1);
                    store(m);
                }
                break;
            case 3:
                if (m.count == 0)
                    break;
                std::copy(m.zone + zone + 1, m.zone + m.count, m.zone + zone);
                m.count--;
                store(m);
                break;
            case 4: eventFunct(eventActivateAutoSampler, this, 0, 0); return;
            case 5: copySound(); break;
            case 6:
                m.count = 0;
                store(m);
                break;
            default: break;
        }
    }
    refresh();
}

void cZonesScreen::turn(int value)
{
    if (value == 0)
        return;
    sure = false;
    if (loading)
        return;
    if (page == 2)
    {
        chosen = (int16_t)std::clamp<int>(chosen + value, 0, std::max(0, onCard - 1));
        return look();
    }
    const auto to = [value](uint8_t what, int low, int high) { return (uint8_t)std::clamp<int>(what + value, low, high); };
    if (page == 1)
    {
        if (selected[1] == 0)
            last = to(last, head, std::min<int>(head + key_zones::kZones - 1, kSampleInstrumentsCount - 1));
        return refresh();
    }
    Map m = key_zones::get(head);
    if (m.count == 0)
        return refresh();
    Zone& z = m.zone[zone];
    switch (selected[0])
    {
        case 0: zone = to(zone, 0, m.count - 1); return refresh();
        case 1:
            for (int i = z.instrument + (value > 0 ? 1 : -1); i >= 0 && i < kSampleInstrumentsCount; i += value > 0 ? 1 : -1)
                if (isHere(i))
                {
                    z.instrument = (uint8_t)i;
                    break;
                }
            break;
        case 2: z.low = to(z.low, key_zones::kLowest, z.high); break;
        case 3: z.high = to(z.high, z.low, key_zones::kHighest); break;
        case 4: z.root = to(z.root, key_zones::kLowest, key_zones::kHighest); break;
        case 5: z.soft = to(z.soft, 0, z.loud); break;
        case 6: z.loud = to(z.loud, z.soft, 100); break;
        default: return;
    }
    store(m);
}

void cZonesScreen::showValues()
{
    const auto set = [](int k, const char* format, auto... args) { snprintf(s.value[k], sizeof(s.value[k]), format, args...); };
    const auto say = [](int k, const char* format, auto... args) { snprintf(s.line[k], sizeof(s.line[k]), format, args...); };
    for (auto& v : s.value)
        v[0] = 0;
    for (auto& l : s.line)
        l[0] = 0;
    const Map& m = key_zones::get(head);
    if (page == 0 && m.count > 0)
    {
        const Zone& z = m.zone[zone];
        set(0, "%d of %d", zone + 1, m.count);
        set(1, "Instr. %d", z.instrument + 1);
        set(2, "%s", mtNotes[z.low]);
        set(3, "%s", mtNotes[z.high]);
        set(4, "%s", mtNotes[z.root]);
        set(5, "%d", z.soft);
        set(6, "%d", z.loud);
        say(0, "%.40s", isHere(z.instrument) ? nameOf(z.instrument) : "This instrument is empty");
        z.soft == 0 && z.loud == 100 ? say(3, "%s to %s, root %s", mtNotes[z.low], mtNotes[z.high], mtNotes[z.root]) : say(3, "%s to %s, root %s, velocity %d to %d", mtNotes[z.low], mtNotes[z.high], mtNotes[z.root], z.soft, z.loud);
    }
    else if (page == 2)
    {
        set(0, onCard > 0 ? "%d of %d" : "none", chosen + 1, onCard);
        onCard > 0 ? say(0, "%s", s.card) : say(0, "No multisample on the card yet");
        say(3, "Load puts it into free instruments");
    }
    else
    {
        if (page == 1)
            set(0, "Instr. %d", last + 1);
        if (m.count > 0)
            say(0, "%d zones", m.count);
        else
        {
            say(0, "One sample for all notes so far");
            say(1, "Record: samples a synthesiser by itself");
            say(2, "Names with a note, as Piano C4, map best");
        }
        last > head ? say(3, "Auto Map: instruments %d to %d", head + 1, last + 1) : say(3, "Auto Map: load more samples behind this one");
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
    s.view.count = m.count;
    for (int i = 0; i < m.count; i++)
        s.view.zone[i] = { m.zone[i].low, m.zone[i].high, m.zone[i].soft, m.zone[i].loud, m.zone[i].root };
    s.view.selected = page == 0 ? zone : 255;
    s.view.played = played;
    m.count > 0 ? display.setControlShow(picture) : display.setControlHide(picture);
    display.refreshControl(picture);
    display.setControlValue(frame, selected[page]);
    display.refreshControl(frame);
}

void cZonesScreen::update()
{
    if (loading)
    {
        const uint8_t status = newFileManager.getStatus();
        if (status != fmReloadSamplesEnd && status < fmError && !(status == fmIdle && newFileManager.getCurrentOperation() == fmNoOperation))
            return;
        newFileManager.clearStatus();
        loading = false;
        mtPopups.show(0, s.said[0], status >= fmError ? "Not all samples could be read" : "Ready to play");
        refresh();
    }
    if (!wantRefresh)
        return;
    wantRefresh = false;
    showValues();
    display.synchronizeRefresh();
}
#endif
