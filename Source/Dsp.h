#pragma once
// Bloques DSP sin dependencias de JUCE.
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace vr
{
constexpr float kPi = 3.14159265358979f;

inline float wrap01 (float x) noexcept { return x - std::floor (x); }
inline float lerp (float a, float b, float t) noexcept { return a + (b - a) * t; }
inline float semis (float s) noexcept { return std::exp2 (s / 12.0f); }
inline float smoothstep (float t) noexcept { t = std::clamp (t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
inline float triangle (float p) noexcept { return 4.0f * std::abs (wrap01 (p + 0.25f) - 0.5f) - 1.0f; }

//==============================================================================
// Correcciones band-limited: t = distancia al borde en muestras.
inline float blep (float t) noexcept      // escalon unidad
{
    if (t >= 0.0f && t < 1.0f)  { const float u = 1.0f - t; return -0.5f * u * u; }
    if (t < 0.0f && t > -1.0f)  { const float u = 1.0f + t; return  0.5f * u * u; }
    return 0.0f;
}
inline float blamp (float t) noexcept     // cambio de pendiente unidad (por muestra)
{
    const float a = std::abs (t);
    if (a >= 1.0f) return 0.0f;
    const float u = 1.0f - a;
    return u * u * u / 6.0f;
}
inline float edge (float p, float e, float dt) noexcept
{
    float d = p - e;
    d -= std::floor (d + 0.5f);
    return d / dt;
}

/** La onda clave del hoover: rampa AND pulso una octava por encima.
    El pulso abre dos "agujeros" en cada ciclo de la sierra. w=1 -> sierra normal.
    Ademas de los saltos (BLEP) hay cambios de pendiente (BLAMP). */
inline float choppedSaw (float p, float dt, float w) noexcept
{
    w = std::clamp (w, 0.04f, 0.985f);
    const float h = 0.5f * w;
    const bool open = p < h || (p >= 0.5f && p < 0.5f + h);
    float y = open ? p : 0.0f;

    const float t0 = edge (p, 0.0f, dt), t1 = edge (p, h, dt),
                t2 = edge (p, 0.5f, dt), t3 = edge (p, 0.5f + h, dt);
    y += dt * (blamp (t0) + blamp (t2) - blamp (t1) - blamp (t3));
    y += -h * blep (t1) + 0.5f * blep (t2) - (0.5f + h) * blep (t3);

    return 2.0f * (y - 0.25f * w * (1.0f + w));   // sin componente continua
}
inline float saw (float p, float dt) noexcept     { return 2.0f * p - 1.0f - 2.0f * blep (edge (p, 0.0f, dt)); }
inline float pulse (float p, float dt, float w) noexcept
{
    return (p < w ? 1.0f : -1.0f) + 2.0f * blep (edge (p, 0.0f, dt)) - 2.0f * blep (edge (p, w, dt))
           - (2.0f * w - 1.0f);
}

//==============================================================================
/** tanh con antialiasing por antiderivada (ADAA de primer orden). */
struct AdaaTanh
{
    double x1 = 0, f1 = 0;
    static double F (double x) noexcept { const double a = std::abs (x); return a + std::log1p (std::exp (-2.0 * a)) - 0.6931471805599453; }
    void reset() noexcept { x1 = f1 = 0; }
    float operator() (float in) noexcept
    {
        const double x = in, f = F (x), d = x - x1;
        const double y = std::abs (d) > 1.0e-4 ? (f - f1) / d : std::tanh (0.5 * (x + x1));
        x1 = x; f1 = f;
        return (float) y;
    }
};

/** Filtro de estado variable ZDF con saturacion suave del estado: aulla sin explotar. */
struct Svf
{
    float s1 = 0, s2 = 0, g = 0.1f, k = 1, a1 = 1, a2 = 0, a3 = 0, lp = 0, bp = 0, hp = 0;
    void reset() noexcept { s1 = s2 = lp = bp = hp = 0; }
    void set (float fc, float q, float sr) noexcept
    {
        g = std::tan (kPi * std::clamp (fc, 15.0f, sr * 0.42f) / sr);
        k = 1.0f / q;
        a1 = 1.0f / (1.0f + g * (g + k)); a2 = g * a1; a3 = g * a2;
    }
    static float sat (float x) noexcept { return x / std::sqrt (1.0f + 0.04f * x * x); }
    void process (float in) noexcept
    {
        const float v3 = in - s2;
        bp = a1 * s1 + a2 * v3;
        lp = s2 + a2 * s1 + a3 * v3;
        hp = in - k * bp - lp;
        s1 = sat (2.0f * bp - s1);
        s2 = 2.0f * lp - s2;
    }
};

struct OnePole
{
    float z = 0, a = 1;
    void set (float fc, float sr) noexcept { a = 1.0f - std::exp (-2.0f * kPi * std::min (fc, 0.45f * sr) / sr); }
    float lp (float x) noexcept { return z += a * (x - z); }
    float hp (float x) noexcept { return x - lp (x); }
};

struct Smooth
{
    float v = 0, target = 0, a = 1;
    void prepare (float ms, float sr) noexcept { a = 1.0f - std::exp (-1000.0f / (ms * sr)); }
    void snap (float x) noexcept { v = target = x; }
    float next() noexcept { return v += a * (target - v); }
};

//==============================================================================
struct Adsr
{
    enum Stage { idle, attack, decay, release };
    Stage stage = idle;
    float level = 0, aInc = 1, dCoef = 0, rCoef = 0, sus = 1;

    void set (float a, float d, float s, float r, float sr) noexcept
    {
        aInc  = 1.0f / std::max (1.0f, a * sr);
        dCoef = std::exp (-4.6f / std::max (1.0f, d * sr));
        rCoef = std::exp (-6.9f / std::max (1.0f, r * sr));
        sus = s;
    }
    void on() noexcept  { stage = attack; }          // parte del nivel actual: sin clic al robar voz
    void off() noexcept { if (stage != idle) stage = release; }
    void kill() noexcept { stage = idle; level = 0; }
    bool active() const noexcept { return stage != idle; }
    float next() noexcept
    {
        switch (stage)
        {
            case attack:  level += aInc; if (level >= 1.0f) { level = 1.0f; stage = decay; } break;
            case decay:   level = sus + (level - sus) * dCoef; break;
            case release: level *= rCoef; if (level < 1.0e-4f) kill(); break;
            case idle: break;
        }
        return level;
    }
};

//==============================================================================
/** Diezmador 2:1 (FIR sinc con ventana de Blackman). */
struct Decimator
{
    static constexpr int N = 63;
    std::array<float, N> h {}, zl {}, zr {};
    int w = 0;
    Decimator()
    {
        float sum = 0;
        for (int i = 0; i < N; ++i)
        {
            const float n = (float) i - 0.5f * (N - 1), x = 2.0f * kPi * (float) i / (N - 1);
            const float fc = 0.23f;
            const float s = std::abs (n) < 1.0e-6f ? 2.0f * fc : std::sin (2.0f * kPi * fc * n) / (kPi * n);
            h[(size_t) i] = s * (0.42f - 0.5f * std::cos (x) + 0.08f * std::cos (2.0f * x));
            sum += h[(size_t) i];
        }
        for (auto& c : h) c /= sum;
    }
    void reset() noexcept { zl.fill (0); zr.fill (0); }
    void push (float l, float r) noexcept { zl[(size_t) w] = l; zr[(size_t) w] = r; if (++w == N) w = 0; }
    void read (float& l, float& r) const noexcept
    {
        l = r = 0;
        int j = w;
        for (int i = 0; i < N; ++i)
        {
            l += h[(size_t) i] * zl[(size_t) j]; r += h[(size_t) i] * zr[(size_t) j];
            if (++j == N) j = 0;
        }
    }
};

//==============================================================================
struct DelayLine
{
    std::vector<float> b { 0.0f };
    int w = 0;
    void prepare (int n) { b.assign ((size_t) std::max (8, n), 0.0f); w = 0; }
    void clear() { std::fill (b.begin(), b.end(), 0.0f); }
    void push (float x) noexcept { b[(size_t) w] = x; if (++w == (int) b.size()) w = 0; }
    float read (float d) const noexcept
    {
        const int n = (int) b.size();
        d = std::clamp (d, 1.0f, (float) n - 3.0f);
        float p = (float) w - d; if (p < 0) p += (float) n;
        int i = (int) p; const float f = p - (float) i;
        if (i >= n) i -= n;
        const int j = i + 1 == n ? 0 : i + 1;
        return b[(size_t) i] + f * (b[(size_t) j] - b[(size_t) i]);
    }
};

/** Chorus tipo BBD: dos retardos de 3.5 ms +-34 %, LFO en cuadratura. */
struct Chorus
{
    DelayLine l, r; OnePole tl, tr; float ph = 0, sr = 88200;
    void prepare (float s) { sr = s; l.prepare ((int) (0.012f * s)); r.prepare ((int) (0.012f * s)); tl.set (9000, s); tr.set (9000, s); }
    void clear() { l.clear(); r.clear(); tl.z = tr.z = 0; }
    void process (float& x, float& y, float amt) noexcept
    {
        ph = wrap01 (ph + (0.45f + 1.0f * amt) / sr);
        const float base = 0.0035f * sr;
        l.push (x); r.push (y);
        const float a = tl.lp (l.read (base * (1.0f + 0.34f * triangle (ph))));
        const float b = tr.lp (r.read (base * (1.0f + 0.34f * triangle (ph + 0.25f))));
        const float wet = 0.85f * amt, dry = 1.0f - 0.25f * amt;
        x = dry * x + wet * a; y = dry * y + wet * b;
    }
};

/** Delay ping-pong sincronizable, con filtros en la realimentacion. */
struct PingPong
{
    DelayLine l, r; OnePole ll, lr, hl, hr; Smooth time; float sr = 44100;
    void prepare (float s) { sr = s; l.prepare ((int) (2.1f * s)); r.prepare ((int) (2.1f * s)); time.prepare (60, s); time.snap (0.25f * s);
                             ll.set (5200, s); lr.set (5200, s); hl.set (260, s); hr.set (260, s); }
    void clear() { l.clear(); r.clear(); ll.z = lr.z = hl.z = hr.z = 0; }
    void process (float& x, float& y, float amt) noexcept
    {
        const float d = time.next();
        const float a = l.read (d), b = r.read (d), fb = 0.2f + 0.5f * amt;
        l.push (hl.hp (ll.lp (0.5f * (x + y) + fb * b)));
        r.push (hr.hp (lr.lp (a)));
        const float wet = 0.75f * amt;
        x += wet * a; y += wet * b;
    }
};
} // namespace vr
