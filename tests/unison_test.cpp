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

// Standalone checks for unison pitch, beat rate and strings-per-key.
// Build: g++ -std=c++11 -I modules/core/piano -I modules/core tests/unison_test.cpp -o unison_test

#include "unison.h"

#include <cmath>
#include <iostream>
#include <string>

namespace {

int gFailures = 0;

void expect(bool condition, int line, const char *text)
{
    if (!condition) {
        std::cerr << "FAIL line " << line << ": " << text << "\n";
        ++gFailures;
    }
}

void expectNear(double actual, double expected, double eps, int line)
{
    if (!(std::fabs(actual - expected) <= eps)) {
        std::cerr << "FAIL line " << line << ": " << actual << " vs " << expected << "\n";
        ++gFailures;
    }
}

}  // namespace

#define EXPECT(cond) expect((cond), __LINE__, #cond)
#define EXPECT_NEAR(actual, expected, eps) expectNear((actual), (expected), (eps), __LINE__)

int main()
{
    EXPECT_NEAR(unison::centsBetween(440.0, 440.0), 0.0, 1e-9);
    const double semitone = 440.0 * std::pow(2.0, 100.0 / 1200.0);
    EXPECT_NEAR(unison::centsBetween(semitone, 440.0), 100.0, 1e-6);
    EXPECT(unison::centsBetween(430.0, 440.0) < 0);
    EXPECT(std::isnan(unison::centsBetween(0.0, 440.0)));
    EXPECT(std::isnan(unison::beatRateHz(-1.0, 440.0)));
    EXPECT_NEAR(unison::beatRateHz(443.0, 440.0), 3.0, 1e-12);

    // Computed pitches are stored at A4 = 440. Concert pitch scales the target.
    EXPECT_NEAR(unison::targetFrequency(440.0, 442.0), 442.0, 1e-9);
    EXPECT_NEAR(unison::targetFrequency(220.0, 432.0), 216.0, 1e-9);
    EXPECT(unison::targetFrequency(0.0, 440.0) == 0.0);

    const unison::Breaks grand = unison::defaultBreaks(piano::PT_GRAND, 88, 48);
    EXPECT(grand.lastSingle == 7);
    EXPECT(grand.lastDouble == 19);
    EXPECT(unison::stringCountForIndex(0, grand, 0) == 1);
    EXPECT(unison::stringCountForIndex(7, grand, 0) == 1);
    EXPECT(unison::stringCountForIndex(8, grand, 0) == 2);
    EXPECT(unison::stringCountForIndex(19, grand, 0) == 2);
    EXPECT(unison::stringCountForIndex(20, grand, 0) == 3);
    EXPECT(unison::stringCountForIndex(48, grand, 0) == 3);
    EXPECT(unison::stringCountForIndex(48, grand, 2) == 2);
    EXPECT(unison::stringCountForIndex(0, grand, 3) == 3);
    EXPECT(unison::stringCountForIndex(48, grand, 9) == 3);

    const unison::Breaks upright = unison::defaultBreaks(piano::PT_UPRIGHT, 88, 48);
    EXPECT(upright.lastSingle == 12);
    EXPECT(upright.lastDouble == 27);
    EXPECT(unison::stringCountForIndex(12, upright, 0) == 1);
    EXPECT(unison::stringCountForIndex(13, upright, 0) == 2);
    EXPECT(unison::stringCountForIndex(27, upright, 0) == 2);
    EXPECT(unison::stringCountForIndex(28, upright, 0) == 3);

    EXPECT(unison::noteName(0, 48) == "A0");
    EXPECT(unison::noteName(7, 48) == "E1");
    EXPECT(unison::noteName(48, 48) == "A4");
    EXPECT(unison::noteName(87, 48) == "C8");
    EXPECT(unison::noteName(-1, 48) == "--");

    EXPECT(unison::describeStringing(grand, 88, 48) ==
           "Keys 1-8 (A0-E1): 1 string. Keys 9-20 (F1-E2): 2 strings. Keys 21-88 (F2-C8): 3 strings.");
    EXPECT(unison::describeStringing(upright, 88, 48) ==
           "Keys 1-13 (A0-A1): 1 string. Keys 14-28 (A#1-C3): 2 strings. Keys 29-88 (C#3-C8): 3 strings.");

    unison::Breaks allTriple;
    allTriple.lastSingle = -1;
    allTriple.lastDouble = -1;
    EXPECT(unison::describeStringing(allTriple, 88, 48) ==
           "Keys 1-88 (A0-C8): 3 strings.");
    EXPECT(unison::stringCountForIndex(0, allTriple, 0) == 3);

    const unison::Breaks shifted = unison::shiftBreaks(grand, 1, 88);
    EXPECT(shifted.lastSingle == 8);
    EXPECT(shifted.lastDouble == 20);
    const unison::Breaks shiftedOff = unison::shiftBreaks(grand, -20, 88);
    EXPECT(shiftedOff.lastSingle == -1);
    EXPECT(shiftedOff.lastDouble == -1);

    // A keyboard that starts at F1 has no singles; doubles run through E2.
    const unison::Breaks shortGrand = unison::defaultBreaks(piano::PT_GRAND, 45, 40);
    EXPECT(shortGrand.lastSingle == -1);
    EXPECT(shortGrand.lastDouble == 11);
    EXPECT(unison::stringCountForIndex(0, shortGrand, 0) == 2);

    double captured[unison::MaxStringsPerKey] = {442.0, 438.0, 450.0};
    const unison::ReadingView bichord = unison::buildReadingView(2, 2, 440.0, 440.0, captured);
    EXPECT(bichord.showPanel);
    EXPECT(!bichord.showAsSingleOverride);
    EXPECT(!bichord.overridden);
    EXPECT_NEAR(bichord.targetHz, 440.0, 1e-12);
    EXPECT(bichord.rows[0].captured);
    EXPECT(bichord.rows[1].captured);
    EXPECT(!bichord.rows[2].captured); // third string is not part of a bichord
    EXPECT(bichord.rows[0].hasTargetCents);
    EXPECT(bichord.rows[1].hasTargetCents);
    EXPECT_NEAR(bichord.rows[0].centsFromTarget, unison::centsBetween(442.0, 440.0), 1e-9);
    EXPECT_NEAR(bichord.rows[1].centsFromTarget, unison::centsBetween(438.0, 440.0), 1e-9);
    EXPECT(bichord.pairCount == 1);
    EXPECT(bichord.pairs[0].a == 0 && bichord.pairs[0].b == 1);
    EXPECT_NEAR(bichord.pairs[0].beatHz, 4.0, 1e-12);
    EXPECT(bichord.pairs[0].cents > 0);

    // No computed curve yet: still compare the strings with each other.
    const unison::ReadingView noTarget = unison::buildReadingView(2, 3, 0.0, 440.0, captured);
    EXPECT(noTarget.overridden);
    EXPECT(noTarget.targetHz == 0.0);
    EXPECT(!noTarget.rows[0].hasTargetCents);
    EXPECT(noTarget.pairCount == 1);

    double partial[unison::MaxStringsPerKey] = {440.0, 0.0, 441.0};
    const unison::ReadingView trichord = unison::buildReadingView(3, 3, 440.0, 442.0, partial);
    EXPECT_NEAR(trichord.targetHz, 442.0, 1e-9);
    EXPECT(trichord.pairCount == 1);
    EXPECT(trichord.pairs[0].a == 0 && trichord.pairs[0].b == 2);
    EXPECT_NEAR(trichord.pairs[0].beatHz, 1.0, 1e-12);

    double silent[unison::MaxStringsPerKey] = {0.0, 0.0, 0.0};
    const unison::ReadingView monochord = unison::buildReadingView(1, 1, 27.5, 440.0, silent);
    EXPECT(!monochord.showPanel);
    EXPECT(!monochord.showAsSingleOverride);
    EXPECT(monochord.pairCount == 0);

    const unison::ReadingView forced = unison::buildReadingView(1, 3, 440.0, 440.0, silent);
    EXPECT(!forced.showPanel);
    EXPECT(forced.showAsSingleOverride);
    EXPECT(forced.overridden);

    EXPECT(unison::formatHz(440.0) == "440.00 Hz");
    EXPECT(unison::formatCents(0.0) == "+0.0 ct");
    EXPECT(unison::formatCents(100.0) == "+100.0 ct");
    EXPECT(unison::formatCents(-2.5) == "-2.5 ct");
    EXPECT(unison::formatBeat(0.5) == "0.50 Hz beat");

    if (gFailures != 0) {
        std::cerr << gFailures << " failure(s)\n";
        return 1;
    }
    std::cout << "unison tests passed\n";
    return 0;
}
