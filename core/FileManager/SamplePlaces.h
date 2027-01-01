#pragma once
// Twisted (TG-001, 002): favourite sample folders and the samples used last, for the Sample Loader. One text file on the card,
// "Sample Places.txt", a line each: F or R, the place in a folder with more than 499 files (else 0), the path. Favourites come
// first in the order they were made, then the samples, the newest first. A line "A 1 /" before them: auto preview is on (TG-182).
#include <cstddef>
#include <cstdint>

class FileSystem;

namespace SamplePlaces
{
constexpr int kFavourites = 16, kRecent = 16, kRows = kFavourites + kRecent, kPath = 256;
struct Row
{
    bool favourite;
    char name[47]; // the last part of the path; a folder's with its '/'
};
int list(FileSystem* fs, Row* rows); // room for kRows; how many there are
bool get(FileSystem* fs, int row, char* path, uint16_t& offset, bool& favourite); // path: kPath
enum class Added : uint8_t { yes, already, full, notSaved };
Added addFavourite(FileSystem* fs, const char* folder, uint16_t offset);
bool used(FileSystem* fs, const char* file, uint16_t offset); // on top of the samples used last
bool remove(FileSystem* fs, int row);
bool autoPreview(FileSystem* fs);
bool setAutoPreview(FileSystem* fs, bool on);
} // namespace SamplePlaces
