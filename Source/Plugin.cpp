#include "PbPlugin.h"
#include "TransientShaperDsp.h"
#include "DynDemo.h"

using namespace juce;

/** FH Transient Shaper: Attack, Pump, Sustain, Speed, Clip, Output - ohne Latenz. */
class TransientShaperProcessor : public pb::Processor
{
public:
    TransientShaperProcessor() : pb::Processor (createLayout()) {}

    static pb::Layout createLayout()
    {
        pb::Layout layout;
        layout.add (pb::floatParam ("attack", "param.attack", -100.0f, 100.0f, 0.0f, "%", 0.0f, 0));
        layout.add (pb::floatParam ("sustain", "param.sustain", -100.0f, 100.0f, 0.0f, "%", 0.0f, 0));
        layout.add (pb::percentParam ("speed", "param.speed", 0.5f));
        layout.add (pb::boolParam ("clip", "param.clip", false));
        layout.add (pb::dbParam ("output", "param.output", -24.0f, 24.0f, 0.0f));
        layout.add (pb::percentParam ("pump", "param.pump", 0.0f));   // hinten angehängt (nach 1.0.0)
        return layout;
    }

    Colour getPluginColour() const override { return Colour (0xffd4e157); }   // Schema §4: Transient Shaper

    StringArray getEditorParameters() const override { return { "attack", "pump", "sustain", "speed", "clip", "output" }; }
    Point<int> getEditorSize() const override { return { 680, 340 }; }

    // Werks-Presets: je Kategorie von sanft bis extrem. Nur Abweichungen vom Standard
    // (Attack 0 %, Sustain 0 %, Speed 50 %, Clip aus, Output 0 dB, Pump 0 %).
    std::vector<pb::Preset> getFactoryPresets() const override
    {
        return {
            { "Kick", "Kick: mehr Klick",             { { "attack", 30 },  { "speed", 70 } } },
            { "Kick", "Kick mit Punch",               { { "attack", 60 },  { "sustain", -20 }, { "speed", 60 }, { "clip", 1 } } },
            { "Kick", "Kick: mehr Körper",        { { "attack", 10 },  { "sustain", 40 },  { "speed", 40 } } },

            { "Snare", "Snare straff",                { { "attack", 25 },  { "sustain", -40 }, { "speed", 70 } } },
            { "Snare", "Snare knallt",                { { "attack", 70 },  { "sustain", -10 }, { "speed", 80 }, { "clip", 1 } } },
            { "Snare", "Snare mit Raum",              { { "attack", 10 },  { "sustain", 60 },  { "speed", 50 } } },

            { "Drums", "Hi-Hats und Becken kurz",     { { "attack", 20 },  { "sustain", -50 }, { "speed", 90 } } },
            { "Drums", "Drumbus lebendig",            { { "attack", 35 },  { "sustain", 15 },  { "speed", 50 }, { "clip", 1 } } },

            { "Spuren", "Akustik weicher",       { { "attack", -40 }, { "sustain", 10 },  { "speed", 40 } } },
            { "Spuren", "Synth-Pluck schnippt",  { { "attack", 50 },  { "sustain", -30 }, { "speed", 80 } } },

            { "Kreativ", "Ausklang aufblasen",        { { "attack", -20 }, { "sustain", 100 }, { "speed", 30 }, { "output", -3 } } },
            { "Kreativ", "Anschlag pumpt",            { { "attack", 40 },  { "pump", 70 },     { "speed", 60 } } },
        };
    }

    static pb::HistoryDisplay::Frame take (TransientShaperDsp& d)
    {
        pb::HistoryDisplay::Frame f;
        f.inDb = dyn::toDb (d.meterInput.exchange (0.0f));
        const float up = d.meterBoost.exchange (0.0f), down = d.meterCut.exchange (0.0f);
        f.gainDb = up >= down ? up : -down;
        return f;
    }

    std::unique_ptr<Component> createDisplay() override
    {
        auto d = std::make_unique<pb::HistoryDisplay> ([this] { return take (dsp); }, pb::HistoryDisplay::Mode::gain);
        d->gainRangeDb = 12.0f;
        pb::setTooltipKey (*d, "tip.history");

        if (dyn::demoRequested())
        {
            auto demo = std::make_unique<TransientShaperDsp>();
            demo->prepare (48000.0, 1600, 2);
            const auto s = settings();
            d->fill (dyn::demoFrames ([&] (AudioBuffer<float>& b) { demo->process (b, s); }, [&] { return take (*demo); }));
        }
        return d;
    }

    void prepareDsp (double newSampleRate, int maxBlockSize, int numChannels) override
    {
        dsp.prepare (newSampleRate, maxBlockSize, numChannels);
    }

    void resetDsp() override { dsp.reset(); }

    void processDsp (AudioBuffer<float>& buffer) override { dsp.process (buffer, settings()); }

private:
    TransientShaperDsp::Settings settings() const
    {
        TransientShaperDsp::Settings s;
        s.attack = param ("attack") / 100.0f;
        s.sustain = param ("sustain") / 100.0f;
        s.speed = param ("speed");
        s.clip = param ("clip") > 0.5f;
        s.outputDb = param ("output");
        s.pump = param ("pump");
        return s;
    }

    TransientShaperDsp dsp;
};

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TransientShaperProcessor(); }
