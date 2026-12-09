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

#include "unisonpanel.h"

#include <QButtonGroup>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QStringList>
#include <QToolButton>
#include <QVBoxLayout>

#include "core/messages/message.h"
#include "core/messages/messagehandler.h"
#include "core/messages/messagekeydatachanged.h"
#include "core/messages/messagekeyselectionchanged.h"
#include "core/messages/messagetuningdeviation.h"
#include "core/piano/key.h"
#include "core/piano/pianomanager.h"

namespace {

QString centsStyle(double cents)
{
    const double a = std::fabs(cents);
    if (a < 1.0) return QStringLiteral("color: #1b7f3a;");
    if (a < 5.0) return QStringLiteral("color: #8a5a00;");
    return QStringLiteral("color: #a12626;");
}

QString emdash()
{
    return QString::fromUtf8("—");
}

}  // namespace

UnisonPanel::UnisonPanel(QWidget *parent)
    : QWidget(parent),
      MessageListener()
{
    setObjectName(QStringLiteral("unisonPanel"));
    setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Preferred);

    QVBoxLayout *outer = new QVBoxLayout(this);
    outer->setContentsMargins(4, 4, 4, 4);
    outer->setSpacing(4);

    mExpandButton = new QToolButton(this);
    mExpandButton->setText(tr("Unison") + QString::fromUtf8(" ▸"));
    mExpandButton->setToolTip(tr("Show the strings of this key."));
    mExpandButton->setAutoRaise(true);
    outer->addWidget(mExpandButton, 0, Qt::AlignTop);

    mOverrideBanner = new QWidget(this);
    QHBoxLayout *bannerLayout = new QHBoxLayout(mOverrideBanner);
    bannerLayout->setContentsMargins(0, 0, 0, 0);
    QLabel *bannerLabel = new QLabel(tr("This key is marked as one string."), mOverrideBanner);
    bannerLabel->setWordWrap(true);
    bannerLayout->addWidget(bannerLabel, 1);
    QPushButton *bannerDefault = new QPushButton(tr("Use layout"), mOverrideBanner);
    bannerLayout->addWidget(bannerDefault);
    outer->addWidget(mOverrideBanner);

    mBody = new QWidget(this);
    QVBoxLayout *body = new QVBoxLayout(mBody);
    body->setContentsMargins(6, 6, 6, 6);
    body->setSpacing(4);
    mBody->setObjectName(QStringLiteral("unisonBody"));
    mBody->setAttribute(Qt::WA_StyledBackground, true);
    mBody->setStyleSheet(QStringLiteral(
        "QWidget#unisonBody { background: #ffffff; border: 1px solid #c0c0c0; border-radius: 4px; }"));

    QHBoxLayout *titleRow = new QHBoxLayout;
    mTitleLabel = new QLabel(mBody);
    QFont titleFont = mTitleLabel->font();
    titleFont.setBold(true);
    mTitleLabel->setFont(titleFont);
    titleRow->addWidget(mTitleLabel, 1);
    QToolButton *hideButton = new QToolButton(mBody);
    hideButton->setText(tr("Hide"));
    hideButton->setAutoRaise(true);
    hideButton->setToolTip(tr("Collapse the unison panel."));
    titleRow->addWidget(hideButton);
    body->addLayout(titleRow);

    mHintLabel = new QLabel(tr("Mute the other strings and strike one open string at a time. "
                               "Each string of this key is tuned to the same target."), mBody);
    mHintLabel->setWordWrap(true);
    mHintLabel->setStyleSheet(QStringLiteral("color: #666666;"));
    body->addWidget(mHintLabel);

    mTargetLabel = new QLabel(mBody);
    body->addWidget(mTargetLabel);

    mStringGroup = new QButtonGroup(this);
    mStringGroup->setExclusive(true);
    for (int i = 0; i < unison::MaxStringsPerKey; ++i) {
        Row &row = mRows[i];
        row.line = new QWidget(mBody);
        QHBoxLayout *line = new QHBoxLayout(row.line);
        line->setContentsMargins(0, 0, 0, 0);
        row.select = new QRadioButton(row.line);
        row.pitch = new QLabel(row.line);
        row.cents = new QLabel(row.line);
        row.pitch->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
        row.cents->setAlignment(Qt::AlignRight | Qt::AlignVCenter);
#if QT_VERSION >= QT_VERSION_CHECK(5, 11, 0)
        row.pitch->setMinimumWidth(row.pitch->fontMetrics().horizontalAdvance(QStringLiteral("live 0000.00 Hz")));
        row.cents->setMinimumWidth(row.cents->fontMetrics().horizontalAdvance(QStringLiteral("+00.0 ct")));
#else
        row.pitch->setMinimumWidth(row.pitch->fontMetrics().width(QStringLiteral("live 0000.00 Hz")));
        row.cents->setMinimumWidth(row.cents->fontMetrics().width(QStringLiteral("+00.0 ct")));
#endif
        line->addWidget(row.select, 1);
        line->addWidget(row.pitch);
        line->addWidget(row.cents);
        mStringGroup->addButton(row.select, i);
        body->addWidget(row.line);
    }

    mLiveLabel = new QLabel(mBody);
    body->addWidget(mLiveLabel);

    QHBoxLayout *buttons = new QHBoxLayout;
    mCaptureButton = new QPushButton(tr("Capture"), mBody);
    mClearButton = new QPushButton(tr("Clear"), mBody);
    mClearAllButton = new QPushButton(tr("Clear all"), mBody);
    buttons->addWidget(mCaptureButton);
    buttons->addWidget(mClearButton);
    buttons->addWidget(mClearAllButton);
    body->addLayout(buttons);

    mCompareLabel = new QLabel(mBody);
    mCompareLabel->setWordWrap(true);
    mCompareLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);
    body->addWidget(mCompareLabel);

    QHBoxLayout *countRow = new QHBoxLayout;
    QLabel *countLabel = new QLabel(tr("Strings on this key"), mBody);
    mStringCount = new QSpinBox(mBody);
    mStringCount->setRange(1, unison::MaxStringsPerKey);
    mStringCount->setToolTip(tr("Override how many strings this key has. Default follows the piano's unison layout."));
    mDefaultButton = new QPushButton(tr("Default"), mBody);
    mDefaultButton->setToolTip(tr("Use the string count from the piano layout."));
    countRow->addWidget(countLabel);
    countRow->addWidget(mStringCount);
    countRow->addWidget(mDefaultButton);
    body->addLayout(countRow);

    outer->addWidget(mBody, 1);

    mBody->setWhatsThis(tr("Lists each string of the selected key. Capture them one at a time, "
                           "with the others muted, then tune them to the same pitch."));

    connect(mExpandButton, SIGNAL(clicked()), this, SLOT(onExpand()));
    connect(hideButton, SIGNAL(clicked()), this, SLOT(onCollapse()));
    connect(mCaptureButton, SIGNAL(clicked()), this, SLOT(onCapture()));
    connect(mClearButton, SIGNAL(clicked()), this, SLOT(onClear()));
    connect(mClearAllButton, SIGNAL(clicked()), this, SLOT(onClearAll()));
    connect(mStringCount, SIGNAL(valueChanged(int)), this, SLOT(onStringCountChanged(int)));
    connect(mDefaultButton, SIGNAL(clicked()), this, SLOT(onUseLayoutDefault()));
    connect(bannerDefault, SIGNAL(clicked()), this, SLOT(onUseLayoutDefault()));
    connect(mStringGroup, SIGNAL(buttonClicked(int)), this, SLOT(onActiveString(int)));

    unison::ReadingView empty;
    applyView(empty, QString(), 0, 0, true);
}

