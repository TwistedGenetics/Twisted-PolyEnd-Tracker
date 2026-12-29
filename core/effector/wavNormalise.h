#ifndef EFFECTOR_WAVNORMALISE_H_
#define EFFECTOR_WAVNORMALISE_H_

// Twisted: TG-065. Writes a copy of a WAV file whose loudest sample is at -0.3 dB. Everything else in the file (loop
// points, names, format) is copied byte for byte, and the original is only read. The copy gets its name when it is
// complete, so a power cut leaves no half file under it. Files is the firmware's FileSystem, or the test's.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <tuple>

template<class Files> class WavNormaliser
{
  public:
    enum class State : uint8_t
    {
        idle,
        measuring,
        writing,
        done,
        exists,      // a file of that name is there already: left alone
        silent,      // nothing to raise: no copy
        unsupported, // compressed, or not a WAV file
        failed,      // the card
    };
    static constexpr float kTarget = 0.96605f; // -0.3 dB

    State state() const { return now; }
    bool busy() const { return now == State::measuring || now == State::writing; }
    float gain() const { return factor; }

    // The paths must stay in memory until it is finished.
    void start(Files* fileSystem, const char* from, const char* temporary, const char* to)
    {
        files = fileSystem;
        partPath = temporary;
        toPath = to;
        in = out = nullptr;
        peak = 0.0f;
        factor = 1.0f;
        if (files->exists(to))
        {
            now = State::exists;
            return;
        }
        bool open;
        std::tie(open, in) = files->openFile(from, Files::kRead);
        if (!open)
            return finish(State::failed);
        total = (uint32_t)files->getFileSize(in);
        if (!readHeader())
            return finish(State::unsupported);
        if (!files->seekFile(dataStart, in))
            return finish(State::failed);
        position = dataStart;
        now = State::measuring;
    }

    // One block. The buffer's size must be a multiple of 12 (whole samples of 1 to 4 bytes).
    void step(uint8_t* buffer, uint32_t size)
    {
        if (now == State::measuring)
        {
            const uint32_t n = least(size, dataEnd - position);
            if (n > 0 && files->readFile(buffer, n, in) != (int32_t)n)
                return finish(State::failed);
            for (uint32_t i = 0; i < n; i += bytes)
            {
                const float a = fabsf(get(buffer + i));
                peak = a > peak ? a : peak;
            }
            position += n;
            if (position < dataEnd)
                return;
            if (!(peak > 0.00002f) || !std::isfinite(peak))
                return finish(State::silent);
            factor = kTarget / peak;
            files->remove(partPath);
            bool open;
            std::tie(open, out) = files->openFile(partPath, Files::kWriteCreateNew);
            if (!open || !files->seekFile(0, in))
                return finish(State::failed);
            position = 0;
            now = State::writing;
        }
        else if (now == State::writing)
        {
            // blocks end where the samples begin and end
            const uint32_t limit = position < dataStart ? dataStart : (position < dataEnd ? dataEnd : total);
            const uint32_t n = least(size, limit - position);
            if (n > 0 && files->readFile(buffer, n, in) != (int32_t)n)
                return finish(State::failed);
            if (position >= dataStart && position < dataEnd)
                for (uint32_t i = 0; i < n; i += bytes)
                    put(buffer + i);
            if (n > 0 && files->writeFile(buffer, n, out) != (int32_t)n)
                return finish(State::failed);
            position += n;
            if (position < total)
                return;
            files->closeFile(out);
            out = nullptr;
            finish(files->rename(partPath, toPath) ? State::done : State::failed);
        }
    }

    void cancel()
    {
        if (busy())
            finish(State::failed);
        now = State::idle;
    }

  private:
    static uint32_t least(uint32_t a, uint32_t b) { return a < b ? a : b; }
    static uint32_t le(const uint8_t* p, int n)
    {
        uint32_t v = 0;
        for (int i = 0; i < n; i++)
            v |= (uint32_t)p[i] << (8 * i);
        return v;
    }

    bool readHeader()
    {
        uint8_t b[40];
        if (total < 44 || files->readFile(b, 12, in) != 12 || memcmp(b, "RIFF", 4) != 0 || memcmp(b + 8, "WAVE", 4) != 0)
            return false;
        uint32_t at = 12;
        bytes = 0;
        for (int chunks = 0; chunks < 64 && at + 8 <= total; chunks++)
        {
            if (!files->seekFile(at, in) || files->readFile(b, 8, in) != 8)
                return false;
            const uint32_t size = le(b + 4, 4);
            if (memcmp(b, "data", 4) == 0)
            {
                if (bytes == 0)
                    return false;
                dataStart = at + 8;
                dataEnd = dataStart + least(size, total - dataStart); // some programs write a wrong size
                dataEnd -= (dataEnd - dataStart) % bytes;
                return dataEnd > dataStart;
            }
            if (memcmp(b, "fmt ", 4) == 0)
            {
                const uint32_t n = least(size, 40);
                if (n < 16 || files->readFile(b, n, in) != (int32_t)n)
                    return false;
                uint32_t tag = le(b, 2);
                const uint32_t bits = le(b + 14, 2);
                if (tag == 0xFFFE && n >= 26)
                    tag = le(b + 24, 2);
                isFloat = tag == 3;
                if (!((tag == 1 && (bits == 8 || bits == 16 || bits == 24 || bits == 32)) || (tag == 3 && bits == 32)))
                    return false;
                bytes = (uint8_t)(bits / 8);
            }
            if (size > total - at - 8)
                return false;
            at += 8 + size + (size & 1);
        }
        return false;
    }

    float get(const uint8_t* p) const
    {
        switch (bytes)
        {
            case 1: return (float)((int)p[0] - 128) / 128.0f;
            case 2: return (float)(int16_t)le(p, 2) / 32768.0f;
            case 3: return (float)((int32_t)(le(p, 3) << 8) >> 8) / 8388608.0f;
            default: break;
        }
        const uint32_t v = le(p, 4);
        if (!isFloat)
            return (float)(int32_t)v / 2147483648.0f;
        float f;
        memcpy(&f, &v, 4);
        return std::isfinite(f) ? f : 0.0f;
    }

    void put(uint8_t* p) const
    {
        const float f = get(p) * factor;
        uint32_t v;
        if (isFloat)
            memcpy(&v, &f, 4);
        else
        {
            static constexpr float kFull[5] = { 0.0f, 128.0f, 32768.0f, 8388608.0f, 2147483648.0f };
            v = (uint32_t)(int32_t)lroundf(f * kFull[bytes]); // never over: the loudest is at -0.3 dB
            if (bytes == 1)
                v += 128;
        }
        for (int i = 0; i < bytes; i++)
            p[i] = (uint8_t)(v >> (8 * i));
    }

    void finish(State result)
    {
        const bool part = out != nullptr;
        if (in != nullptr)
            files->closeFile(in);
        if (out != nullptr)
            files->closeFile(out);
        in = out = nullptr;
        if (part)
            files->remove(partPath);
        now = result;
    }

    Files* files = nullptr;
    const char *partPath = nullptr, *toPath = nullptr;
    typename Files::FileHandle in = nullptr, out = nullptr;
    uint32_t total = 0, dataStart = 0, dataEnd = 0, position = 0;
    float peak = 0.0f, factor = 1.0f;
    uint8_t bytes = 0;
    bool isFloat = false;
    State now = State::idle;
};

#endif /* EFFECTOR_WAVNORMALISE_H_ */
