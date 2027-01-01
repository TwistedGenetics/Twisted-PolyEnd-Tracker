#pragma once
// Twisted: small things that ProjectJob.cpp and ProjectZip.cpp share
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <strings.h>

namespace project_job_text
{
inline constexpr const char* kTables = "Crafty/Wavetables";
inline constexpr const char* kAssets = "Assets";

inline const char* nameOf(const char* path)
{
    const char* s = strrchr(path, '/');
    return s != nullptr ? s + 1 : path;
}
inline bool isBelow(const char* path, const char* folder)
{
    const size_t n = strlen(folder);
    return strncasecmp(path, folder, n) == 0 && (path[n] == '/' || path[n] == '\0');
}
inline void size(uint64_t bytes, char* out, size_t n)
{
    const double mb = static_cast<double>(bytes) / (1024.0 * 1024.0);
    mb >= 1000.0 ? snprintf(out, n, "%.1f GB", mb / 1024.0) : mb >= 10.0 ? snprintf(out, n, "%.0f MB", mb) : snprintf(out, n, "%.1f MB", mb);
}
// The next field of a line, which is cut there
inline char* field(char*& rest)
{
    char* const f = rest != nullptr ? rest : const_cast<char*>("");
    if (rest != nullptr && (rest = strchr(rest, '\t')) != nullptr)
        *rest++ = '\0';
    return f;
}
inline uint32_t u32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | static_cast<uint32_t>(p[3]) << 24; }
inline uint16_t u16(const uint8_t* p) { return static_cast<uint16_t>(p[0] | p[1] << 8); }
} // namespace project_job_text
