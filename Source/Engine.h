#pragma once
#include "Dsp.h"

namespace vr
{
constexpr int kVoices = 8, kUnison = 5, kCtl = 16;

struct SampleData { std::vector<float> l, r; double rate = 44100; };

/** Foto de los parametros para un bloque. */
struct Patch
{
    float blend = 0.5f;
    float hDetune = 0.4f, hPulse = 0.5f, hSub = 0.5f, hChorus = 0.5f, hPitch = 0.3f; int hMode = 2;   // 0 baja, 1 sube, 2 aullido
    float sFm = 0.4f, sTone = 0.5f, sReso = 0.5f, sDrive = 0.5f, sMove = 0.4f, sPitch = 0.0f; int sMode = 0;
    float moveHz = 0;                 // 0 = libre
    float buzz = 0, buzzHz = 30; int buzzMode = 0;   // vibracion rapida del tono: 0 fija, 1 aparece, 2 frena
    float sweep = 0.3f, glide = 0;    // segundos
    int   voiceMode = 0;              // 0 poly, 1 mono, 2 legato
    float a = 0.002f, d = 0.5f, s = 0.8f, r = 0.2f;
    float dist = 0.2f, delay = 0, delaySec = 0.25f, reverb = 0, gain = 1;
    bool  smpOn = false; float smpVol = 0.7f, smpA = 0.001f, smpD = 1, smpS = 1, smpR = 0.1f, smpDrive = 0, smpSweep = 0, smpTime = 0.3f; int smpMode = 1; // 0 baja,1 off,2 sube
    float bendRange = 12;
};

class Voice
{
public:
    int note = -1; bool held = false, sustained = false; float vel = 0, polyPressure = 0; uint32_t age = 0;
    Adsr env, smpEnv; double smpPos = -1;

    bool active() const noexcept { return env.active() || smpEnv.active(); }
    void kill() noexcept { env.kill(); smpEnv.kill(); smpPos = -1; note = -1; held = sustained = false; }

    void start (int n, float v, bool retrig, float glideFrom, const Patch& p, bool haveSample) noexcept
    {
        const bool wasSilent = ! active();
        note = n; vel = v; held = true; sustained = false; polyPressure = 0;
        if (wasSilent)
        {
            // Fases dispersas pero deterministas: ancho desde el primer ciclo.
            for (int u = 0; u < kUnison; ++u) { ph[u] = wrap01 (0.137f + 0.381966f * (float) u); pwmPh[u] = wrap01 (0.21f * (float) u); }
            pulPh = 0.25f; subPh = 0; cPh = mPh = 0;
            f1.reset(); f2.reset(); dA.reset(); dB.reset(); toneL.z = toneR.z = airL.z = airR.z = hpS.z = 0;
        }
        pitch = p.glide > 0.001f && glideFrom >= 0 ? (wasSilent || retrig ? glideFrom : pitch) : (float) n;
        if (retrig || wasSilent)
        {
            t = 0; tOff = -1; movePh = buzzPh = 0;
            env.on();
            if (p.smpOn && haveSample) { smpPos = 0; smpEnv.on(); } else { smpEnv.kill(); smpPos = -1; }
        }
        else tOff = -1;
        ctl = 0;
    }
    void release() noexcept { held = sustained = false; env.off(); smpEnv.off(); tOff = 0; }

