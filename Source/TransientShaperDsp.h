#pragma once

#include "DynCore.h"

/**
    DSP von FH Transient Shaper: Anschlag und Ausklang getrennt lauter/leiser, pegelunabhängig, ohne Latenz.

    Pegel = lauteste Kanal-Spitze, 10 ms gleitendes Maximum (steht bei Tönen ab 50 Hz still). Daraus vier Hüllkurven
    (Zeiten mal Speed-Faktor: langsam x2 .. schnell x0,5):
      Anschlag  = dB(schnell: Attack 1 ms)  - dB(träge: Attack 25 ms)     (beide Release 50 ms)  -> > 0 beim Einsatz
      Ausklang  = dB(lang: Release 250 ms)  - dB(kurz: Release 25 ms)     (beide Attack 1 ms)    -> > 0 im Ausklingen
    Pump: eine Hüllkurve hält den Anschlag und klingt mit 150 ms ab; Pump * (Hüllkurve - Anschlag) / 2 wird abgezogen -
      der Anschlag bleibt, danach wird geduckt und erholt sich (wie Pumpen eines Kompressors).
    Verstärkung (dB) = Attack * Anschlag + Sustain * Ausklang - Pump, höchstens +/-24 dB.
      Attack -100 % glättet den Einsatz auf die träge Hüllkurve, +100 % verdoppelt ihn (in dB); Sustain ebenso.

    Danach Output und optional Clip (weicher Begrenzer, Ausgang nie über 0 dBFS).
    Auf gleichbleibendem Pegel ändert sich nichts. Attack = Sustain = 0, Output 0 dB, Clip aus: bitgenau.
*/
class TransientShaperDsp
{
public:
    struct Settings
    {
        float attack = 0.0f;     // -1..+1
        float sustain = 0.0f;    // -1..+1
        float speed = 0.5f;      // 0 = langsam .. 1 = schnell
        bool clip = false;
        float outputDb = 0.0f;
        float pump = 0.0f;       // 0..1: duckt nach jedem Anschlag (Erholung 150 ms x Speed)
    };

    static constexpr double windowMs = 10.0;
    static constexpr float maxGainDb = 24.0f;

    static float speedScale (float speed) noexcept { return std::pow (4.0f, 0.5f - juce::jlimit (0.0f, 1.0f, speed)); }

    /** Weicher Begrenzer: bis 0,8 unverändert, darüber weich gegen 1,0. */
    static float softClip (float x) noexcept
    {
        const float a = std::abs (x);
        if (a <= 0.8f)
            return x;
        const float y = 0.8f + 0.2f * std::tanh ((a - 0.8f) / 0.2f);
        return x < 0.0f ? -y : y;
    }

    void prepare (double sampleRate, int maxBlockSize, int numChannels);
    void reset();
    void process (juce::AudioBuffer<float>&, const Settings&);

    float getGainDb() const noexcept { return lastGainDb; }   // für Tests

    // Anzeige: Eingang (Spitze), stärkste Verstärkung/Absenkung seit dem letzten Abholen
    std::atomic<float> meterInput { 0.0f }, meterBoost { 0.0f }, meterCut { 0.0f };

private:
    double sampleRate = 44100.0;
    bool first = true;
    dyn::SlidingMax detector;
    float fast = 0.0f, slow = 0.0f, longEnv = 0.0f, shortEnv = 0.0f, pumpEnv = 0.0f, lastGainDb = 0.0f;
    juce::SmoothedValue<float> attackAmount, sustainAmount, pumpAmount;
    juce::SmoothedValue<float, juce::ValueSmoothingTypes::Multiplicative> output { 1.0f };
};