void UnisonPanel::applyView(const unison::ReadingView &view,
                            const QString &noteName,
                            double liveHz,
                            int activeString,
                            bool expanded)
{
    mView = view;
    mNoteName = noteName;
    mLiveHz = liveHz;
    mExpanded = expanded;
    if (mView.stringCount < 1) mView.stringCount = 1;
    if (activeString < 0) activeString = 0;
    if (activeString >= mView.stringCount) activeString = mView.stringCount - 1;
    mActiveString = activeString;
    render();
}

Piano *UnisonPanel::piano() const
{
    if (!PianoManager::getSingletonPtr()) return nullptr;
    return &PianoManager::getSingletonPtr()->getPiano();
}

void UnisonPanel::rebuildFromPiano()
{
    if (mPreview) return;
    Piano *p = piano();
    if (!p || mSelectedKey < 0 || mSelectedKey >= p->getKeyboard().getNumberOfKeys()) {
        unison::ReadingView empty;
        applyView(empty, QString(), mLiveHz, 0, mExpanded);
        return;
    }
    const Key &key = p->getKey(mSelectedKey);
    double captured[unison::MaxStringsPerKey];
    for (int i = 0; i < unison::MaxStringsPerKey; ++i) {
        captured[i] = key.getUnisonFrequency(i);
    }
    const int count = p->stringCountOf(mSelectedKey);
    const int layout = p->layoutStringCountOf(mSelectedKey);
    const unison::ReadingView view = unison::buildReadingView(
                count, layout, key.getComputedFrequency(), p->getConcertPitch(), captured);
    if (mActiveString >= count) mActiveString = count - 1;
    if (mActiveString < 0) mActiveString = 0;
    applyView(view,
              QString::fromStdString(p->getKeyboard().getNoteName(mSelectedKey)),
              mLiveHz,
              mActiveString,
              mExpanded);
}

