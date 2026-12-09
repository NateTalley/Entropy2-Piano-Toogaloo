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
//        Decide whether an interrupted session should be offered again
//=============================================================================

#ifndef RECOVERYDECISION_H
#define RECOVERYDECISION_H

#include <string>

namespace recovery {

/// What to do with a recovery copy found at launch.
enum class Offer {
    None,           ///< No recovery file.
    Restore,        ///< Recovery is newer than the last explicit save.
    DropStale       ///< The user's file is as new as, or newer than, the copy.
};

/// Recovery is offered only when it is strictly newer than the .ept it
/// belongs to. An unsaved session (no source path) or a missing .ept is
/// newer than "no explicit save".
inline Offer classify(bool recoveryExists,
                      const std::string &sourcePath,
                      bool sourceExists,
                      long long recoveryMtimeMs,
                      long long sourceMtimeMs)
{
    if (!recoveryExists) return Offer::None;
    if (sourcePath.empty() || !sourceExists) return Offer::Restore;
    if (recoveryMtimeMs > sourceMtimeMs) return Offer::Restore;
    return Offer::DropStale;
}

/// One-line sidecar. The path may contain spaces; it may not contain newlines.
inline std::string formatMeta(const std::string &sourcePath)
{
    return std::string("source=") + sourcePath + "\n";
}

/// \return false when the text is not a recovery sidecar.
inline bool parseMeta(const std::string &text, std::string *sourcePath)
{
    const std::string key = "source=";
    if (text.compare(0, key.size(), key) != 0) return false;
    std::string path = text.substr(key.size());
    const std::string::size_type end = path.find('\n');
    if (end != std::string::npos) path.erase(end);
    if (!path.empty() && path[path.size() - 1] == '\r') path.erase(path.size() - 1);
    if (sourcePath) *sourcePath = path;
    return true;
}

}  // namespace recovery

#endif // RECOVERYDECISION_H
