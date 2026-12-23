#pragma once

// Simulation du circuit du WSG (Weird Sound Generator, Ray Wilson / Music From Outer Space, août 2007),
// composant par composant, d'après le schéma. Les numéros (R9, C5, Q1...) sont ceux du schéma (voix A).
//
// Chaque voix contient trois oscillateurs à trigger de Schmitt CD40106 :
//   Wacky (U1-B, C4)  : rapide ; bloque l'oscillateur Weird par la diode D1 (Wackiness),
//                       et peut aussi aller directement au mélange (Wacky Too) ;
//   Zany  (U1-C, C7)  : lent ; module l'oscillateur Weird par le transistor Q1 (Zaniness),
//                       avec un lissage par C15 (Unusual) ;
//   Weird (U1-A, C5)  : l'oscillateur entendu.
// Les deux voix sont mélangées puis passent dans le filtre passe-bande résonant « Oddness » (U2, LM741).
//
// Les basculements des oscillateurs sont calculés à leur instant exact, entre deux échantillons :
// pas de repliement audible et des hauteurs justes, même dans l'aigu.

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace wsg
{

struct VoiceControls
{
    // Boutons : 0 (graduation 0) à 1 (graduation 11)
    double wackyFreq = 0.5, zanyFreq = 0.5, zaniness = 0.5, weirdFreq = 0.5;
    bool wackiness = false, wackyToo = false, unusual = false;
};

struct Controls
{
    VoiceControls voice[2];
    double coarse = 0.5, fine = 0.5, reson = 0.5;
    double gain = 1.0;          // volume de sortie (ajout du plugin)
};

// Valeurs du schéma
constexpr double kBattery = 9.0;
constexpr double kPotFreq = 1.0e6, kPotZaniness = 100.0e3, kRseries = 4.7e3, kRoutput = 250.0;
constexpr double kCfast = 22.0e-9, kCslow = 1.0e-6;
// Seuils typiques du CD40106 (fiche technique : 5,9 V et 3,9 V sous 10 V), proportionnels à l'alimentation
constexpr double kHigh = 0.59, kLow = 0.39;

inline double potResistance (double x, double total) { return total * (1.0 - std::clamp (x, 0.0, 1.0)); }

// Fréquence d'un oscillateur RC à trigger de Schmitt, sans modulation (pour l'affichage)
inline double schmittFrequency (double knob, double cap, double extra = 0.0)
{
    const double period = (potResistance (knob, kPotFreq) + kRseries + extra) * cap
                          * std::log ((1.0 - kLow) / (1.0 - kHigh) * kHigh / kLow);
    return 1.0 / period;
}

// Fréquence centrale théorique du filtre Oddness (pour l'affichage)
inline double filterFrequency (double coarse, double fine)
{
    const double r = potResistance (coarse, 1.0e6) + potResistance (fine, 100.0e3) + 1.0e3;
    return 1.0 / (6.283185307179586 * std::sqrt (r * 10.0e6) * 470.0e-12);
}

//==============================================================================
// Oscillateur RC simple (Wacky et Zany) : charge et décharge exponentielles, résolues exactement
struct SchmittOsc
{
    double v = 0.0, tau = 1.0;
    bool high = true;

    double timeToFlip (double vdd) const
    {
        if (high) return v >= kHigh * vdd ? 0.0 : tau * std::log ((vdd - v) / (vdd * (1.0 - kHigh)));
        return v <= kLow * vdd ? 0.0 : tau * std::log (v / (kLow * vdd));
    }
    void advance (double dt, double vdd)
    {
        const double target = high ? vdd : 0.0;
        v = target + (v - target) * std::exp (-dt / tau);
    }
};

//==============================================================================
class Voice
{
public:
    void reset (double capSpread, double startPhase)
    {
        spread = capSpread;
        wacky.v = kBattery * (0.40 + 0.18 * startPhase);
        zany.v  = kBattery * (0.40 + 0.10 * startPhase);
        wacky.high = zany.high = outHigh = true;
        vCap = kBattery * 0.42;
        vUnusual = 0.0;
        vb = 0.0;
        vc = kBattery;
    }

    void setControls (const VoiceControls& c, double pitchRatio)
    {
        wacky.tau = (potResistance (c.wackyFreq, kPotFreq) + kRseries) * kCfast * spread / pitchRatio;
        zany.tau  = (potResistance (c.zanyFreq, kPotFreq) + kRseries) * kCslow * (2.0 - spread);
        rWeird    = potResistance (c.weirdFreq, kPotFreq) + kRseries;       // R9 + R14
        cWeird    = kCfast * (2.0 - spread) / pitchRatio;                   // C5
        amount    = std::clamp (c.zaniness, 0.0, 1.0);                      // R18
        rWiper    = kPotZaniness * amount * (1.0 - amount);
        gate = c.wackiness;
        mixWacky = c.wackyToo;
        smooth = c.unusual;
    }

    // Avance d'un pas ; renvoie la moyenne exacte sur ce pas des tensions envoyées au mélange
    double step (double h, double vdd)
    {
        // Sous 2,5 V environ, le CD40106 n'oscille plus
        if (vdd < 2.5) return 0.0;

        clampCaps (vdd);
        double left = h, sum = 0.0;
        for (int guard = 0; guard < 24 && left > 0.0; ++guard)
        {
            const double tw = wacky.timeToFlip (vdd), tz = zany.timeToFlip (vdd);
            double dt = std::min (left, std::min (tw, tz));

            const double base = zany.high ? vdd * amount : 0.0;
            const double before = vCap;
            double after = solveStep (before, dt, vdd, base);

            bool flips = outHigh ? after >= kHigh * vdd : after <= kLow * vdd;
            if (flips && dt > 0.0)
            {
                const double limit = (outHigh ? kHigh : kLow) * vdd;
                const double span = after - before;
                const double frac = std::abs (span) > 1.0e-12 ? std::clamp ((limit - before) / span, 0.0, 1.0) : 0.0;
                dt *= frac;
                if (dt > 0.0) solveStep (before, dt, vdd, base);
                after = limit;
            }
            vCap = after;

            sum += dt * ((outHigh ? vdd : 0.0) + (mixWacky && wacky.high ? vdd : 0.0));
            if (smooth)     // C15 relié à la masse
                vUnusual += dt / kCslow * ((base - vUnusual) / (rWiper + 47.0e3) - (vUnusual - vb) / 47.0e3);

            wacky.advance (dt, vdd);
            zany.advance (dt, vdd);
            if (flips)       outHigh = ! outHigh;
            if (dt >= tw)    { wacky.v = (wacky.high ? kHigh : kLow) * vdd; wacky.high = ! wacky.high; }
            if (dt >= tz)    { zany.v  = (zany.high  ? kHigh : kLow) * vdd; zany.high  = ! zany.high; }
            left -= dt;
        }
        return sum / h;
    }

private:
    void clampCaps (double vdd)   // diodes de protection des entrées CMOS
    {
        vCap    = std::clamp (vCap, 0.0, vdd);
        wacky.v = std::clamp (wacky.v, 0.0, vdd * 0.999);
        zany.v  = std::clamp (zany.v, 0.0, vdd * 0.999);
    }

    // Intégration implicite d'ordre 2 (SDIRK, stable) de la tension de C5
    double solveStep (double v0, double dt, double vdd, double base)
    {
        if (dt <= 0.0) return v0;

        // Transistor et diode bloqués : simple circuit RC, solution exacte
        const bool diodeOn = gate && ! wacky.high && v0 > 0.1;
        const double vSrc = smooth ? vUnusual : base;
        if (! diodeOn && vSrc < (outHigh ? v0 : 0.0) + 0.3)
        {
            const double target = outHigh ? vdd : 0.0;
            vb = vSrc;
            const double r = rWeird + kRseries + kRoutput;
            const double v = target + (v0 - target) * std::exp (-dt / (r * cWeird));
            vc = v + (target - v) * rWeird / r;
            return v;
        }

        constexpr double g = 0.2928932188134524;
        const double s1 = solveNodes (v0, g * dt, vdd, base);
        const double k1 = (s1 - v0) / (g * dt);
        return solveNodes (v0 + (1.0 - g) * dt * k1, g * dt, vdd, base);
    }

    static double expLim (double x, double& slope)     // exponentielle prolongée en droite (convergence)
    {
        constexpr double top = 34.0;
        if (x > top) { slope = std::exp (top); return slope * (1.0 + x - top); }
        slope = std::exp (x);
        return slope;
    }

    // Tensions de l'émetteur (= C5), de la base et du collecteur de Q1, par la méthode de Newton.
    // Transistor 2N3904 : modèle d'Ebers-Moll complet, car il conduit dans les deux sens ici
    // (il charge C5 quand la sortie est haute, il le décharge quand elle est basse).
    double solveNodes (double hist, double dt, double vdd, double base)
    {
        constexpr double Is = 6.7e-15, bf = 300.0, br = 0.74, vt = 0.02585;
        constexpr double gc = 1.0 / (kRseries + kRoutput);          // R7 + sortie CMOS
        const double vOut = outHigh ? vdd : 0.0;
        const double gCap = cWeird / dt, gw = 1.0 / rWeird;
        const double vSrc = smooth ? vUnusual : base;
        const double gb = smooth ? 1.0 / 47.0e3 : 1.0 / (rWiper + 94.0e3);   // R19 + R33
        const bool diodeOn = gate && ! wacky.high;

        double ve = hist;
        vb = std::min (vb, std::min (ve, vc) + 0.75);
        for (int it = 0; it < 40; ++it)
        {
            double sbe, sbc;
            const double ebe = expLim ((vb - ve) / vt, sbe), ebc = expLim ((vb - vc) / vt, sbc);
            const double gF = Is * sbe / vt, gR = Is * sbc / vt;
            const double ic = Is * (ebe - ebc) - Is / br * (ebc - 1.0);
            const double ib = Is / bf * (ebe - 1.0) + Is / br * (ebc - 1.0);

            // D1 (1N914) en série avec la sortie de U1-B : coude vers 0,55 V puis environ 250 ohms
            double id = 0.0, gd = 0.0;
            if (diodeOn)
            {
                const double x = (ve - 0.55) / 0.05;
                id = x > 30.0 ? x * 0.05 / 250.0 : 0.05 * std::log1p (std::exp (x)) / 250.0;
                gd = (x > 30.0 ? 1.0 : 1.0 / (1.0 + std::exp (-x))) / 250.0;
            }

            const double fe = gCap * (ve - hist) + id + gw * (ve - vc) - ic - ib;
            const double fb = gb * (vb - vSrc) + ib;
            const double fc = gc * (vc - vOut) + gw * (vc - ve) + ic;

            const double icb = gF - gR - gR / br, ice = -gF, icc = gR + gR / br;
            const double ibb = gF / bf + gR / br, ibe = -gF / bf, ibc = -gR / br;

            const double a11 = gCap + gd + gw - ice - ibe, a12 = -icb - ibb, a13 = -gw - icc - ibc;
            const double a21 = ibe, a22 = gb + ibb, a23 = ibc;
            const double a31 = -gw + ice, a32 = icb, a33 = gc + gw + icc;

            const double c1 = a22 * a33 - a23 * a32, c2 = a23 * a31 - a21 * a33, c3 = a21 * a32 - a22 * a31;
            const double det = a11 * c1 + a12 * c2 + a13 * c3;
            double de = -(fe * c1 + fb * (a13 * a32 - a12 * a33) + fc * (a12 * a23 - a13 * a22)) / det;
            double db = -(fe * c2 + fb * (a11 * a33 - a13 * a31) + fc * (a13 * a21 - a11 * a23)) / det;
            double dc = -(fe * c3 + fb * (a12 * a31 - a11 * a32) + fc * (a11 * a22 - a12 * a21)) / det;

            const double biggest = std::max ({ std::abs (de), std::abs (db), std::abs (dc) });
            // Près des jonctions conductrices, on limite l'avancée pour rester stable
            const bool conducting = gF + gR > 1.0e-9 || std::max (vb + db - ve - de, vb + db - vc - dc) > 0.75;
            const double lim = conducting ? 0.4 : 20.0;
            const double k = biggest > lim ? lim / biggest : 1.0;
            ve += k * de; vb += k * db; vc += k * dc;
            if (biggest < 3.0e-4) break;     // convergence quadratique : l'erreur restante est bien plus petite
        }
        return ve;
    }

    SchmittOsc wacky, zany;
    double spread = 1.0, rWeird = 1.0e5, cWeird = kCfast, amount = 0.5, rWiper = 25.0e3;
    double vCap = 0.0, vUnusual = 0.0, vb = 0.0, vc = 0.0;
    bool outHigh = true, gate = false, mixWacky = false, smooth = false;
};

//==============================================================================
// Filtre Oddness : passe-bande à contre-réaction en T autour du LM741.
// Système linéaire à 4 états (C1, C2, C3, sortie de l'ampli), résolu par exponentielle de matrice.
class OddnessFilter
{
public:
    void reset() { x.fill (0.0); }

    void setup (double h, double coarse, double fine, double reson)
    {
        constexpr double R11 = 750.0e3, R4 = 10.0e6, C1 = 0.1e-6, C2 = 470.0e-12, C3 = 470.0e-12;
        constexpr double wu = 6.283185307179586 * 1.0e6;                     // gain-bande du LM741 : 1 MHz
        const double rf = potResistance (coarse, 1.0e6) + potResistance (fine, 100.0e3) + 1.0e3;   // R3 + R31 + R8
        const double pot = potResistance (reson, 500.0e3) + 100.0;
        const double rr = pot * 470.0e3 / (pot + 470.0e3);                    // R32 // R35

        const double g11 = 1.0 / R11, g4 = 1.0 / R4, gr = 1.0 / rr, gf = 1.0 / rf, gs = g11 + g4 + gr;
        // Colonnes : vC1, vC2, vC3, vo, entrée
        const double m[5] { -g11 / gs, gr / gs, gr / gs, (g4 + gr) / gs, g11 / gs };
        double a[5][5] {};
        for (int j = 0; j < 5; ++j)
        {
            const double ir  = gr * (m[j] - (j == 1 || j == 2 || j == 3 ? 1.0 : 0.0));
            const double i11 = g11 * ((j == 4 ? 1.0 : 0.0) - (j == 0 ? 1.0 : 0.0) - m[j]);
            a[0][j] = h * i11 / C1;
            a[1][j] = h * ir / C2;
            a[2][j] = h * (ir - gf * (j == 2 || j == 3 ? 1.0 : 0.0)) / C3;
            a[3][j] = -h * wu * m[j];
        }
        expm (a);
        for (int i = 0; i < 4; ++i)
            for (int j = 0; j < 5; ++j) ad[i][j] = a[i][j];
    }

    double process (double u, double headroom)
    {
        std::array<double, 4> y;
        for (int i = 0; i < 4; ++i)
            y[(size_t) i] = ad[i][0] * x[0] + ad[i][1] * x[1] + ad[i][2] * x[2] + ad[i][3] * x[3] + ad[i][4] * u;
        y[3] = std::clamp (y[3], -headroom, headroom);
        x = y;
        return y[3];
    }

private:
    static void expm (double (&a)[5][5])
    {
        double norm = 0.0;
        for (auto& row : a) { double s = 0.0; for (double v : row) s += std::abs (v); norm = std::max (norm, s); }
        int squarings = 0;
        while (norm > 0.25) { norm *= 0.5; ++squarings; }
        const double scale = std::ldexp (1.0, -squarings);

        double r[5][5] {}, t[5][5] {};
        for (int i = 0; i < 5; ++i) { r[i][i] = t[i][i] = 1.0; for (auto& v : a[i]) v *= scale; }
        for (int n = 1; n <= 10; ++n)
        {
            multiply (t, a);
            for (int i = 0; i < 5; ++i) for (int j = 0; j < 5; ++j) { t[i][j] /= n; r[i][j] += t[i][j]; }
        }
        for (int i = 0; i < squarings; ++i) multiply (r, r);
        for (int i = 0; i < 5; ++i) for (int j = 0; j < 5; ++j) a[i][j] = r[i][j];
    }
    static void multiply (double (&a)[5][5], const double (&b)[5][5])
    {
        double c[5][5] {};
        for (int i = 0; i < 5; ++i) for (int k = 0; k < 5; ++k) for (int j = 0; j < 5; ++j) c[i][j] += a[i][k] * b[k][j];
        for (int i = 0; i < 5; ++i) for (int j = 0; j < 5; ++j) a[i][j] = c[i][j];
    }

    std::array<double, 4> x {};
    double ad[4][5] {};
};

//==============================================================================
class Engine
{
public:
    static constexpr int halfTaps = 16;     // retard du filtre de décimation, en échantillons

    void prepare (double sampleRate)
    {
        fs = sampleRate > 0 ? sampleRate : 48000.0;
        os = std::max (1, (int) std::ceil (176000.0 / fs));
        h = 1.0 / (fs * os);

        const int n = 2 * halfTaps * os + 1;
        fir.assign ((size_t) n, 0.0);
        double sum = 0.0;
        for (int i = 0; i < n; ++i)
        {
            const double t = (double) (i - halfTaps * os) / os, w = (double) i / (n - 1);
            const double sinc = i == halfTaps * os ? 1.0 : std::sin (kPi * 0.92 * t) / (kPi * 0.92 * t);
            const double win = 0.35875 - 0.48829 * std::cos (2 * kPi * w) + 0.14128 * std::cos (4 * kPi * w) - 0.01168 * std::cos (6 * kPi * w);
            sum += fir[(size_t) i] = sinc * win;
        }
        for (auto& c : fir) c /= sum;
        line.assign ((size_t) n * 2, 0.0);
        pos = 0;

        // Deux voix légèrement dépareillées, comme de vrais condensateurs à 5 % (sinon elles seraient jumelles)
        voices[0].reset (1.012, 0.1);
        voices[1].reset (0.979, 0.6);
        filter.reset();
        vdd = power ? kBattery : 0.0;
        dcX = dcY = 0.0;
        tick = 0;
        now = target;
        ratioNow = ratio;
    }

    void setControls (const Controls& c) { target = c; }
    void setPower (bool on)              { power = on; }
    void setPitchRatio (double r)        { ratio = r; }

    void render (float* out, int numSamples)
    {
        const double smoothing = 1.0 - std::exp (-(double) controlPeriod / (0.012 * fs));
        const double charge = 1.0 - std::exp (-h / 0.002);        // pile + C11 à l'allumage
        const double drain = std::exp (-h / 1.3);                 // C11 se vide à l'extinction
        const double dcCoef = std::exp (-h / 0.020);              // C6 dans une entrée de 20 k

        for (int s = 0; s < numSamples; ++s)
        {
            if (tick-- <= 0) { tick = controlPeriod - 1; updateControls (smoothing); }

            for (int k = 0; k < os; ++k)
            {
                if (power) vdd += (kBattery - vdd) * charge; else vdd *= drain;
                const double mix = (voices[0].step (h, vdd) + voices[1].step (h, vdd)) * 1.0e-3;   // 1M / 1K (R10)
                const double headroom = std::max (0.0, vdd - 1.0 - 0.5 * kBattery);
                const double y = filter.process (mix, headroom);
                dcY = dcCoef * (dcY + y - dcX);
                dcX = y;

                const size_t n = fir.size();
                pos = pos == 0 ? n - 1 : pos - 1;
                line[pos] = line[pos + n] = dcY;
            }
            double acc = 0.0;
            for (size_t i = 0; i < fir.size(); ++i) acc += fir[i] * line[pos + i];
            out[s] = (float) limit (acc * outputScale * now.gain);
        }
    }

private:
    static constexpr double kPi = 3.141592653589793;
    static constexpr int controlPeriod = 32;
    static constexpr double outputScale = 2.0;       // volts de l'appareil -> niveau numérique

    static double limit (double x)                   // sécurité : intact sous 0,7, plafonne à 1
    {
        const double a = std::abs (x);
        return a <= 0.7 ? x : std::copysign (0.7 + 0.3 * std::tanh ((a - 0.7) / 0.3), x);
    }

    void updateControls (double k)
    {
        auto glide = [k] (double& v, double t) { v = std::abs (t - v) < 1.0e-6 ? t : v + k * (t - v); };
        const double oldC = now.coarse, oldF = now.fine, oldR = now.reson;
        for (int i = 0; i < 2; ++i)
        {
            auto& n = now.voice[i];
            const auto& t = target.voice[i];
            glide (n.wackyFreq, t.wackyFreq);
            glide (n.zanyFreq, t.zanyFreq);
            glide (n.zaniness, t.zaniness);
            glide (n.weirdFreq, t.weirdFreq);
            n.wackiness = t.wackiness;
            n.wackyToo = t.wackyToo;
            n.unusual = t.unusual;
        }
        glide (now.coarse, target.coarse);
        glide (now.fine, target.fine);
        glide (now.reson, target.reson);
        glide (now.gain, target.gain);
        ratioNow = ratio;
        for (int i = 0; i < 2; ++i) voices[i].setControls (now.voice[i], ratioNow);
        if (std::abs (oldC - now.coarse) + std::abs (oldF - now.fine) + std::abs (oldR - now.reson) + std::abs (filterH - h) > 0.0)
        {
            filter.setup (h, now.coarse, now.fine, now.reson);
            filterH = h;
        }
    }

    double fs = 48000.0, h = 1.0 / 192000.0, filterH = 0.0;
    int os = 4, tick = 0;
    Controls target, now;
    double ratio = 1.0, ratioNow = 1.0;
    bool power = true;
    double vdd = kBattery, dcX = 0.0, dcY = 0.0;
    Voice voices[2];
    OddnessFilter filter;
    std::vector<double> fir, line;
    size_t pos = 0;
};

} // namespace wsg
