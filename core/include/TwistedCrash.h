#pragma once
// Twisted: the crash and freeze recorder (platforms/imx/source/TwistedCrash.cpp). Tracker+ / Mini only.
#include <cstdint>

#ifdef PLATFORM_IMX
extern "C"
{
    void twCrashArm(int on);       // watch the main loop (only while the file manager is idle)
    void twCrashCrumb(uint32_t id); // the last few steps, kept in the report
    void twCrashHeapDamaged(uint32_t badLink, void* caller); // TWP-067: record it and restart
    int twCrashTakeReport(char* out, int len, const char* version);
    void twCrashReportDelivered(int written); // after the report from twCrashTakeReport was (or was not) written
}
#else
inline void twCrashArm(int) {}
inline void twCrashCrumb(uint32_t) {}
inline int twCrashTakeReport(char*, int, const char*) { return 0; }
inline void twCrashReportDelivered(int) {}
#endif

// Review 07: a held crash record is released only when its report is known to be on the card:
// the file opened, every byte was accepted, and after closing the file is exactly that much longer.
constexpr bool twCrashWriteVerified(bool opened, long wrote, long length, unsigned long sizeBefore,
                                    unsigned long sizeAfter)
{
    return opened && length > 0 && wrote == length && sizeAfter == sizeBefore + static_cast<unsigned long>(length);
}

// steps (shown in hex in the report)
enum TwistedCrumb : uint32_t
{
    kCrumbRandomStart = 0x10,
    kCrumbRandomSet = 0x11,
    kCrumbRandomEnd = 0x12,
    kCrumbEditorShow = 0x20,
    kCrumbEditorList = 0x21,
    kCrumbEditorListDone = 0x22,
    kCrumbParamChange = 0x23,
    kCrumbCraftyScan = 0x30,
    kCrumbCraftyImport = 0x31,
    kCrumbCraftyTables = 0x32,
    kCrumbCraftyFileLoad = 0x33,
    kCrumbCraftyFileDone = 0x34,
    kCrumbTablesWalk = 0x35,
    kCrumbCraftyInstance = 0x36,
    kCrumbLoadSaved = 0x40,
};
