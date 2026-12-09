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

#include "sessionrecovery.h"

#include <QAbstractButton>
#include <QApplication>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QMessageBox>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>

#include "core/core.h"
#include "core/messages/message.h"
#include "core/messages/messagehandler.h"
#include "core/messages/messageprojectfile.h"
#include "core/piano/piano.h"
#include "core/system/eptexception.h"
#include "core/system/log.h"
#include "core/system/recoverydecision.h"
#include "piano/pianofileioxml.h"

namespace {

const int kDebounceMs = 1000;
const int kPeriodicMs = 30000;

bool isEptPath(const QString &path)
{
    return path.endsWith(QLatin1String(".ept"), Qt::CaseInsensitive);
}

bool sessionWorthSaving(const Piano &piano)
{
    if (piano.isStringingCustom()) return true;
    if (piano.getConcertPitch() != Piano::DEFAULT_CONCERT_PITCH) return true;
    const Keyboard &keyboard = piano.getKeyboard();
    if (keyboard.getNumberOfKeys() != Piano::DEFAULT_NUMBER_OF_KEYS) return true;
    if (keyboard.getKeyNumberOfA4() != Piano::DEFAULT_KEY_NUMBER_OF_A) return true;
    if (keyboard.getNumberOfBassKeys() != Piano::DEFAULT_KEYS_ON_BASS_BRIDGE) return true;
    for (int i = 0; i < keyboard.getNumberOfKeys(); ++i) {
        const Key &key = keyboard[i];
        if (key.isRecorded() || key.getRecordedFrequency() > 0
                || key.getComputedFrequency() > 0 || key.getTunedFrequency() > 0
                || key.getOverpull() != 0 || key.getStringCountOverride() != 0) {
            return true;
        }
        for (int s = 0; s < unison::MaxStringsPerKey; ++s) {
            if (key.getUnisonFrequency(s) > 0) return true;
        }
    }
    return false;
}

QString appDataDir()
{
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir().mkpath(dir);
    return dir;
}

}  // namespace

QMessageBox *createSessionRecoveryPrompt(QWidget *parent,
                                         const QString &sourceLabel,
                                         const QString &whenText)
{
    QMessageBox *box = new QMessageBox(parent);
    box->setIcon(QMessageBox::Question);
    box->setWindowTitle(QCoreApplication::translate("SessionRecovery", "Recover tuning session"));
    box->setText(QCoreApplication::translate("SessionRecovery",
                                             "A tuning session was interrupted before it was saved."));
    box->setInformativeText(
                QCoreApplication::translate(
                    "SessionRecovery",
                    "The autosave from %1 belongs to %2.\n"
                    "Restore loads that session. Your .ept file is left unchanged until you save.")
                .arg(whenText, sourceLabel));
    box->setStandardButtons(QMessageBox::Yes | QMessageBox::No);
    box->setDefaultButton(QMessageBox::Yes);
    box->button(QMessageBox::Yes)->setText(QCoreApplication::translate("SessionRecovery", "Restore"));
    box->button(QMessageBox::No)->setText(QCoreApplication::translate("SessionRecovery", "Discard"));
    return box;
}

SessionRecovery::SessionRecovery(Core *core, QObject *parent)
    : QObject(parent),
      MessageListener(),
      mCore(core)
{
    const QString dir = appDataDir();
    mEptPath = dir + QLatin1String("/session-recovery.ept");
    mMetaPath = dir + QLatin1String("/session-recovery.meta");

    mDebounce = new QTimer(this);
    mDebounce->setSingleShot(true);
    mDebounce->setInterval(kDebounceMs);
    connect(mDebounce, SIGNAL(timeout()), this, SLOT(saveNow()));

    // Live tuning keeps updating the same key, which would otherwise postpone
    // the debounce for as long as the note sounds. This caps that wait.
    mDeadline = new QTimer(this);
    mDeadline->setSingleShot(true);
    mDeadline->setInterval(5000);
    connect(mDeadline, SIGNAL(timeout()), this, SLOT(saveNow()));

    mPeriodic = new QTimer(this);
    mPeriodic->setInterval(kPeriodicMs);
    connect(mPeriodic, SIGNAL(timeout()), this, SLOT(saveNow()));

    connect(qApp, SIGNAL(applicationStateChanged(Qt::ApplicationState)),
            this, SLOT(onApplicationStateChanged(Qt::ApplicationState)));
}

