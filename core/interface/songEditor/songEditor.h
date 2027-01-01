#ifndef INTERFACE_SONGEDITOR_H_
#define INTERFACE_SONGEDITOR_H_

#include "PatternTools.h"
#include "core/modulesBase.h"

#include "mtStructs.h"

typedef enum
{
    iconPlay,
    iconLoop,
    iconPerformance,
} icon_t;

typedef enum
{
    playerUp,
    playerDown,
    playerLeft,
    playerRight,
    playerHome,
} player_direction_t;

typedef enum
{
    selDirNone = 0x00U,
    selDirLeft = 0x01U,
    selDirRight = 0x02U,
    selDirUp = 0x04U,
    selDirDown = 0x08U,

} select_direction_t;

class cSongEditor : public ModuleBase
{

  public:
    virtual void update();
    virtual void start(uint32_t options);
    virtual void stop();

    virtual void initDisplayControls();
    virtual void destroyDisplayControls() {}

    cSongEditor() {}
    virtual ~cSongEditor() {}

    void showDefaultScreen();

    void activateLabelsBorder();

    void showTempoValue();
    void refreshTempoField();
    void refreshAddSlotLabel(bool isButtonPressed);

    localList_t patternsList;

    strFrameData frameData;
    strLabelData doubleArrowRed;
    strLabelData labelDataRed;

    hControl label[8] = { -1 };
    hControl barControl = -1;
    hControl songPlayerControl = -1;

    hControl frameControl = -1;
    hControl bgLabel;

    uint8_t lastSelectedPlace = 1;
    uint8_t selectedPlace = 0;

    void setDefaultScreenFunct();

    void changeSongPositionSelection(int16_t value);
    void goToSongTop();
    void changeSelectedPlayListPattern(int value);

    void readSong();

    void changeGlobalTempo(float value);
    void setDefaultGlobalTempo();

    //--------------------------------------------------------------

    void refreshButtonsLabels();

    uint8_t playButtonsState;

    //--------------------------------------------------------------
    // patterns
    void refreshPatternsList();
    void cleanPatternsListResources();

    uint16_t songLength = 1;
    uint8_t selectedSongPosition = 0;

    //--------------------------------------------------------------
    //  global params
    char globalTempoVal[10];
    char patternLengthVal[6];

    //--------------------------------------------------------------

    void showIcon(icon_t iconType, uint8_t position);
    void hideIcon();
    void handleEntryIcon();
    //--------------------------------------------------------------

    void switchToNewPattern();

    uint8_t exitOnButtonRelease;
    bool pressedSongButton = false;

    player_data_t songPlayerData;
    uint32_t* patternBitmask;

    void refreshSongPlayerControl();
    void refreshSongPlayerSelectedSlot();
    void startSongPlayer();
    void stopSongPlayer();
    void refreshSongPlayer(uint8_t source);
    void onMaxTracksChanged(uint8_t maxTracks);

    void stopPlayingSelection();

    void walkOnSongPlayer(player_direction_t dir);
    void selectSpecificTrack(uint8_t track, uint8_t songPosition);
    void selectSongPosition(uint8_t songPosition);

    elapsedMillis songPlayerRefreshTimer;

    song_selection_t copyCurrentData;
    uint8_t isSomethingCopied = 0;
    uint8_t isCopyingInProgress = 0;
    bool clearSelectionAfterCopying = false;
    uint8_t copyElementMax;
    uint8_t currentCopyElement;
    uint8_t currSelDirection;
    uint8_t currSelDirection2;

    uint8_t isBusy = 0;

    uint8_t isDeletingInProgress = 0;
    uint8_t deleteElementMax;
    uint8_t currentDeleteElement;

    void tapTempo_tap();
    void tapTempo_update();
    void tapTempo_end();
    bool tapTempo_still_going();
    void tapTempo_set(float value);

    // GREEN/RED EDIT MODE
    uint8_t editMode;
    void refreshEditMode();
    int16_t lastSongListPos = -1;
    void lightUpPadBoard();

    //--------------------------------------------------------------
    // Twisted song tools (INSERT opens the page)
    enum class SongLoopMode : uint8_t
    {
        off,
        section,
        selection,
    };

    bool toolsPage = false;
    bool pickingColour = false;
    bool namingSection = false; // the name keyboard is open (section or pattern)
    bool namingPattern = false; // ...and it's naming the slot's pattern
    uint8_t namingSectionPos = 0;
    SongLoopMode loopMode = SongLoopMode::off;

    void showToolsPage();
    void hideToolsPage();
    void refreshToolsLabels();
    void setToolsScreenFunct();
    void refreshTitle();
    void refreshSongMarks();
    void showMessage(const char* line1, const char* line2);
    void updateMessage();

    void startSectionNaming();
    void startPatternNaming();
    void finishSectionNaming(bool save);
    void showSectionKeyboard();

    void toggleLoopSection();
    void copySection();            // TG-093
    void changeRepeats(int by);    // TG-092
    void moveSection(bool later);  // TG-094
    void sectionsChanged(const char* message);
    void toggleLoopSelection();
    void applySectionLoopForSelection();
    void clearSongLoop();
    void cloneSelectedSlot(bool linked);
    void unlinkSelectedSlot();
    void removeSectionAtSelection();

    // solo the highlighted track (F8 on the tools page)
    int8_t soloTrack = -1; // -1 = no solo
    uint8_t soloSavedMute[kSampleTracks];
    uint8_t soloSavedMidiMute[kMaxMidiTracksInTrackers];
    void toggleSoloSelectedTrack();
    void applyTrackMutes();

    // block colours
    void startColourPicker();
    void stopColourPicker();
    void showColourPickerLabels();
    void applyBlockColour(uint8_t colour); // 0 clears

  private:
    uint8_t tapTempoCount = 0;
    char tapText[12] = { 0 };
    bool tapTempoActive = 0;
    float tapTempoSum = 0.0;
    elapsedMillis tapTempoTimer = 0;

    char** patternNames = nullptr;
    static constexpr char kEmptyPatternNameText[2] = "";

    char titleText[48] = { 0 };
    char messageLine1[48] = { 0 };
    char messageLine2[48] = { 0 };
    bool messageVisible = false;
    elapsedMillis messageTimer;
};

extern cSongEditor songEditor;

void cbkSongPlaybackModeToggle(void);

#endif /* INTERFACE_SONGEDITOR_H_ */
