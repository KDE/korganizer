/*
  This file is part of KOrganizer.

  SPDX-FileCopyrightText: 2003 Jonathan Singer <jsinger@leeta.net>
  SPDX-FileCopyrightText: 2007 Loïc Corbasson <loic.corbasson@gmail.com>

  SPDX-License-Identifier: GPL-2.0-or-later
*/

#include "configdialog.h"

#include <KConfig>
#include <KLocalizedString>
#include <QLocale>
#include <kconfig_version.h>

#include <KConfigGroup>
#include <QCheckBox>
#include <QDialogButtonBox>
#include <QFrame>
#include <QPushButton>
#include <QVBoxLayout>

ConfigDialog::ConfigDialog(QWidget *parent)
    : QDialog(parent)
{
    QFrame *topFrame = new QFrame(this);

    setWindowTitle(i18nc("@title:window", "Configure Holidays"));
    QVBoxLayout *mainLayout = new QVBoxLayout(this);
    QDialogButtonBox *buttonBox = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
    mainLayout->addWidget(topFrame);
    QPushButton *okButton = buttonBox->button(QDialogButtonBox::Ok);
    okButton->setShortcut(Qt::CTRL | Qt::Key_Return);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &ConfigDialog::reject);
    mainLayout->addWidget(buttonBox);
    okButton->setDefault(true);
    setModal(true);
    QVBoxLayout *topLayout = new QVBoxLayout(topFrame);
    topLayout->setContentsMargins(0, 0, 0, 0);

    mIsraelBox = new QCheckBox(topFrame);
    mIsraelBox->setText(i18nc("@option:check", "Use Israeli holidays"));
    mIsraelBox->setToolTip(i18nc("@info:tooltip", "Include Israeli holidays"));
    mIsraelBox->setWhatsThis(i18nc("@info:whatsthis", "Select this option to show Israeli holidays; including national, non-religious holidays."));
    topLayout->addWidget(mIsraelBox);

    mParshaBox = new QCheckBox(topFrame);
    mParshaBox->setText(i18nc("@option:check", "Show weekly parsha"));
    mParshaBox->setToolTip(i18nc("@info:tooltip", "Include weekly parsha days"));
    mParshaBox->setWhatsThis(i18nc("@info:whatsthis", "Select this option to show weekly parsha days."));
    topLayout->addWidget(mParshaBox);

    mOmerBox = new QCheckBox(topFrame);
    mOmerBox->setText(i18nc("@option:check", "Show day of Omer"));
    mOmerBox->setToolTip(i18nc("@info:tooltip", "Include days of the Omer"));
    mOmerBox->setWhatsThis(i18nc("@info:whatsthis", "Select this option to show days of the Omer period."));
    topLayout->addWidget(mOmerBox);

    mCholBox = new QCheckBox(topFrame);
    mCholBox->setText(i18nc("@option:check", "Show Chol HaMoed"));
    mCholBox->setToolTip(i18nc("@info:tooltip", "Include days of the Chol HaMoed"));
    mCholBox->setWhatsThis(i18nc("@info:whatsthis", "Select this option to show days of the Chol HaMoed."));
    topLayout->addWidget(mCholBox);
    topLayout->addStretch(1);
    connect(okButton, &QPushButton::clicked, this, &ConfigDialog::slotOk);
    load();
}

ConfigDialog::~ConfigDialog()
{
}

void ConfigDialog::load()
{
    KConfig config(QStringLiteral("korganizerrc"));

    const KConfigGroup group(&config, QStringLiteral("Hebrew Calendar Plugin"));
    mIsraelBox->setChecked(group.readEntry("UseIsraelSettings", QLocale::territoryToString(QLocale().territory()) == QLatin1StringView(".il")));
    mParshaBox->setChecked(group.readEntry("ShowParsha", true));
    mCholBox->setChecked(group.readEntry("ShowChol_HaMoed", true));
    mOmerBox->setChecked(group.readEntry("ShowOmer", true));
}

void ConfigDialog::save()
{
    KConfig config(QStringLiteral("korganizerrc"));
    KConfigGroup group(&config, QStringLiteral("Hebrew Calendar Plugin"));
    group.writeEntry("UseIsraelSettings", mIsraelBox->isChecked());
    group.writeEntry("ShowParsha", mParshaBox->isChecked());
    group.writeEntry("ShowChol_HaMoed", mCholBox->isChecked());
    group.writeEntry("ShowOmer", mOmerBox->isChecked());
#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
    group.syncNow();
#else
    group.sync();
#endif
}

void ConfigDialog::slotOk()
{
    save();
    accept();
}

#include "moc_configdialog.cpp"