void SessionRecovery::offer(QWidget *parent)
{
    mSuppress = true;
    QFileInfo recoveryInfo(mEptPath);
    const bool recoveryExists = recoveryInfo.exists() && recoveryInfo.size() > 0;

    QString sourcePath;
    if (recoveryExists) {
        QFile meta(mMetaPath);
        if (meta.open(QIODevice::ReadOnly | QIODevice::Text)) {
            std::string parsed;
            const QByteArray raw = meta.readAll();
            if (!recovery::parseMeta(std::string(raw.constData(), static_cast<size_t>(raw.size())), &parsed)) {
                sourcePath.clear();
            } else {
                sourcePath = QString::fromStdString(parsed);
            }
        }
    }

    const bool sourceKnown = !sourcePath.isEmpty();
    QFileInfo sourceInfo(sourcePath);
    const bool sourceExists = sourceKnown && sourceInfo.exists();
    const long long recoveryMs = recoveryExists ? recoveryInfo.lastModified().toMSecsSinceEpoch() : 0;
    const long long sourceMs = sourceExists ? sourceInfo.lastModified().toMSecsSinceEpoch() : 0;
    const recovery::Offer decision = recovery::classify(
                recoveryExists,
                sourcePath.toStdString(),
                sourceExists,
                recoveryMs,
                sourceMs);

    if (decision == recovery::Offer::DropStale) {
        LogI("Recovery copy is not newer than the saved file. Removing it.");
        discard();
    } else if (decision == recovery::Offer::Restore) {
        const QString whenText = recoveryInfo.lastModified().toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm"));
        const QString sourceLabel = sourcePath.isEmpty()
                ? tr("an unsaved piano")
                : QFileInfo(sourcePath).fileName();
        QMessageBox *box = createSessionRecoveryPrompt(parent, sourceLabel, whenText);
        const int choice = box->exec();
        delete box;
        if (choice == QMessageBox::Yes) {
            Piano recovered;
            QString storedSource;
            if (readRecovery(&recovered, &storedSource)) {
                const std::wstring path = storedSource.isEmpty()
                        ? std::wstring()
                        : storedSource.toStdWString();
                mCore->getProjectManager()->replacePiano(recovered, path, true);
                mSourcePath = storedSource;
                LogI("Restored tuning session from %s", mEptPath.toStdString().c_str());
            } else {
                QMessageBox::warning(parent, tr("Recover tuning session"),
                                     tr("The autosave could not be read and was discarded."));
                discard();
            }
        } else {
            discard();
        }
    }

    mSuppress = false;
    mArmed = true;
    mPeriodic->start();
}

void SessionRecovery::discard()
{
    mDebounce->stop();
    mDeadline->stop();
    mDirty = false;
    mForce = false;
    QFile::remove(mEptPath);
    QFile::remove(mMetaPath);
}

void SessionRecovery::schedule(bool force)
{
    if (!mArmed || mSuppress) return;
    mDirty = true;
    if (force) mForce = true;
    mDebounce->start();
    if (!mDeadline->isActive()) mDeadline->start();
}

void SessionRecovery::rememberSourcePath()
{
    if (!mCore || !mCore->getProjectManager()) return;
    const QString path = QString::fromStdWString(mCore->getProjectManager()->getCurrentFilePath());
    if (isEptPath(path)) mSourcePath = path;
}