    /** Una muestra sobremuestreada. Acumula en los buses. */
    void tick (const Patch& p, float sr, float bend, float mod, float press, float cc74, bool doH, bool doS,
               float& hl, float& hr, float& sc) noexcept
    {
        if (! env.active()) return;
        if (--ctl <= 0) { ctl = kCtl; control (p, sr, bend, mod, std::max (press, polyPressure), cc74); }
        const float amp = env.next() * (0.35f + 0.65f * vel);

        if (doH)
        {
            float l = 0, r = 0;
            for (int u = 0; u < kUnison; ++u)
            {
                ph[u] += inc[u]; if (ph[u] >= 1.0f) ph[u] -= 1.0f;
                const float s = choppedSaw (ph[u], inc[u], width[u]) * lev[u];
                l += s * panL[u]; r += s * panR[u];
            }
            pulPh += inc[0]; if (pulPh >= 1) pulPh -= 1;
            subPh += 0.25f * inc[0]; if (subPh >= 1) subPh -= 1;
            // Pulso PWM a la altura tocada + sub al 25 % dos octavas abajo.
            const float mid = 0.30f * p.hPulse * pulse (pulPh, inc[0], pulW) + 0.62f * p.hSub * pulse (subPh, 0.25f * inc[0], 0.25f);
            // Realce de agudos: el hoover tiene que cortar en la mezcla.
            l += mid; r += mid;
            hl += amp * toneL.lp (l + 1.1f * airL.hp (l));
            hr += amp * toneR.lp (r + 1.1f * airR.hp (r));
        }
        if (doS)
        {
            mPh += mInc; if (mPh >= 1) mPh -= std::floor (mPh);
            cPh += sInc; if (cPh >= 1) cPh -= 1;
            const float pm = std::sin (2.0f * kPi * cPh + fmIdx * std::sin (2.0f * kPi * mPh));
            const float raw = 0.85f * pm + 0.26f * saw (cPh, sInc);
            const float x = dA (preGain * raw);
            f1.process (x); f2.process (x);
            // Pico resonante + segundo formante (~2.6x) => "grito" vocal.
            const float y = (0.55f - 0.38f * p.sReso) * f1.lp + bpGain * f1.bp + form * f2.bp;
            sc += amp * hpS.hp (dB (postGain * y));
        }
    }

    float tickSample (const Patch& p, const SampleData* sd, float sr, float bend) noexcept
    {
        smpL = smpR = 0;
        if (sd == nullptr || smpPos < 0 || ! smpEnv.active()) { smpEnv.kill(); return 0; }
        const int n = (int) sd->l.size();
        const int i = (int) smpPos;
        if (i >= n - 1) { smpEnv.kill(); smpPos = -1; return 0; }
        const float f = (float) (smpPos - i), g = smpEnv.next() * (0.35f + 0.65f * vel);
        smpL = g * hermite (sd->l, i, n, f); smpR = g * hermite (sd->r, i, n, f);
        if (--smpCtl <= 0)
        {
            smpCtl = kCtl;
            const float e = std::exp (-4.0f * smpT / std::max (0.005f, p.smpTime));
            const float off = p.smpMode == 0 ? p.smpSweep * e : p.smpMode == 2 ? -p.smpSweep * e : 0.0f;
            smpInc = semis (pitch - 60.0f + bend + off) * sd->rate / sr;
            smpT += (float) kCtl / sr;
        }
        smpPos += smpInc;
        return 1;
    }
    float smpL = 0, smpR = 0, smpT = 0; double smpInc = 1; int smpCtl = 0;
    float pitch = 60;

private:
    static float hermite (const std::vector<float>& b, int i, int n, float f) noexcept
    {
        const float y0 = b[(size_t) std::max (0, i - 1)], y1 = b[(size_t) i], y2 = b[(size_t) std::min (n - 1, i + 1)], y3 = b[(size_t) std::min (n - 1, i + 2)];
        const float c1 = 0.5f * (y2 - y0), c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3, c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);
        return ((c3 * f + c2) * f + c1) * f + y1;
    }

    float pitchEnv (float amt, int mode, float T) const noexcept
    {
        const float x = t / std::max (0.01f, T);
        float o = 0;
        if (mode == 0)      o =  24.0f * amt * std::exp (-4.0f * x);
        else if (mode == 1) o = -24.0f * amt * std::exp (-4.0f * x);
        else
        {
            // "Aullido": arranca hundido, sobrepasa la nota y se asienta.
            const float lo = -24.0f * amt, hi = 9.0f * amt;
            o = x < 0.06f ? lo : x < 0.26f ? lerp (lo, hi, smoothstep ((x - 0.06f) / 0.20f))
                                           : hi * (1.0f - smoothstep ((x - 0.26f) / 0.74f));
            if (tOff >= 0) o -= 14.0f * amt * smoothstep (tOff / 0.25f);   // y cae al soltar
        }
        return o;
    }

