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

#include "unisonscreenshot.h"

#include <QApplication>
#include <QDir>
#include <QString>

#include "displaysize.h"
#include "mainwindow/tuningindicatorgroupbox.h"
#include "mainwindow/unisonpanel.h"
#include "core/piano/unison.h"
#include "sessionrecovery.h"

#include <QMessageBox>

namespace {

bool grabGroup(TuningIndicatorGroupBox &group,
               UnisonPanel *panel,
               const QString &path,
               const unison::ReadingView &view,
               const QString &note,
               double liveHz,
               int activeString,
               bool expanded)
{
    panel->applyView(view, note, liveHz, activeString, expanded);
    group.adjustSize();
    int height = group.sizeHint().height();
    if (height < 260) height = 260;
    group.resize(1020, height);
    group.show();
    QApplication::processEvents();
    const QPixmap pix = group.grab();
    return !pix.isNull() && pix.save(path);
}

}  // namespace

int renderUnisonScreenshots(const QString &directory)
{
    QDir().mkpath(directory);

    // Desktop-sized layout so the tuning group keeps its titled frame.
    new DisplaySizeDefines(15.0, 12.0);

    TuningIndicatorGroupBox group(nullptr);
    group.setWindowTitle(QStringLiteral("Tuning"));
    UnisonPanel *panel = group.unisonPanel();
    panel->setPreviewMode(true);

    double trichord[unison::MaxStringsPerKey] = {439.40, 440.55, 0.0};
    const unison::ReadingView three = unison::buildReadingView(3, 3, 440.0, 440.0, trichord);

    double bichord[unison::MaxStringsPerKey] = {65.20, 65.55, 0.0};
    const unison::ReadingView two = unison::buildReadingView(2, 2, 65.41, 440.0, bichord);

    double none[unison::MaxStringsPerKey] = {0.0, 0.0, 0.0};
    const unison::ReadingView single = unison::buildReadingView(1, 1, 27.50, 440.0, none);
    const unison::ReadingView forcedSingle = unison::buildReadingView(1, 3, 440.0, 440.0, none);

    struct Shot {
        const char *name;
        const unison::ReadingView *view;
        const char *note;
        double liveHz;
        int active;
        bool expanded;
    };
    const Shot shots[] = {
        {"unison-trichord.png", &three, "A4", 440.20, 2, true},
        {"unison-bichord.png", &two, "C2", 65.48, 1, true},
        {"unison-collapsed.png", &three, "A4", 440.20, 2, false},
        {"unison-single.png", &single, "A0", 0.0, 0, true},
        {"unison-override.png", &forcedSingle, "A4", 0.0, 0, true},
    };

    for (const Shot &shot : shots) {
        const QString path = directory + QLatin1Char('/') + QLatin1String(shot.name);
        if (!grabGroup(group, panel, path, *shot.view, QString::fromLatin1(shot.note),
                       shot.liveHz, shot.active, shot.expanded)) {
            return 1;
        }
    }

    QMessageBox *prompt = createSessionRecoveryPrompt(
                nullptr,
                QStringLiteral("Steinway-D.ept"),
                QStringLiteral("2026-12-09 01:15"));
    prompt->show();
    QApplication::processEvents();
    prompt->adjustSize();
    const QPixmap promptPix = prompt->grab();
    const bool promptSaved = !promptPix.isNull()
            && promptPix.save(directory + QLatin1String("/session-recovery-prompt.png"));
    delete prompt;
    return promptSaved ? 0 : 1;
}
