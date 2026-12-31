// Twisted: for test_file_screen.py: a card without wavetables and voice banks. tools/archive tests the real ones
#include "engines/CraftyTableRefs.h"
#include "engines/CraftyTables.h"
#include "engines/ProjectEngines.h"
namespace project_engines
{
const char* kindName(Kind) { return "none"; }
bool kindOf(const char*, Kind&) { return false; }
bool ready() { return true; }
const char* engineName(int) { return "ACD"; }
int find(FileSystem*, int, const float*, const bool*, int, Ref*, int) { return 0; }
uint32_t contentBytes(Kind) { return 0; }
bool content(Kind, int, uint8_t*) { return false; }
int findContent(Kind, const uint8_t*, int) { return -1; }
float paramValue(const Ref&, int) { return 0; }
int addVoice(uint8_t*, bool, const uint8_t*) { return -1; }
int places(Kind) { return 0; }
uint32_t placeInFile(Kind, int) { return 0; }
bool isContent(Kind, const uint8_t*) { return false; }
int freePlace(Kind, const bool*) { return -1; }
void rescan() {}
bool settled() { return true; }
}
namespace twisted_tables { int reserve(const char*) { return 0; } int total() { return 0; } const char* path(int) { return nullptr; } bool isPresent(int) { return false; } void rescanNow() {} }
namespace crafty_library { TableFit tableIdOf(FileSystem*, const crafty_banks::TableRef&, int& id) { id = 0; return TableFit::kMissing; } }