void UnisonPanel::render()
{
    if (!mTitleLabel) return;

    QString title = tr("Unison");
    if (!mNoteName.isEmpty()) title += QString::fromUtf8(" · ") + mNoteName;
    if (mView.showPanel) {
        title += tr(" · %1 strings").arg(mView.stringCount);
    }
    if (mView.overridden) title += tr(" (override)");
    mTitleLabel->setText(title);

    if (mView.targetHz > 0) {
        mTargetLabel->setText(tr("Target %1")
                              .arg(QString::fromStdString(unison::formatHz(mView.targetHz))));
    } else {
        mTargetLabel->setText(tr("No computed target yet"));
    }

    for (int i = 0; i < unison::MaxStringsPerKey; ++i) {
        Row &row = mRows[i];
        const bool used = mView.showPanel && i < mView.stringCount;
        row.line->setVisible(used);
        if (!used) continue;

        {
            QSignalBlocker blocker(row.select);
            row.select->setText(tr("String %1").arg(i + 1));
            row.select->setChecked(i == mActiveString);
        }

        const unison::StringRow &data = mView.rows[i];
        const bool showLiveHere = (i == mActiveString && unison::isFinitePositive(mLiveHz) && !data.captured);
        if (data.captured) {
            row.pitch->setText(QString::fromStdString(unison::formatHz(data.hz)));
            row.pitch->setStyleSheet(QString());
        } else if (showLiveHere) {
            row.pitch->setText(tr("live %1").arg(QString::fromStdString(unison::formatHz(mLiveHz))));
            row.pitch->setStyleSheet(QStringLiteral("color: #555555;"));
        } else {
            row.pitch->setText(emdash());
            row.pitch->setStyleSheet(QString());
        }

        if (data.hasTargetCents) {
            row.cents->setText(QString::fromStdString(unison::formatCents(data.centsFromTarget)));
            row.cents->setStyleSheet(centsStyle(data.centsFromTarget));
        } else if (showLiveHere && mView.targetHz > 0) {
            const double cents = unison::centsBetween(mLiveHz, mView.targetHz);
            row.cents->setText(QString::fromStdString(unison::formatCents(cents)));
            row.cents->setStyleSheet(centsStyle(cents));
        } else {
            row.cents->setText(emdash());
            row.cents->setStyleSheet(QString());
        }
    }

    if (unison::isFinitePositive(mLiveHz)) {
        QString live = tr("Listening: %1").arg(QString::fromStdString(unison::formatHz(mLiveHz)));
        if (mView.targetHz > 0) {
            const double cents = unison::centsBetween(mLiveHz, mView.targetHz);
            live += QStringLiteral(" (") + QString::fromStdString(unison::formatCents(cents)) + QStringLiteral(")");
        }
        mLiveLabel->setText(live);
        mLiveLabel->setStyleSheet(mView.targetHz > 0
                                  ? centsStyle(unison::centsBetween(mLiveHz, mView.targetHz))
                                  : QString());
    } else {
        mLiveLabel->setText(tr("Listening: %1").arg(emdash()));
        mLiveLabel->setStyleSheet(QString());
    }

    mCaptureButton->setText(tr("Capture string %1").arg(mActiveString + 1));
    mCaptureButton->setEnabled(unison::isFinitePositive(mLiveHz));
    const bool activeCaptured = mActiveString >= 0
            && mActiveString < mView.stringCount
            && mView.rows[mActiveString].captured;
    mClearButton->setEnabled(activeCaptured);

    if (!mView.showPanel || mView.pairCount == 0) {
        mCompareLabel->setText(tr("Capture at least two strings to compare them."));
    } else {
        QStringList lines;
        for (int i = 0; i < mView.pairCount; ++i) {
            const unison::PairRow &pair = mView.pairs[i];
            lines << tr("String %1 vs %2: %3, %4")
                     .arg(pair.a + 1)
                     .arg(pair.b + 1)
                     .arg(QString::fromStdString(unison::formatCents(pair.cents)))
                     .arg(QString::fromStdString(unison::formatBeat(pair.beatHz)));
        }
        mCompareLabel->setText(lines.join(QStringLiteral("\n")));
    }

    {
        QSignalBlocker blocker(mStringCount);
        mStringCount->setValue(mView.stringCount);
    }
    mDefaultButton->setEnabled(mView.overridden);

    updateChrome();
}

