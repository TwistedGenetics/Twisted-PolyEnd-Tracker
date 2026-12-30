#ifndef ONE_CALL_BUFFER_H_
#define ONE_CALL_BUFFER_H_

#include <cstdint>

// Twisted: 48 KB of external RAM shared by work that starts and ends inside one call from the main loop and needs nothing of it
// afterwards. Users: the CRAFTY wavetable reader, Capture, the zoomed waveform, the theme file, the lists of
// effects, themes and fonts (SubfolderList). It is handed out by
// OneCallUse only: while one user has it, a second one, or one in an interrupt, gets nothing and must give up its work. A user
// must write what it reads: the last user's data is still there.
constexpr uint32_t kOneCallBufferBytes = 48 * 1024;

class OneCallUse
{
  public:
    OneCallUse();
    ~OneCallUse() { release(); }
    OneCallUse(const OneCallUse&) = delete;
    OneCallUse& operator=(const OneCallUse&) = delete;

    explicit operator bool() const { return mine; }
    void release();
    template<typename T>
    T* as() const
    {
        static_assert(sizeof(T) <= kOneCallBufferBytes && alignof(T) <= 32);
        return mine ? static_cast<T*>(memory()) : nullptr;
    }

  private:
    static void* memory();
    bool mine;
};

#endif
