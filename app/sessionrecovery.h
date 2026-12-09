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

#ifndef SESSIONRECOVERY_H
#define SESSIONRECOVERY_H

#include <QObject>
#include <QString>

#include "core/messages/messagelistener.h"

class Core;
class QMessageBox;
class QWidget;

///////////////////////////////////////////////////////////////////////////////
/// \brief Autosave of the current piano into the app-data directory.
///
/// The user's .ept file is written only when they save. This object keeps a
/// second copy (recorded keys, spectra, tuning curve, pitch markers, unison
/// captures and overrides) and replaces it atomically. On the next launch,
/// a copy newer than the last explicit save can be restored or discarded.
///////////////////////////////////////////////////////////////////////////////

class SessionRecovery : public QObject, public MessageListener
{
    Q_OBJECT
public:
    explicit SessionRecovery(Core *core, QObject *parent = nullptr);

    /// Look for a recovery copy and ask the user. Call once startup files
    /// have been loaded. Listening for new changes starts after this returns.
    void offer(QWidget *parent);

    /// Delete the recovery copy. Used after an explicit save or a clean close.
    void discard();

    QString recoveryPath() const { return mEptPath; }

private slots:
    void saveNow();
    void onApplicationStateChanged(Qt::ApplicationState state);

private:
    void handleMessage(MessagePtr m) override;
    void schedule(bool force);
    void rememberSourcePath();
    bool writeRecovery();
    bool readRecovery(class Piano *piano, QString *sourcePath) const;

    Core *mCore = nullptr;
    class QTimer *mDebounce = nullptr;
    class QTimer *mDeadline = nullptr;
    class QTimer *mPeriodic = nullptr;
    QString mEptPath;
    QString mMetaPath;
    QString mSourcePath;
    bool mArmed = false;
    bool mSuppress = false;
    bool mDirty = false;
    bool mForce = false;
};

/// The restore prompt, shared by the live offer and the screenshot path.
QMessageBox *createSessionRecoveryPrompt(QWidget *parent,
                                         const QString &sourceLabel,
                                         const QString &whenText);

#endif // SESSIONRECOVERY_H