void SessionRecovery::saveNow()
{
    if (!mArmed || mSuppress || !mDirty) return;
    if (!mCore || !mCore->getPianoManager()) return;
    const Piano &piano = mCore->getPianoManager()->getPiano();
    if (!mForce && !sessionWorthSaving(piano)) {
        mDirty = false;
        mForce = false;
        mDebounce->stop();
        mDeadline->stop();
        return;
    }
    rememberSourcePath();
    if (!writeRecovery()) {
        LogW("Could not write the session recovery copy.");
        return;
    }
    mDirty = false;
    mForce = false;
    mDebounce->stop();
    mDeadline->stop();
    LogI("Session recovery written to %s", mEptPath.toStdString().c_str());
}

bool SessionRecovery::writeRecovery()
{
    QSaveFile ept(mEptPath);
    if (!ept.open(QIODevice::WriteOnly)) return false;
    try {
        PianoFileIOXml writer;
        writer.write(&ept, mCore->getPianoManager()->getPiano());
    } catch (const EptException &e) {
        LogW("Recovery write failed: %s", e.what());
        ept.cancelWriting();
        return false;
    }
    if (ept.error() != QFile::NoError || !ept.commit()) return false;

    QSaveFile meta(mMetaPath);
    if (!meta.open(QIODevice::WriteOnly | QIODevice::Text)) return false;
    const QByteArray body = QByteArray::fromStdString(recovery::formatMeta(mSourcePath.toStdString()));
    if (meta.write(body) != body.size()) {
        meta.cancelWriting();
        return false;
    }
    return meta.commit();
}

bool SessionRecovery::readRecovery(Piano *piano, QString *sourcePath) const
{
    if (!piano) return false;
    QFile ept(mEptPath);
    if (!ept.open(QIODevice::ReadOnly)) return false;
    try {
        PianoFileIOXml reader;
        reader.read(&ept, *piano);
    } catch (const EptException &) {
        return false;
    }

    QString parsed;
    QFile meta(mMetaPath);
    if (meta.open(QIODevice::ReadOnly | QIODevice::Text)) {
        std::string path;
        const QByteArray raw = meta.readAll();
        if (recovery::parseMeta(std::string(raw.constData(), static_cast<size_t>(raw.size())), &path)) {
            parsed = QString::fromStdString(path);
        }
    }
    if (sourcePath) *sourcePath = parsed;
    return true;
}

void SessionRecovery::handleMessage(MessagePtr m)
{
    if (!m || mSuppress) return;
    switch (m->getType()) {
    case Message::MSG_PROJECT_FILE: {
        if (!mArmed) return;
        auto message(std::static_pointer_cast<MessageProjectFile>(m));
        switch (message->getFileMessageType()) {
        case MessageProjectFile::FILE_SAVED: {
            const QString saved = QString::fromStdWString(
                        mCore->getProjectManager()->getCurrentFilePath());
            // A CSV export also reports "saved" but must not retire the session.
            if (isEptPath(saved)) {
                mSourcePath = saved;
                discard();
            }
            break;
        }
        case MessageProjectFile::FILE_CREATED:
        case MessageProjectFile::FILE_OPENED:
            // The previous session was saved or deliberately left behind.
            discard();
            mSourcePath.clear();
            rememberSourcePath();
            break;
        case MessageProjectFile::FILE_EDITED:
            schedule(true);
            break;
        default:
            break;
        }
        break;
    }
    case Message::MSG_KEY_DATA_CHANGED:
    case Message::MSG_CHANGE_TUNING_CURVE:
    case Message::MSG_FINAL_KEY:
    case Message::MSG_CLEAR_RECORDING:
        schedule(false);
        break;
    default:
        break;
    }
}

void SessionRecovery::onApplicationStateChanged(Qt::ApplicationState state)
{
    if (!mArmed || !mDirty) return;
    if (state == Qt::ApplicationSuspended || state == Qt::ApplicationHidden) {
        saveNow();
    }
}