void UnisonPanel::updateChrome()
{
    const bool showFull = mView.showPanel && mExpanded;
    const bool showButton = mView.showPanel && !mExpanded;
    const bool showBanner = mView.showAsSingleOverride && !mView.showPanel;
    mBody->setVisible(showFull);
    mExpandButton->setVisible(showButton);
    mOverrideBanner->setVisible(showBanner);
    setVisible(showFull || showButton || showBanner);

    int width = 0;
    if (showFull || showBanner) width = 360;
    else if (showButton) width = mExpandButton->sizeHint().width() + 16;
    if (width != mChromeWidth) {
        mChromeWidth = width;
        if (width > 0) setFixedWidth(width);
    }
}

void UnisonPanel::handleMessage(MessagePtr m)
{
    if (mPreview || !m) return;
    switch (m->getType()) {
    case Message::MSG_KEY_SELECTION_CHANGED: {
        auto message(std::static_pointer_cast<MessageKeySelectionChanged>(m));
        mSelectedKey = message->getKeyNumber();
        mActiveString = 0;
        mLiveHz = 0;
        Piano *p = piano();
        if (p && mSelectedKey >= 0 && mSelectedKey < p->getKeyboard().getNumberOfKeys()) {
            const int count = p->stringCountOf(mSelectedKey);
            const Key &key = p->getKey(mSelectedKey);
            for (int i = 0; i < count; ++i) {
                if (key.getUnisonFrequency(i) <= 0) {
                    mActiveString = i;
                    break;
                }
            }
        }
        rebuildFromPiano();
        break;
    }
    case Message::MSG_TUNING_DEVIATION: {
        auto message(std::static_pointer_cast<MessageTuningDeviation>(m));
        const FrequencyDetectionResult result = message->getResult();
        if (!result || result->hasError() || !(result->detectedFrequency > 0)) mLiveHz = 0;
        else mLiveHz = result->detectedFrequency;
        rebuildFromPiano();
        break;
    }
    case Message::MSG_KEY_DATA_CHANGED:
    case Message::MSG_PROJECT_FILE:
    case Message::MSG_CLEAR_RECORDING:
    case Message::MSG_CHANGE_TUNING_CURVE:
        rebuildFromPiano();
        break;
    default:
        break;
    }
}

