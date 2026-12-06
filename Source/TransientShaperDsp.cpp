#include "TransientShaperDsp.h"

void TransientShaperDsp::prepare (double sr, int, int)
{
    sampleRate = sr;
    detector.prepare ((int) std::lround (windowMs * 0.001 * sr));
    attackAmount.reset (sr, 0.05);
    sustainAmount.reset (sr, 0.05);
    pumpAmount.reset (sr, 0.05);
    output.reset (sr, 0.05);
    reset();
}

void TransientShaperDsp::reset()
{
    detector.reset();
    fast = slow = longEnv = shortEnv = pumpEnv = 0.0f;
    lastGainDb = 0.0f;
    first = true;
}

void TransientShaperDsp::process (juce::AudioBuffer<float>& buffer, const Settings& s)
{
    const int numChannels = juce::jmin (2, buffer.getNumChannels());
    const int n = buffer.getNumSamples();
    if (numChannels <= 0 || n <= 0)
        return;

    const float at = juce::jlimit (-1.0f, 1.0f, s.attack), su = juce::jlimit (-1.0f, 1.0f, s.sustain);
    const float out = juce::Decibels::decibelsToGain (s.outputDb), pu = juce::jlimit (0.0f, 1.0f, s.pump);
    if (first)
    {
        attackAmount.setCurrentAndTargetValue (at);
        sustainAmount.setCurrentAndTargetValue (su);
        pumpAmount.setCurrentAndTargetValue (pu);
        output.setCurrentAndTargetValue (out);
        first = false;
    }
    attackAmount.setTargetValue (at);
    sustainAmount.setTargetValue (su);
    pumpAmount.setTargetValue (pu);
    output.setTargetValue (out);

    const double k = speedScale (s.speed);
    const float c1 = dyn::coefficient (1.0 * k, sampleRate);      // schnelle Attack
    const float c25 = dyn::coefficient (25.0 * k, sampleRate);    // träge Attack / kurze Release
    const float c50 = dyn::coefficient (50.0 * k, sampleRate);    // Release der Anschlag-Hüllkurven
    const float c250 = dyn::coefficient (250.0 * k, sampleRate);  // lange Release
    const float c150 = dyn::coefficient (150.0 * k, sampleRate);  // Pump: Erholung nach dem Anschlag

    const auto follow = [] (float& env, float x, float attack, float release)
    {
        env = x + (x > env ? attack : release) * (env - x);
        if (env < 1.0e-12f)
            env = 0.0f;
    };

    auto* l = buffer.getWritePointer (0);
    auto* r = numChannels > 1 ? buffer.getWritePointer (1) : nullptr;
    float inMax = 0.0f, boost = 0.0f, cut = 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const float x = juce::jmax (std::abs (l[i]), r != nullptr ? std::abs (r[i]) : 0.0f);
        inMax = juce::jmax (inMax, x);
        const float level = detector.push (x);

        follow (fast, level, c1, c50);
        follow (slow, level, c25, c50);
        follow (longEnv, level, c1, c250);
        follow (shortEnv, level, c1, c25);

        const float am = attackAmount.getNextValue();
        const float sm = sustainAmount.getNextValue();
        const float og = output.getNextValue();

        const float pm = pumpAmount.getNextValue();

        // Anschlag in dB (> 0 beim Einsatz); Pump-Hüllkurve hält ihn und klingt mit 150 ms (x Speed) ab
        // nach Stille wäre der Unterschied riesig - auf 24 dB begrenzt (Pump duckt damit höchstens 12 dB)
        const float transientDb = slow > 1.0e-7f ? juce::jlimit (0.0f, maxGainDb, dyn::toDb (fast) - dyn::toDb (slow)) : 0.0f;
        pumpEnv = transientDb >= pumpEnv ? transientDb : transientDb + c150 * (pumpEnv - transientDb);
        if (pumpEnv < 1.0e-5f)
            pumpEnv = 0.0f;

        float gainDb = 0.0f;
        if (am != 0.0f)
            gainDb += am * transientDb;
        if (pm > 0.0f)
            gainDb -= 0.5f * pm * (pumpEnv - transientDb);   // duckt nach dem Anschlag, der Anschlag selbst bleibt
        if (sm != 0.0f && shortEnv > 1.0e-7f)
            gainDb += sm * juce::jmax (0.0f, dyn::toDb (longEnv) - dyn::toDb (shortEnv));
        gainDb = juce::jlimit (-maxGainDb, maxGainDb, gainDb);
        lastGainDb = gainDb;
        boost = juce::jmax (boost, gainDb);
        cut = juce::jmax (cut, -gainDb);

        const float g = dyn::fromDb (gainDb) * og;
        if (g != 1.0f)
        {
            l[i] *= g;
            if (r != nullptr)
                r[i] *= g;
        }
        if (s.clip)
        {
            l[i] = softClip (l[i]);
            if (r != nullptr)
                r[i] = softClip (r[i]);
        }
    }

    dyn::Meter::raise (meterInput, inMax);
    dyn::Meter::raise (meterBoost, boost);
    dyn::Meter::raise (meterCut, cut);
}
