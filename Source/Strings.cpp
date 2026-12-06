// FH Transient Shaper: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen: Schlüssel = bisheriger deutscher Name (steht so in gespeicherten Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter (Host und Editor)
        { "param.attack",  "Attack",  "Attack" },
        { "param.sustain", "Sustain", "Sustain" },
        { "param.speed",   "Speed",   "Speed" },
        { "param.clip",    "Clip",    "Clip" },
        { "param.output",  "Output",  "Output" },
        { "param.pump",    "Pump",    "Pump" },

        // Anzeige
        { "label.gainHistory", "Gain history", "Gain-Verlauf" },
        { "label.signal",      "Signal",       "Signal" },
        // Anzeige (gemeinsame HistoryDisplay)
        { "label.legendIn", "In", "Ein" },
        { "label.legendOut", "Out", "Aus" },
        { "tip.history", "History: input (area) and gain - up is louder, down is quieter (+/-12 dB)",
                         "Verlauf: Eingang (Fläche) und Verstärkung - nach oben lauter, nach unten leiser (+/-12 dB)" },

        // Preset-Kategorie (nicht im Kit)
        { "Spuren", "Tracks", "Spuren" },

        // Werks-Presets (Schlüssel = bisheriger deutscher Name)
        { "Kick: mehr Klick",        "Kick: More Click",        "Kick: mehr Klick" },
        { "Kick mit Punch",          "Punchy Kick",             "Kick mit Punch" },
        { "Kick: mehr Körper",       "Kick: More Body",         "Kick: mehr Körper" },
        { "Snare straff",            "Tight Snare",             "Snare straff" },
        { "Snare knallt",            "Snappy Snare",            "Snare knallt" },
        { "Snare mit Raum",          "Snare with Room",         "Snare mit Raum" },
        { "Hi-Hats und Becken kurz", "Short Hats and Cymbals",  "Hi-Hats und Becken kurz" },
        { "Drumbus lebendig",        "Lively Drum Bus",         "Drumbus lebendig" },
        { "Akustik weicher",         "Softer Acoustic",         "Akustik weicher" },
        { "Synth-Pluck schnippt",    "Snappy Synth Pluck",      "Synth-Pluck schnippt" },
        { "Ausklang aufblasen",      "Huge Tail",               "Ausklang aufblasen" },
        { "Anschlag pumpt",          "Pumping Attack",          "Anschlag pumpt" },
    };
    return table;
}
