// Twisted (TG-157): ProjectJob.cpp reads project and instrument files without the firmware's structures, so that the same source
// runs on a computer. Here the compiler makes sure that both agree
#include "fileManagerDefs.h"

#include <cstddef>

#ifdef PLATFORM_IMX
static_assert(sizeof(strProjectFile) == 2324 && PROJECT_FILE_VERSION == 17 && fileTypeProject == 0);
static_assert(offsetof(strInstrumentFile, instrumentDataAndHeader.instrument) == 16 && sizeof(strInstrument) == 372 && INSTRUMENT_FILE_VERSION == 9);
static_assert(offsetof(strInstrument, sample.file_name) == 5 && offsetof(strInstrument, sample.length) == 44 && offsetof(strInstrument, name) == 56);
#endif
