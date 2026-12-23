// Démonstration sonore : cinq réglages enchaînés, avec quelques gestes sur les boutons.
// ./demo sortie.raw  (flottants 32 bits, mono, 48 kHz)
#include "WsgEngine.h"
#include <cstdio>

int main (int argc, char** argv)
{
    if (argc < 2) return 1;
    constexpr int rate = 48000, block = 64;
    wsg::Engine e;
    auto k = [] (double x) { return x / 11.0; };
    std::vector<float> all;
    bool first = true;

    auto scene = [&] (wsg::Controls c, double seconds, auto gesture)
    {
        const int n = (int) (seconds * rate / block);
        double sum = 0, peak = 0;
        for (int i = 0; i < n; ++i)
        {
            wsg::Controls now = c;
            gesture (now, (double) i / n);
            e.setControls (now);
            e.setPower (i < n - (int) (0.35 * rate / block));
            if (first) { e.prepare (rate); first = false; }
            float b[block];
            e.render (b, block);
            for (float x : b) { all.push_back (x); sum += x * x; peak = std::max (peak, (double) std::abs (x)); }
        }
        std::printf ("RMS %.1f dB, crete %.2f\n", 10 * std::log10 (sum / (n * block)), peak);
    };

    // Ordre des boutons : Wacky, Zany, Zaniness, Weird, puis Wackiness, Wacky Too, Unusual
    scene ({ { { k(5), k(3), k(4.5), k(8.5), false, false, true }, { k(2), k(8), k(3.5), k(6), true, false, false } }, k(9), k(5.5), k(7) }, 4,
           [&] (wsg::Controls&, double) {});
    scene ({ { { k(5), k(9.7), k(6), k(7), false, false, false }, { k(5), k(9), k(5), k(8), false, false, false } }, k(8), k(5), k(10.5) }, 4,
           [&] (wsg::Controls& c, double t) { c.coarse = k (6 + 5 * t); });
    scene ({ { { k(1), k(0), k(7), k(10), true, true, true }, { k(8), k(2), k(3), k(9.5), true, false, true } }, k(10), k(5), k(10) }, 4,
           [&] (wsg::Controls& c, double t) { c.voice[0].wackyFreq = k (1 + 8 * t); });
    scene ({ { { k(5), k(10.9), k(8), k(9), false, false, false }, { k(5), k(10.6), k(6), k(5), false, false, true } }, k(10.5), k(8), k(9) }, 4,
           [&] (wsg::Controls& c, double t) { c.voice[0].zaniness = k (3 + 7 * t); });
    scene ({ { { k(0), k(2), k(0), k(0), false, true, false }, { k(0.5), k(5), k(3.4), k(1), true, true, true } }, k(4), k(5), k(9) }, 4,
           [&] (wsg::Controls& c, double t) { c.coarse = k (2 + 9 * t * t); });

    if (auto* f = std::fopen (argv[1], "wb")) { std::fwrite (all.data(), 4, all.size(), f); std::fclose (f); }
}
