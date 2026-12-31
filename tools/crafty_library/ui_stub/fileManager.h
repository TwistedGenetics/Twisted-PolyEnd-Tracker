#pragma once
constexpr int SYNTH_INSTRUMENTS_START_IDX = 48, kSynthInstrumentsCount = 3;
struct SynthPartSettings { char patchName[32]; };
struct Project { struct { int lastUsedInstrument = 48; SynthPartSettings synthPart[3]; } values; }; extern Project mtProject;
struct Files { void setProjectStructChanged() {} }; extern Files newFileManager;
struct Globals { bool invertValForList = false; }; extern Globals interfaceGlobals;
struct Seq { void stopManualNotes() {} }; extern Seq sequencer;
