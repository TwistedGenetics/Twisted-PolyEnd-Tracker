#pragma once
// Twisted (TG-101, 102): an export of the song, or of its stems, can be one section of it
#include <cstdint>

struct SongPart
{
    int16_t first = -1, last = -1; // slots of the playlist; -1: the whole song
    char name[20] = "Song";        // in the names of the folder and the files
    bool whole() const { return first < 0; }
};
extern SongPart songExportPart; // fileManagerSong.cpp. Chosen on the export screen, used while it renders
