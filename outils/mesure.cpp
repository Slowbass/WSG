// Contrôles du moteur : fréquences, convergence, robustesse, niveaux, charge processeur.
// g++ -std=c++17 -O2 -Isrc outils/mesure.cpp -o mesure && ./mesure
#include "WsgEngine.h"
#include <chrono>
#include <cstdio>
#include <random>

static double measureFrequency (wsg::Voice& v, double h, double seconds)
{
    // compte les fronts montants de la sortie moyenne
    int edges = 0; double first = 0, last = 0; bool was = false; double t = 0;
    for (long i = 0; i < (long) (seconds / h); ++i, t += h)
    {
        const double y = v.step (h, 9.0); const bool on = y > 4.5;
        if (on && ! was) { const double te = t + h * (1 - y / 9.0); if (++edges == 1) first = te; last = te; }
        was = on;
    }
    return edges > 1 ? (edges - 1) / (last - first) : 0.0;
}

int main()
{
    std::puts ("Weird seul (Zaniness 0) : bouton, theorie, mesure");
    for (double k : { 0.0, 5.5, 9.0, 10.5, 11.0 })
    {
        wsg::VoiceControls c; c.zaniness = 0; c.weirdFreq = k / 11;
        wsg::Voice v; v.reset (1.0, 0); v.setControls (c, 1.0);
        std::printf ("  %4.1f  %8.1f  %8.1f Hz\n", k, wsg::schmittFrequency (k / 11, wsg::kCfast, wsg::kRseries + wsg::kRoutput), measureFrequency (v, 1.0 / 192000, 1.0));
    }
    std::puts ("Convergence, transistor passant : frequence au pas normal / au pas 32 fois plus fin");
    for (double z : { 0.15, 0.3, 0.6, 1.0 }) for (double w : { 0.1, 0.9 })
    {
        double f[2]; int i = 0;
        for (double h : { 1.0 / 192000, 1.0 / 6144000 })
        {
            wsg::VoiceControls c; c.zaniness = z; c.weirdFreq = w; c.zanyFreq = 0;
            wsg::Voice v; v.reset (1.0, 0); v.setControls (c, 1.0);
            f[i++] = measureFrequency (v, h, 0.15);
        }
        std::printf ("  zaniness %.2f weird %.1f : %8.1f / %8.1f\n", z, w, f[0], f[1]);
    }

    std::mt19937 rng (7); std::uniform_real_distribution<double> u (0, 1);
    double worst = 0, slow = 0; int bad = 0, quiet = 0, n = 0;
    std::vector<double> levels;
    for (int rate : { 44100, 48000, 96000, 192000 })
        for (int t = 0; t < 25; ++t)
        {
            wsg::Engine e; wsg::Controls c;
            for (auto& v : c.voice)
            {
                auto knob = [&] { const double r = u (rng); return r < 0.1 ? 0.0 : r > 0.9 ? 1.0 : u (rng); };
                v.wackyFreq = knob(); v.zanyFreq = knob(); v.zaniness = knob(); v.weirdFreq = knob();
                v.wackiness = u (rng) > .5; v.wackyToo = u (rng) > .5; v.unusual = u (rng) > .5;
            }
            c.coarse = u (rng); c.fine = u (rng); c.reson = u (rng);
            e.setControls (c); e.prepare (rate);
            std::vector<float> b ((size_t) rate);
            const auto t0 = std::chrono::steady_clock::now();
            e.render (b.data(), rate);
            slow = std::max (slow, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
            e.setPower (false); std::vector<float> off ((size_t) rate * 3); e.render (off.data(), rate * 3);
            double r = 0, p = 0; bool ok = true;
            for (float x : b) { ok &= std::isfinite (x); r += x * x; p = std::max (p, (double) std::abs (x)); }
            for (float x : off) ok &= std::isfinite (x);
            if (! ok) ++bad;
            r = std::sqrt (r / rate); levels.push_back (20 * std::log10 (r + 1e-9));
            if (r < 1e-3) ++quiet;
            if (std::abs (off.back()) > 1e-4) std::printf ("  residu a l'extinction %g\n", off.back());
            worst = std::max (worst, p); ++n;
        }
    std::sort (levels.begin(), levels.end());
    std::printf ("%d reglages au hasard : %d invalides, %d presque muets, crete max %.3f\n", n, bad, quiet, worst);
    std::printf ("niveau RMS dB : mini %.1f, 10%% %.1f, median %.1f, 90%% %.1f, maxi %.1f\n", levels.front(), levels[levels.size() / 10], levels[levels.size() / 2], levels[levels.size() * 9 / 10], levels.back());
    std::printf ("charge processeur maximale : %.1f %% d'un coeur\n", slow * 100);
}
