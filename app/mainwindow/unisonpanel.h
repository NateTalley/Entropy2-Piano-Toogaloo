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

#ifndef UNISONPANEL_H
#define UNISONPANEL_H

#include <QWidget>
#include <QString>

#include "core/messages/messagelistener.h"
#include "core/piano/unison.h"

class QButtonGroup;
class QLabel;
class QPushButton;
class QRadioButton;
class QSpinBox;
class QToolButton;

///////////////////////////////////////////////////////////////////////////////
/// \brief Pop-out list of the strings that belong to the selected key.
///
/// Shown in tuning mode for keys with two or three strings. The user mutes
/// the other strings, strikes one, and captures it. Every string is compared
/// with the key's single computed target and with the other captured strings.
/// Separating strings that sound together is not attempted.
///////////////////////////////////////////////////////////////////////////////

class UnisonPanel : public QWidget, public MessageListener
{
    Q_OBJECT
public:
    explicit UnisonPanel(QWidget *parent = nullptr);

    /// Fill the panel from a prepared view. Used by the live piano and by
    /// the headless screenshot path.
    void applyView(const unison::ReadingView &view,
                   const QString &noteName,
                   double liveHz,
                   int activeString,
                   bool expanded);

    /// When set, incoming messages do not replace a view applied for a screenshot.
    void setPreviewMode(bool preview) { mPreview = preview; }

    bool isPanelShown() const { return isVisible(); }

protected:
    void handleMessage(MessagePtr m) override;

private slots:
    void onExpand();
    void onCollapse();
    void onCapture();
    void onClear();
    void onClearAll();
    void onStringCountChanged(int count);
    void onUseLayoutDefault();
    void onActiveString(int id);

private:
    void rebuildFromPiano();
    void render();
    void updateChrome();
    class Piano *piano() const;

    bool mPreview = false;
    bool mExpanded = true;
    int mSelectedKey = -1;
    int mActiveString = 0;
    double mLiveHz = 0;
    int mChromeWidth = -1;
    unison::ReadingView mView;
    QString mNoteName;

    QToolButton *mExpandButton = nullptr;
    QWidget *mBody = nullptr;
    QWidget *mOverrideBanner = nullptr;
    QLabel *mTitleLabel = nullptr;
    QLabel *mHintLabel = nullptr;
    QLabel *mTargetLabel = nullptr;
    QLabel *mLiveLabel = nullptr;
    QLabel *mCompareLabel = nullptr;
    QPushButton *mCaptureButton = nullptr;
    QPushButton *mClearButton = nullptr;
    QPushButton *mClearAllButton = nullptr;
    QSpinBox *mStringCount = nullptr;
    QPushButton *mDefaultButton = nullptr;
    QButtonGroup *mStringGroup = nullptr;

    struct Row {
        QWidget *line = nullptr;
        QRadioButton *select = nullptr;
        QLabel *pitch = nullptr;
        QLabel *cents = nullptr;
    };
    Row mRows[unison::MaxStringsPerKey];
};

#endif // UNISONPANEL_H
