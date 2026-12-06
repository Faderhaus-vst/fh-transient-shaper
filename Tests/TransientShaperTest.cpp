// Messprogramm für FH Transient Shaper - läuft im Release-CI, Release nur wenn alles grün ist.
#include "TransientShaperDsp.h"
#include "PbTest.h"
#include <memory>

using namespace pbtest;

namespace
{
    constexpr double sr = 48000.0;

    std::unique_ptr<TransientShaperDsp> make()
    {
        auto d = std::make_unique<TransientShaperDsp>();
        d->prepare (sr, 512, 2);
        return d;
    }

    /** "Schlag": 0,2 s Stille, dann 1-kHz-Ton mit sofortigem Einsatz, klingt mit 100 ms Zeitkonstante aus. */
    Buffer hit()
    {
        auto b = silence (1.0, sr);
        const int start = (int) (0.2 * sr);
        for (int i = start; i < b.getNumSamples(); ++i)
        {
            const double t = (i - start) / sr;
            const float v = 0.4f * (float) (std::exp (-t / 0.1) * std::sin (juce::MathConstants<double>::twoPi * 1000.0 * t));
            b.setSample (0, i, v);
            b.setSample (1, i, v);
        }
        return b;
    }

    /** Pegel (dB) eines Abschnitts nach dem Einsatz, als Unterschied zum unbearbeiteten Schlag. */
    float changeDb (const Buffer& processed, double fromMs, double toMs)
    {
        const auto original = hit();
        const int a = (int) ((0.2 + fromMs / 1000.0) * sr), len = (int) ((toMs - fromMs) / 1000.0 * sr);
        return peakDb (processed, a, len) - peakDb (original, a, len);
    }

    Buffer run (const TransientShaperDsp::Settings& s)
    {
        auto d = make();
        auto x = hit();
        d->process (x, s);
        return x;
    }
}