    void control (const Patch& p, float sr, float bend, float mod, float press, float cc74) noexcept
    {
        const float dt = (float) kCtl / sr;
        if (p.glide > 0.001f) pitch += ((float) note - pitch) * (1.0f - std::exp (-4.0f * dt / p.glide));
        else pitch = (float) note;

        // --- movimiento: la rueda de modulacion lo empuja
        const float mv = std::min (1.0f, p.sMove + 0.6f * mod);
        const float mHz = p.moveHz > 0 ? p.moveHz : 1.5f + 8.0f * mv * mv;
        movePh = wrap01 (movePh + mHz * dt);
        vibPh  = wrap01 (vibPh + 5.8f * dt);
        const float vib = 0.35f * mod * std::sin (2.0f * kPi * vibPh);
        // --- buzz: el gesto del pito. SWEEP marca cuanto tarda en aparecer o en frenar.
        float bz = 0;
        if (p.buzz > 0.001f)
        {
            const float x = std::min (1.0f, t / std::max (0.01f, p.sweep));
            buzzPh = wrap01 (buzzPh + p.buzzHz * (p.buzzMode == 2 ? 1.0f - 0.75f * smoothstep (x) : 1.0f) * dt);
            bz = 12.0f * p.buzz * p.buzz * (p.buzzMode == 1 ? x * x : 1.0f) * std::sin (2.0f * kPi * buzzPh);
        }
        const float base = 440.0f * semis (pitch + bend + vib + bz - 69.0f);

        // --- hoover
        const float hf = base * semis (pitchEnv (p.hPitch, p.hMode, p.sweep));
        const float pw = p.hPulse, rate = 0.35f + 5.5f * pw * pw + 3.0f * mod;
        const float centre = 0.95f - 0.43f * std::min (1.0f, 2.0f * pw), depth = 0.40f * std::min (1.0f, 1.6f * pw);
        static constexpr float det[kUnison] { 0.0f, -1.0f, 1.0f, -0.47f, 0.53f };
        static constexpr float pan[kUnison] { 0.0f, -0.9f, 0.9f, 0.5f, -0.5f };
        const float cents = 45.0f * p.hDetune * p.hDetune + 6.0f * p.hDetune;
        const float side = std::min (1.0f, 0.15f + 1.6f * p.hDetune) * (p.hDetune > 0.001f ? 1.0f : 0.0f);
        const float norm = 0.62f / std::sqrt (1.0f + 4.0f * side * side * 0.5f);
        for (int u = 0; u < kUnison; ++u)
        {
            inc[u] = std::min (0.45f, hf * semis (det[u] * cents * 0.01f) / sr);
            pwmPh[u] = wrap01 (pwmPh[u] + rate * (1.0f + 0.07f * (float) u) * dt);
            width[u] = centre + depth * triangle (pwmPh[u]);
            lev[u] = norm * (u == 0 ? 1.0f : 0.8f * side);
            panL[u] = std::sqrt (0.5f * (1.0f - pan[u])) * 1.414f; panR[u] = std::sqrt (0.5f * (1.0f + pan[u])) * 1.414f;
        }
        pulW = 0.5f + 0.40f * triangle (pwmPh[0] + 0.5f);
        const float fc = std::min (18000.0f, 6500.0f + 14.0f * hf) * (0.45f + 0.55f * env.level) * (1.0f + 0.6f * press);
        toneL.set (fc, sr); toneR.set (fc, sr); airL.set (2200, sr); airR.set (2200, sr);

        // --- screech
        const float sf = base * semis (pitchEnv (p.sPitch, p.sMode, p.sweep));
        const float lfo = 0.65f * std::sin (2.0f * kPi * movePh) + 0.35f * (1.0f - 2.0f * movePh);
        sInc = std::min (0.45f, sf / sr); mInc = std::min (0.45f, 2.0f * sf / sr);
        // El indice baja en notas agudas para contener el aliasing.
        const float hiSafe = std::clamp (0.40f * sr / (sf * 14.0f), 0.1f, 1.0f);
        fmIdx = hiSafe * 7.0f * p.sFm * (1.0f + 0.5f * mv * lfo + 0.6f * press);
        const float key = std::exp2 (0.55f * (pitch + bend - 60.0f) / 12.0f);
        const float cut = 320.0f * std::exp2 (4.2f * p.sTone + 1.5f * mv * lfo + 1.2f * press + 2.0f * cc74) * key * (0.6f + 0.4f * env.level);
        const float q = 0.75f + 17.0f * p.sReso * p.sReso;
        f1.set (std::min (cut, 14000.0f), q, sr);
        f2.set (std::min (cut * 2.6f, 16000.0f), 1.0f + 6.0f * p.sReso, sr);
        bpGain = (0.4f + 1.5f * p.sReso) / std::sqrt (q);
        form = 0.55f * p.sReso;
        preGain = std::exp2 (0.3f + 4.2f * p.sDrive);
        postGain = 1.0f + 2.6f * p.sDrive;
        hpS.set (130.0f, sr);

        t += dt; if (tOff >= 0) tOff += dt;
    }

