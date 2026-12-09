/*****************************************************************************
 * Copyright 2016 Haye Hinrichsen, Christoph Wick
 *
 * This file is part of Entropy Piano Tuner.
 *
 * Entropy Piano Tuner is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by the
 * Free Software Foundation, either version 3 of the License, or (at your
 * option) any later version.
 *
 * Entropy Piano Tuner is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY
 * or FITNESS FOR A PARTICULAR PURPOSE. See the GNU General Public License for
 * more details.
 *
 * You should have received a copy of the GNU General Public License along with
 * Entropy Piano Tuner. If not, see http://www.gnu.org/licenses/.
 *****************************************************************************/

//=============================================================================
//          Unison strings: shared target, per-string measurements
//=============================================================================

#ifndef UNISON_H
#define UNISON_H

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

#include "pianodefines.h"

///////////////////////////////////////////////////////////////////////////////
/// \brief Helpers for keys that have more than one string.
///
/// A piano key is still one pitch. Strings of the same key (a unison) are
/// meant to be tuned to that single computed target, not to different notes
/// of a chord. These functions turn a measured frequency into cents against
/// that target and into a beat rate against another string of the same key.
///
/// How many strings a key has is not stored on each key by default. It is
/// derived from two break points, which themselves default from the piano
/// type and where A4 sits on the keyboard. A key may override that count.
///////////////////////////////////////////////////////////////////////////////