void UnisonPanel::onExpand()
{
    mExpanded = true;
    updateChrome();
}

void UnisonPanel::onCollapse()
{
    mExpanded = false;
    updateChrome();
}

void UnisonPanel::onCapture()
{
    if (mPreview || !unison::isFinitePositive(mLiveHz)) return;
    Piano *p = piano();
    if (!p || mSelectedKey < 0 || mSelectedKey >= p->getKeyboard().getNumberOfKeys()) return;
    Key &key = p->getKey(mSelectedKey);
    key.setUnisonFrequency(mActiveString, mLiveHz);
    const int count = p->stringCountOf(mSelectedKey);
    for (int i = mActiveString + 1; i < count; ++i) {
        if (key.getUnisonFrequency(i) <= 0) {
            mActiveString = i;
            break;
        }
    }
    MessageHandler::send<MessageKeyDataChanged>(mSelectedKey, &key);
    rebuildFromPiano();
}

void UnisonPanel::onClear()
{
    if (mPreview) return;
    Piano *p = piano();
    if (!p || mSelectedKey < 0 || mSelectedKey >= p->getKeyboard().getNumberOfKeys()) return;
    Key &key = p->getKey(mSelectedKey);
    key.setUnisonFrequency(mActiveString, 0);
    MessageHandler::send<MessageKeyDataChanged>(mSelectedKey, &key);
    rebuildFromPiano();
}

void UnisonPanel::onClearAll()
{
    if (mPreview) return;
    Piano *p = piano();
    if (!p || mSelectedKey < 0 || mSelectedKey >= p->getKeyboard().getNumberOfKeys()) return;
    Key &key = p->getKey(mSelectedKey);
    key.clearUnisonFrequencies();
    mActiveString = 0;
    MessageHandler::send<MessageKeyDataChanged>(mSelectedKey, &key);
    rebuildFromPiano();
}

void UnisonPanel::onStringCountChanged(int count)
{
    if (mPreview) return;
    Piano *p = piano();
    if (!p || mSelectedKey < 0 || mSelectedKey >= p->getKeyboard().getNumberOfKeys()) return;
    const int layout = p->layoutStringCountOf(mSelectedKey);
    Key &key = p->getKey(mSelectedKey);
    key.setStringCountOverride(count == layout ? 0 : count);
    if (mActiveString >= count) mActiveString = count - 1;
    MessageHandler::send<MessageKeyDataChanged>(mSelectedKey, &key);
    rebuildFromPiano();
}

void UnisonPanel::onUseLayoutDefault()
{
    if (mPreview) return;
    Piano *p = piano();
    if (!p || mSelectedKey < 0 || mSelectedKey >= p->getKeyboard().getNumberOfKeys()) return;
    Key &key = p->getKey(mSelectedKey);
    key.setStringCountOverride(0);
    const int count = p->stringCountOf(mSelectedKey);
    if (mActiveString >= count) mActiveString = count - 1;
    MessageHandler::send<MessageKeyDataChanged>(mSelectedKey, &key);
    rebuildFromPiano();
}

void UnisonPanel::onActiveString(int id)
{
    if (id < 0 || id >= unison::MaxStringsPerKey) return;
    mActiveString = id;
    render();
}