    float ph[kUnison] {}, inc[kUnison] {}, width[kUnison] {}, lev[kUnison] {}, panL[kUnison] {}, panR[kUnison] {}, pwmPh[kUnison] {};
    float pulPh = 0, subPh = 0, pulW = 0.5f, cPh = 0, mPh = 0, sInc = 0, mInc = 0, fmIdx = 0, preGain = 1, postGain = 1, bpGain = 0, form = 0;
    float movePh = 0, vibPh = 0, buzzPh = 0, t = 0, tOff = -1; int ctl = 0;
    OnePole toneL, toneR, airL, airR, hpS; Svf f1, f2; AdaaTanh dA, dB;
};

//==============================================================================
class Engine
{
public:
    Patch p;
    float mod = 0, pressure = 0, cc74 = 0, bendNorm = 0;
    // Ultimo valor de cada bus, para los osciloscopios
    float scopeH = 0, scopeS = 0;

    void prepare (double rate)
    {
        base = (float) rate; os = rate <= 96000.0 ? 2 : 1; sr = base * (float) os;
        chorus.prepare (sr); delay.prepare (base);
        for (auto* s : { &sBlend, &sDist, &sChorus }) s->prepare (20, sr);
        for (auto* s : { &sGain, &sDelay, &sBend, &sVol }) s->prepare (15, base);
        dcL.set (12, sr); dcR.set (12, sr);
        reset();
    }
    void reset()
    {
        for (auto& v : voices) v.kill();
        stackN = 0; pedal = false; chorus.clear(); delay.clear(); dec.reset(); dcL.z = dcR.z = 0; for (auto* a : { &distL, &distR }) { a->x1 = 0.18 * p.dist; a->f1 = AdaaTanh::F (a->x1); }
        sBlend.snap (p.blend); sDist.snap (p.dist); sChorus.snap (p.hChorus); sGain.snap (p.gain); sDelay.snap (p.delay); sVol.snap (p.smpVol); sBend.snap (0);
        mod = pressure = cc74 = bendNorm = 0; last = -1;
    }
    void setSample (const SampleData* s) noexcept { if (s != sample) { sample = s; for (auto& v : voices) { v.smpEnv.kill(); v.smpPos = -1; } } }

    void updatePatch() noexcept
    {
        sBlend.target = p.blend; sDist.target = p.dist; sChorus.target = p.hChorus; sGain.target = p.gain; sDelay.target = p.delay; sVol.target = p.smpVol;
        delay.time.target = std::clamp (p.delaySec, 0.01f, 2.0f) * base;
        for (auto& v : voices) { v.env.set (p.a, p.d, p.s, p.r, sr); v.smpEnv.set (p.smpA, p.smpD, p.smpS, p.smpR, base); }
        if (p.voiceMode != lastMode) { allOff(); lastMode = p.voiceMode; }
    }

    //==========================================================================
    void noteOn (int n, float vel) noexcept
    {
        if (p.voiceMode == 0)
        {
            Voice* v = nullptr;
            for (auto& x : voices) if (x.active() && x.note == n) { v = &x; break; }
            if (! v) for (auto& x : voices) if (! x.active()) { v = &x; break; }
            if (! v) for (auto& x : voices) if (! x.held && ! x.sustained && (! v || x.age < v->age)) v = &x;
            if (! v) for (auto& x : voices) if (! v || x.age < v->age) v = &x;
            begin (*v, n, vel, true);
        }
        else
        {
            const bool overlapped = stackN > 0;
            removeFromStack (n);
            if (stackN < 32) { stack[stackN] = n; stackVel[stackN++] = vel; }
            begin (voices[0], n, vel, ! (p.voiceMode == 2 && overlapped && voices[0].active()));
        }
        last = (float) n;
    }
    void noteOff (int n) noexcept
    {
        if (p.voiceMode == 0)
        {
            for (auto& v : voices) if (v.note == n && v.held) { v.held = false; if (pedal) v.sustained = true; else v.release(); }
            return;
        }
        const bool top = stackN > 0 && stack[stackN - 1] == n;
        removeFromStack (n);
        if (! top) return;
        if (stackN > 0) { begin (voices[0], stack[stackN - 1], stackVel[stackN - 1], p.voiceMode == 1); last = (float) stack[stackN - 1]; }
        else if (pedal) { voices[0].held = false; voices[0].sustained = true; }
        else voices[0].release();
    }
    void setPedal (bool d) noexcept { pedal = d; if (! d) for (auto& v : voices) if (v.sustained) v.release(); }
    void polyPressure (int n, float x) noexcept { for (auto& v : voices) if (v.note == n) v.polyPressure = x; }
    void allOff() noexcept { stackN = 0; pedal = false; for (auto& v : voices) if (v.active()) v.release(); }
    int activeVoices() const noexcept { int n = 0; for (auto& v : voices) n += v.active(); return n; }

