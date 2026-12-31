#ifndef EFFECTOR_ROOTFINDER_H_
#define EFFECTOR_ROOTFINDER_H_

// Twisted (TG-043): the note a sample was recorded at. No Tracker code in here: tools/fx/test_root_finder.cpp runs the same
// source on a computer. YIN (de Cheveigne and Kawahara, 2002) at several places of the sample; they have to agree.

#include <cmath>
#include <cstdint>

class RootFinder
{
  public:
    static constexpr int kLongest = 1700;  // samples of one period: 26 Hz at 44.1 kHz
    static constexpr int kWindow = 2400;
    static constexpr int kPiece = kWindow + kLongest + 2; // what is read at each place
    static constexpr int kPlaces = 12;

    int16_t in[kPiece]; // the caller reads into this, then calls listen()

    void start(float sampleRate)
    {
        rate = sampleRate;
        heard = 0;
        loudest = 0.0f;
    }

    void listen(int count)
    {
        if (count < kPiece || heard >= kPlaces)
            return;
        float power = 0.0f, middle = 0.0f;
        for (int i = 0; i < kPiece; i++)
            middle += (float)in[i];
        middle /= (float)kPiece;
        for (int i = 0; i < kPiece; i++)
            power += ((float)in[i] - middle) * ((float)in[i] - middle);
        power = sqrtf(power / (float)kPiece);
        if (power < 30.0f)
            return;
        // how much the sample differs from itself, moved by each length
        float sum = 0.0f;
        for (int lag = 1; lag <= kLongest; lag++)
        {
            float d = 0.0f;
            for (int i = 0; i < kWindow; i += 2)
            {
                const float e = (float)(in[i] - in[i + lag]);
                d += e * e;
            }
            sum += d;
            differs[lag] = sum > 0.0f ? d * (float)lag / sum : 1.0f;
        }
        const int shortest = (int)(rate / 2100.0f) > 2 ? (int)(rate / 2100.0f) : 2;
        int best = 0;
        for (int lag = shortest; lag < kLongest && !best; lag++)
            if (differs[lag] < 0.12f)
                best = lag;
        if (!best)
            return;
        for (int lag = best, end = best + best / 8 + 2; lag <= end && lag < kLongest; lag++) // the bottom of that dip
            if (differs[lag] < differs[best])
                best = lag;
        // several periods measure one more exactly
        float period = lowest(best);
        for (int n = 2; n * period < (float)(kLongest - 2); n++)
        {
            int at = (int)(n * period + 0.5f);
            while (at > 2 && differs[at - 1] < differs[at])
                at--;
            while (at < kLongest - 1 && differs[at + 1] < differs[at])
                at++;
            const float longer = lowest(at) / (float)n;
            if (differs[at] > 0.2f || fabsf(longer - period) * (float)n > 1.5f) // falls between two samples, or another dip
                continue;
            period = longer;
        }
        note[heard] = 69.0f + 12.0f * log2f(rate / period / 440.0f);
        level[heard++] = power;
        loudest = power > loudest ? power : loudest;
    }

    // MIDI note with its fraction; false: no steady pitch
    bool result(float& root) const
    {
        int best = -1, most = 0, counted = 0;
        for (int i = 0; i < heard; i++)
        {
            if (level[i] < 0.1f * loudest)
                continue;
            counted++;
            int same = 0;
            for (int k = 0; k < heard; k++)
                same += level[k] >= 0.1f * loudest && fabsf(note[k] - note[i]) < 0.35f;
            if (same > most)
            {
                most = same;
                best = i;
            }
        }
        if (most < 2 || most * 2 <= counted)
            return false;
        float sum = 0.0f, weight = 0.0f;
        for (int k = 0; k < heard; k++)
            if (level[k] >= 0.1f * loudest && fabsf(note[k] - note[best]) < 0.35f)
            {
                sum += note[k] * level[k];
                weight += level[k];
            }
        root = sum / weight;
        return true;
    }

    // Semitones and cents to the nearest C
    static void toC(float root, int& semitones, int& cents)
    {
        const float up = 12.0f * floorf(root / 12.0f + 0.5f) - root;
        semitones = (int)lroundf(up);
        cents = (int)lroundf((up - (float)semitones) * 100.0f);
    }

  private:
    float lowest(int lag) const // between the samples
    {
        const float a = differs[lag - 1], b = differs[lag], c = differs[lag + 1], bend = a - 2.0f * b + c;
        return (float)lag + (lag > 1 && bend > 0.0f ? 0.5f * (a - c) / bend : 0.0f);
    }

    float rate = 44100.0f, loudest = 0.0f;
    float differs[kLongest + 2];
    float note[kPlaces], level[kPlaces];
    int heard = 0;
};

#endif // EFFECTOR_ROOTFINDER_H_
