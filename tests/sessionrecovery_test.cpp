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

// Build: g++ -std=c++11 -I modules/core tests/sessionrecovery_test.cpp -o sessionrecovery_test

#include "system/recoverydecision.h"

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

}  // namespace

#define EXPECT(cond) expect((cond), __LINE__, #cond)

int main()
{
    using recovery::Offer;

    EXPECT(recovery::classify(false, "", false, 0, 0) == Offer::None);
    EXPECT(recovery::classify(false, "/p/a.ept", true, 50, 10) == Offer::None);

    // Never explicitly saved.
    EXPECT(recovery::classify(true, "", false, 100, 0) == Offer::Restore);

    // The .ept disappeared; the autosave is the remaining copy.
    EXPECT(recovery::classify(true, "/p/a.ept", false, 100, 0) == Offer::Restore);

    // Autosave is strictly newer than the file the user saved.
    EXPECT(recovery::classify(true, "/p/a.ept", true, 2000, 1000) == Offer::Restore);

    // Explicit save is newer, or the timestamps match.
    EXPECT(recovery::classify(true, "/p/a.ept", true, 1000, 2000) == Offer::DropStale);
    EXPECT(recovery::classify(true, "/p/a.ept", true, 1000, 1000) == Offer::DropStale);

    std::string path;
    EXPECT(recovery::parseMeta(recovery::formatMeta("/home/dice/my piano.ept"), &path));
    EXPECT(path == "/home/dice/my piano.ept");

    EXPECT(recovery::parseMeta(recovery::formatMeta(""), &path));
    EXPECT(path.empty());

    EXPECT(recovery::parseMeta("source=/tmp/a.ept\nignored=1\n", &path));
    EXPECT(path == "/tmp/a.ept");

    EXPECT(recovery::parseMeta("source=/tmp/a.ept\r\n", &path));
    EXPECT(path == "/tmp/a.ept");

    EXPECT(!recovery::parseMeta("not a sidecar", &path));

    if (gFailures != 0) {
        std::cerr << gFailures << " failure(s)\n";
        return 1;
    }
    std::cout << "session recovery tests passed\n";
    return 0;
}