    /** Una muestra a la frecuencia del host, antes de la reverb. */
    void process (float& L, float& R) noexcept
    {
        const float bend = [&] { sBend.target = bendNorm * p.bendRange; return sBend.next(); }();
        for (int o = 0; o < os; ++o)
        {
            const float b = sBlend.next(), ds = sDist.next(), ch = sChorus.next();
            const bool doH = b < 0.999f, doS = b > 0.001f;
            float hl = 0, hr = 0, sc = 0;
            for (auto& v : voices) v.tick (p, sr, bend, mod, pressure, cc74, doH, doS, hl, hr, sc);
            chorus.process (hl, hr, ch);
            const float gh = std::cos (0.5f * kPi * b), gs = std::sin (0.5f * kPi * b);
            scopeH = 0.5f * (hl + hr); scopeS = sc;
            float l = 0.48f * (gh * hl + 0.62f * gs * sc), r = 0.48f * (gh * hr + 0.62f * gs * sc);
            // Distorsion global: mezcla progresiva, con ganancia compensada y algo de asimetria.
            const float drive = std::exp2 (0.5f + 4.8f * ds), comp = 0.62f / std::sqrt (std::sqrt (drive)), wet = std::min (1.0f, 3.0f * ds), asym = 0.18f * ds;
            const float rest = std::tanh (asym);     // sin entrada, la salida es cero exacto
            const float wl = distL (drive * l + asym) - rest, wr = distR (drive * r + asym) - rest;
            l = lerp (l, comp * wl, wet); r = lerp (r, comp * wr, wet);
            l = dcL.hp (l); r = dcR.hp (r);
            if (os == 2) dec.push (l, r); else { L = l; R = r; }
        }
        if (os == 2) dec.read (L, R);

        // Capa de audio importado
        float a = 0, c = 0;
        for (auto& v : voices) if (v.smpEnv.active() && v.tickSample (p, sample, base, bend) > 0) { a += v.smpL; c += v.smpR; }
        const float vol = sVol.next();
        if (p.smpDrive > 0.001f)
        {
            const float g = std::exp2 (5.0f * p.smpDrive), m = 1.0f / std::sqrt (g);
            a = lerp (a, 1.3f * m * std::tanh (g * a), std::min (1.0f, 4 * p.smpDrive)); c = lerp (c, 1.3f * m * std::tanh (g * c), std::min (1.0f, 4 * p.smpDrive));
        }
        L += vol * a; R += vol * c;
        delay.process (L, R, sDelay.next());
    }
    float nextGain() noexcept { return sGain.next(); }

private:
    void begin (Voice& v, int n, float vel, bool retrig) noexcept
    {
        if (retrig) { v.smpT = 0; v.smpCtl = 0; }
        v.start (n, vel, retrig, last, p, sample != nullptr); v.age = ++counter;
    }
    void removeFromStack (int n) noexcept
    {
        int w = 0;
        for (int i = 0; i < stackN; ++i) if (stack[i] != n) { stack[w] = stack[i]; stackVel[w++] = stackVel[i]; }
        stackN = w;
    }
    std::array<Voice, kVoices> voices;
    const SampleData* sample = nullptr;
    int stack[33] {}, stackN = 0, os = 2, lastMode = 0; float stackVel[33] {};
    bool pedal = false; uint32_t counter = 0; float last = -1, base = 44100, sr = 88200;
    Smooth sBlend, sDist, sChorus, sGain, sDelay, sBend, sVol;
    Chorus chorus; PingPong delay; Decimator dec; OnePole dcL, dcR; AdaaTanh distL, distR;
};
} // namespace vr