int main()
{
    Report r ("FH Transient Shaper");

    // neutral: bitgenau, Latenz 0
    {
        auto x = run ({});
        const auto original = hit();
        float diff = 0.0f;
        for (int i = 0; i < x.getNumSamples(); ++i)
            diff = juce::jmax (diff, std::abs (x.getSample (0, i) - original.getSample (0, i)));
        r.check (diff == 0.0f, "Attack 0, Sustain 0: bitgenau, Latenz 0");
    }

    // Anschlag (erste 5 ms) und Ausklang (150-300 ms)
    {
        TransientShaperDsp::Settings s;
        s.attack = 1.0f;
        const float attUp = changeDb (run (s), 0.0, 5.0), attUpTail = changeDb (run (s), 200.0, 400.0);
        s.attack = -1.0f;
        const float attDown = changeDb (run (s), 0.0, 5.0), attDownTail = changeDb (run (s), 200.0, 400.0);
        s.attack = 0.0f;
        s.sustain = 1.0f;
        const float susUp = changeDb (run (s), 150.0, 300.0), susUpHead = changeDb (run (s), 0.0, 5.0);
        s.sustain = -1.0f;
        const float susDown = changeDb (run (s), 150.0, 300.0);

        r.check (attUp > 6.0f, "Attack +100 %: Einsatz lauter (" + fmt (attUp, 1) + " dB)");
        r.check (attDown < -6.0f, "Attack -100 %: Einsatz leiser (" + fmt (attDown, 1) + " dB)");
        r.check (std::abs (attUpTail) < 0.5f && std::abs (attDownTail) < 0.5f,
                 "Attack lässt den Ausklang (ab 200 ms) in Ruhe (" + fmt (attUpTail, 2) + " / " + fmt (attDownTail, 2) + " dB)");
        r.check (susUp > 4.0f, "Sustain +100 %: Ausklang lauter (" + fmt (susUp, 1) + " dB)");
        r.check (susDown < -4.0f, "Sustain -100 %: Ausklang leiser (" + fmt (susDown, 1) + " dB)");
        r.check (std::abs (susUpHead) < 0.5f, "Sustain lässt den Einsatz in Ruhe (" + fmt (susUpHead, 2) + " dB)");
    }

    // pegelunabhängig: derselbe Schlag 20 dB leiser bekommt dieselbe Formung
    {
        TransientShaperDsp::Settings s;
        s.attack = 1.0f;
        auto d = make();
        auto x = hit();
        x.applyGain (0.1f);
        d->process (x, s);
        auto loud = run (s);
        const int a = (int) (0.2 * sr), len = (int) (0.005 * sr);
        const float diff = (peakDb (loud, a, len) - peakDb (x, a, len)) - 20.0f;
        r.check (std::abs (diff) < 0.1f, "pegelunabhängig: -20 dB Eingang, gleiche Formung (Abweichung " + fmt (diff, 3) + " dB)");
    }

    // Pump: Anschlag bleibt, danach wird geduckt und erholt sich; gleichbleibender Ton unberührt
    {
        TransientShaperDsp::Settings s;
        s.pump = 1.0f;
        const auto x = run (s);
        const float head = changeDb (x, 0.0, 2.0), duck = changeDb (x, 30.0, 60.0), late = changeDb (x, 600.0, 800.0);
        r.check (std::abs (head) < 1.0f, "Pump 100 %: Anschlag (erste 2 ms) bleibt (" + fmt (head, 2) + " dB)");
        r.check (duck < -4.0f, "Pump 100 %: 30-60 ms nach dem Anschlag geduckt (" + fmt (duck, 1) + " dB)");
        r.check (late > duck + 3.0f, "Pump 100 %: erholt sich danach (600-800 ms: " + fmt (late, 1) + " dB)");

        auto d = make();
        auto y = sine (1000.0, 2.0, sr, 0.3f);
        d->process (y, s);
        r.check (std::abs (peakDb (y, 48000, 48000) - toDb (0.3f)) < 0.05f, "Pump: gleichbleibender Ton unverändert");
    }

    // Speed: schnell = kürzere Anschlag-Anhebung
    {
        int duration[2] {};
        for (int k = 0; k < 2; ++k)
        {
            TransientShaperDsp::Settings s;
            s.attack = 1.0f;
            s.speed = k == 0 ? 1.0f : 0.0f;
            auto d = make();
            auto x = hit();
            juce::AudioBuffer<float> block (2, 48);
            for (int start = 0; start + 48 <= x.getNumSamples(); start += 48)
            {
                for (int ch = 0; ch < 2; ++ch)
                    block.copyFrom (ch, 0, x, ch, start, 48);
                d->process (block, s);
                if (d->getGainDb() > 3.0f)
                    ++duration[k];
            }
        }
        r.check (duration[0] > 0 && duration[1] > 2 * duration[0],
                 "Speed: Anhebung > 3 dB schnell " + juce::String (duration[0]) + " ms, langsam " + juce::String (duration[1]) + " ms");
    }

    // gleichbleibender Ton: keine Pegeländerung (auch bei 50 Hz)
    {
        TransientShaperDsp::Settings s;
        s.attack = 1.0f;
        s.sustain = 1.0f;
        float worst = 0.0f;
        for (double hz : { 50.0, 1000.0 })
        {
            auto d = make();
            auto x = sine (hz, 2.0, sr, 0.3f);
            d->process (x, s);
            worst = juce::jmax (worst, std::abs (peakDb (x, 48000, 48000) - toDb (0.3f)));
        }
        r.check (worst < 0.05f, "gleichbleibender Ton (50 Hz / 1 kHz): Pegel unverändert (max. " + fmt (worst, 3) + " dB)");
    }

    // Clip: nie über 0 dBFS, unter 0,8 unverändert; Output
    {
        TransientShaperDsp::Settings s;
        s.clip = true;
        s.attack = 1.0f;
        s.outputDb = 12.0f;
        auto x = run (s);
        r.check (peak (x) <= 1.0f, "Clip an, Output +12 dB, Attack +100 %: Spitze " + fmt (peak (x), 4) + " (nie über 1,0)");
        r.check (TransientShaperDsp::softClip (0.5f) == 0.5f && TransientShaperDsp::softClip (-0.8f) == -0.8f, "Clip: unter 0,8 unverändert");

        TransientShaperDsp::Settings o;
        o.outputDb = -6.0f;
        auto y = sine (1000.0, 1.0, sr, 0.5f);
        auto d = make();
        d->process (y, o);
        r.check (near (peakDb (y, 24000, 12000), -12.02f, 0.05f), "Output -6 dB: " + fmt (peakDb (y, 24000, 12000)) + " dB");
    }

    // Mono, keine ungültigen Werte, Stille bleibt still
    {
        TransientShaperDsp::Settings s;
        s.attack = 1.0f;
        s.sustain = -1.0f;
        auto d = make();
        auto m = sine (1000.0, 1.0, sr, 0.5f, 1);
        d->process (m, s);
        r.check (allFinite (m) && peak (m, 24000, 12000) > 0.4f, "Mono: läuft");

        s.speed = 1.0f;
        s.outputDb = 24.0f;
        auto d2 = make();
        auto x = noise (1.0, sr, 1.0f);
        d2->process (x, s);
        r.check (allFinite (x), "lautes Rauschen, Output +24 dB: keine ungültigen Werte");
        auto q = silence (1.0, sr);
        d2->process (q, s);
        r.check (peak (q) == 0.0f, "Stille bleibt still");
    }

    return r.finish();
}