namespace unison {

static const int MaxStringsPerKey = 3;

/// Inclusive key indices. -1 means "no keys of this class".
/// Keys [0, lastSingle] have one string.
/// Keys (lastSingle, lastDouble] have two strings.
/// Keys after lastDouble have three strings.
struct Breaks {
    int lastSingle = -1;
    int lastDouble = -1;
};

struct StringRow {
    bool captured = false;
    double hz = 0;
    bool hasTargetCents = false;
    double centsFromTarget = 0;
};

struct PairRow {
    int a = 0;
    int b = 0;
    double cents = 0;     ///< String a relative to string b. Positive: a is sharper.
    double beatHz = 0;    ///< |f_a - f_b|, the fundamental unison beat rate.
};

struct ReadingView {
    bool showPanel = false;
    bool showAsSingleOverride = false;
    int stringCount = 1;
    int layoutCount = 1;
    bool overridden = false;
    double targetHz = 0;
    StringRow rows[MaxStringsPerKey];
    PairRow pairs[MaxStringsPerKey];
    int pairCount = 0;
};

inline bool isFinitePositive(double hz)
{
    return std::isfinite(hz) && hz > 0;
}

/// Cents of \p measuredHz relative to \p referenceHz.
/// Positive means measured is sharper. NaN if either frequency is not positive.
inline double centsBetween(double measuredHz, double referenceHz)
{
    if (!isFinitePositive(measuredHz) || !isFinitePositive(referenceHz)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return 1200.0 * std::log(measuredHz / referenceHz) / std::log(2.0);
}

/// Estimated beat rate of two unison strings, in Hz.
///
/// Two nearly equal fundamentals beat at their frequency difference. This is
/// the pulse a tuner hears on the unison itself. Higher partials beat faster
/// (about n times this rate) and are not modelled separately.
inline double beatRateHz(double hzA, double hzB)
{
    if (!isFinitePositive(hzA) || !isFinitePositive(hzB)) {
        return std::numeric_limits<double>::quiet_NaN();
    }
    return std::fabs(hzA - hzB);
}

/// Tuning target in Hz. Computed frequencies are stored as if A4 were 440 Hz,
/// matching FFTAnalyzer::detectFrequencyOfKnownKey.
inline double targetFrequency(double computedFrequencyHz, double concertPitchHz)
{
    if (!isFinitePositive(computedFrequencyHz)) return 0;
    const double a4 = isFinitePositive(concertPitchHz) ? concertPitchHz : 440.0;
    return (a4 / 440.0) * computedFrequencyHz;
}

inline int clampKeyIndex(int index, int numberOfKeys)
{
    if (numberOfKeys <= 0) return -1;
    if (index < -1) return -1;
    if (index > numberOfKeys - 1) return numberOfKeys - 1;
    return index;
}

/// Note name in the same American notation as Keyboard::getNoteName.
inline std::string noteName(int keyIndex, int keyNumberOfA4)
{
    if (keyIndex < 0) return std::string("--");
    const int cKey = keyNumberOfA4 - 9;
    const int octave = (keyIndex - cKey + 120) / 12 - 6;
    int index = (keyIndex - cKey + 120) % 12;
    if (index < 0) index += 12;
    static const char *names[12] = {
        "C","C#","D","D#","E","F","F#","G","G#","A","A#","B"
    };
    if (octave < 0 || octave > 9) return std::string(names[index]);
    return std::string(names[index]) + static_cast<char>('0' + octave);
}

/// Default unison breaks, as semitone offsets from A4 so they follow the
/// keyboard when the compass or the position of A4 changes.
///
/// Grand, standard 88-key compass (A4 at index 48), about 236 strings:
///   singles A0-E1 (8), bichords F1-E2 (12), trichords F2-C8 (68).
/// Upright, same compass, about 223 strings:
///   singles A0-A1 (13), bichords A#1-C3 (15), trichords C#3-C8 (60).
/// These are typical scale breaks, not a measurement of one instrument.
inline Breaks defaultBreaks(piano::PianoType type, int numberOfKeys, int keyNumberOfA4)
{
    const bool upright = (type == piano::PT_UPRIGHT);
    const int singleOffset = upright ? -36 : -41; // A1 or E1
    const int doubleOffset = upright ? -21 : -29; // C3 or E2
    Breaks breaks;
    breaks.lastSingle = clampKeyIndex(keyNumberOfA4 + singleOffset, numberOfKeys);
    breaks.lastDouble = clampKeyIndex(keyNumberOfA4 + doubleOffset, numberOfKeys);
    if (breaks.lastDouble < breaks.lastSingle) breaks.lastDouble = breaks.lastSingle;
    return breaks;
}

inline Breaks shiftBreaks(Breaks breaks, int shift, int numberOfKeys)
{
    Breaks shifted;
    shifted.lastSingle = clampKeyIndex(breaks.lastSingle + shift, numberOfKeys);
    shifted.lastDouble = clampKeyIndex(breaks.lastDouble + shift, numberOfKeys);
    if (shifted.lastDouble < shifted.lastSingle) shifted.lastDouble = shifted.lastSingle;
    return shifted;
}

/// \p overrideCount is 0 to use the layout, or 1..3 to force that key.
inline int stringCountForIndex(int keyIndex, Breaks breaks, int overrideCount)
{
    if (overrideCount >= 1 && overrideCount <= MaxStringsPerKey) return overrideCount;
    if (keyIndex <= breaks.lastSingle) return 1;
    if (keyIndex <= breaks.lastDouble) return 2;
    return 3;
}

inline std::string formatHz(double hz)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%.2f Hz", hz);
    return std::string(buf);
}

inline std::string formatCents(double cents)
{
    char buf[32];
    std::snprintf(buf, sizeof(buf), "%+.1f ct", cents);
    return std::string(buf);
}

inline std::string formatBeat(double hz)
{
    char buf[40];
    std::snprintf(buf, sizeof(buf), "%.2f Hz beat", hz);
    return std::string(buf);
}

inline std::string describeStringing(Breaks breaks, int numberOfKeys, int keyNumberOfA4)
{
    if (numberOfKeys <= 0) return std::string("No keys.");
    if (breaks.lastDouble < breaks.lastSingle) breaks.lastDouble = breaks.lastSingle;

    struct Section {
        int first;
        int last;
        int count;
    };
    Section sections[3];
    int n = 0;
    if (breaks.lastSingle >= 0) {
        sections[n].first = 0;
        sections[n].last = breaks.lastSingle;
        sections[n].count = 1;
        ++n;
    }
    const int doubleFirst = breaks.lastSingle + 1;
    if (doubleFirst <= breaks.lastDouble) {
        sections[n].first = doubleFirst;
        sections[n].last = breaks.lastDouble;
        sections[n].count = 2;
        ++n;
    }
    const int tripleFirst = breaks.lastDouble + 1;
    if (tripleFirst <= numberOfKeys - 1) {
        sections[n].first = tripleFirst;
        sections[n].last = numberOfKeys - 1;
        sections[n].count = 3;
        ++n;
    }

    std::string text;
    for (int i = 0; i < n; ++i) {
        if (i > 0) text += " ";
        const Section &s = sections[i];
        char range[64];
        std::snprintf(range, sizeof(range), "Keys %d-%d (", s.first + 1, s.last + 1);
        text += range;
        text += noteName(s.first, keyNumberOfA4);
        text += "-";
        text += noteName(s.last, keyNumberOfA4);
        text += "): ";
        text += (s.count == 1) ? "1 string." : (s.count == 2) ? "2 strings." : "3 strings.";
    }
    if (text.empty()) text = "No keys.";
    return text;
}

/// Build the numbers the tuning panel displays. Every string shares one target.
inline ReadingView buildReadingView(int stringCount,
                                    int layoutCount,
                                    double computedFrequencyHz,
                                    double concertPitchHz,
                                    const double capturedHz[MaxStringsPerKey])
{
    ReadingView view;
    if (stringCount < 1) stringCount = 1;
    if (stringCount > MaxStringsPerKey) stringCount = MaxStringsPerKey;
    if (layoutCount < 1) layoutCount = 1;
    if (layoutCount > MaxStringsPerKey) layoutCount = MaxStringsPerKey;

    view.stringCount = stringCount;
    view.layoutCount = layoutCount;
    view.overridden = (stringCount != layoutCount);
    view.showPanel = (stringCount >= 2);
    view.showAsSingleOverride = (stringCount < 2 && layoutCount >= 2);
    view.targetHz = targetFrequency(computedFrequencyHz, concertPitchHz);

    for (int i = 0; i < stringCount; ++i) {
        StringRow &row = view.rows[i];
        row.captured = isFinitePositive(capturedHz[i]);
        row.hz = row.captured ? capturedHz[i] : 0;
        row.hasTargetCents = row.captured && view.targetHz > 0;
        row.centsFromTarget = row.hasTargetCents ? centsBetween(row.hz, view.targetHz) : 0;
    }

    view.pairCount = 0;
    for (int i = 0; i < stringCount; ++i) {
        if (!view.rows[i].captured) continue;
        for (int j = i + 1; j < stringCount; ++j) {
            if (!view.rows[j].captured) continue;
            if (view.pairCount >= MaxStringsPerKey) break;
            PairRow &pair = view.pairs[view.pairCount];
            pair.a = i;
            pair.b = j;
            pair.cents = centsBetween(view.rows[i].hz, view.rows[j].hz);
            pair.beatHz = beatRateHz(view.rows[i].hz, view.rows[j].hz);
            ++view.pairCount;
        }
    }
    return view;
}

}  // namespace unison

#endif // UNISON_H
