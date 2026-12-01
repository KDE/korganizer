/*
  This file is part of KOrganizer.

  SPDX-FileCopyrightText: 2000-2003 Cornelius Schumacher <schumacher@kde.org>
  SPDX-FileCopyrightText: 2003-2004 Reinhold Kainhofer <reinhold@kainhofer.com>

  SPDX-License-Identifier: GPL-2.0-or-later WITH LicenseRef-Qt-Commercial-exception-1.0
*/

// clang-format off
#include "config-korganizer.h"
#include "koprefsdialogmain.h"
// clang-format on

#include "koprefs.h"
#include <KPluginFactory>
#include <QFormLayout>
#include <QGroupBox>
#include <QTabWidget>
#include <QVBoxLayout>

#include <CalendarSupport/KCalPrefs>

#include <Akonadi/ManageAccountWidget>
#include <IncidenceEditor/IncidenceEditorSettings>
#include <akonadi/calendarsettings.h>

#include <KComboBox>
#include <KLocalizedString>
#include <QCheckBox>
#include <QLabel>

#if HAVE_ACTIVITY_SUPPORT
#include "activities/accountactivities.h"
#include "activities/activitiesmanager.h"
#endif

K_PLUGIN_CLASS_WITH_JSON(KOPrefsDialogMain, "korganizer_configmain.json")

KOPrefsDialogMain::KOPrefsDialogMain(QObject *parent, const KPluginMetaData &data)
    : Korganizer::KPrefsModule(KOPrefs::instance(), parent, data)
{
    auto topTopLayout = new QVBoxLayout(widget());
    topTopLayout->setContentsMargins({});
    auto tabWidget = new QTabWidget(widget());
    tabWidget->setDocumentMode(true);
    topTopLayout->addWidget(tabWidget);

    // Personal Settings
    auto personalFrame = new QWidget(widget());
    auto personalLayout = new QVBoxLayout(personalFrame);
    tabWidget->addTab(personalFrame, QIcon::fromTheme(QStringLiteral("preferences-desktop-personal")), i18nc("@title:tab personal settings", "Personal"));

    Korganizer::KPrefsWidBool *emailControlCenter = addWidBool(CalendarSupport::KCalPrefs::instance()->emailControlCenterItem(), personalFrame);
    connect(emailControlCenter->checkBox(), &QAbstractButton::toggled, this, &KOPrefsDialogMain::toggleEmailSettings);
    personalLayout->addWidget(emailControlCenter->checkBox());

    mUserEmailSettings = new QGroupBox(i18nc("@title:group email settings", "Email Settings"), personalFrame);

    personalLayout->addWidget(mUserEmailSettings);
    auto emailSettingsLayout = new QFormLayout(mUserEmailSettings);
    Korganizer::KPrefsWidString *s = addWidString(CalendarSupport::KCalPrefs::instance()->userNameItem(), mUserEmailSettings);
    emailSettingsLayout->addRow(s->label(), s->lineEdit());

    s = addWidString(CalendarSupport::KCalPrefs::instance()->userEmailItem(), mUserEmailSettings);
    emailSettingsLayout->addRow(s->label(), s->lineEdit());

    const Korganizer::KPrefsWidRadios *defaultEmailAttachMethod =
        addWidRadios(IncidenceEditorNG::IncidenceEditorSettings::self()->defaultEmailAttachMethodItem(), personalFrame);
    personalLayout->addWidget(defaultEmailAttachMethod->groupBox());

    auto defaultsGroup = new QGroupBox(i18nc("@title:group", "Default Access Classification"), personalFrame);
    auto defaultsLayout = new QFormLayout(defaultsGroup);
    Korganizer::KPrefsWidCombo *eventDefaultSecrecy = addWidCombo(CalendarSupport::KCalPrefs::instance()->eventSecrecyPolicyItem(), defaultsGroup);
    defaultsLayout->addRow(eventDefaultSecrecy->label(), eventDefaultSecrecy->comboBox());
    Korganizer::KPrefsWidCombo *todoDefaultSecrecy = addWidCombo(CalendarSupport::KCalPrefs::instance()->todoSecrecyPolicyItem(), defaultsGroup);
    defaultsLayout->addRow(todoDefaultSecrecy->label(), todoDefaultSecrecy->comboBox());
    Korganizer::KPrefsWidCombo *journalDefaultSecrecy = addWidCombo(CalendarSupport::KCalPrefs::instance()->journalSecrecyPolicyItem(), defaultsGroup);
    defaultsLayout->addRow(journalDefaultSecrecy->label(), journalDefaultSecrecy->comboBox());
    personalLayout->addWidget(defaultsGroup);

    auto remindersGroup = new QGroupBox(i18nc("@title:group", "Reminders"), personalFrame);
    auto remindersLayout = new QFormLayout(remindersGroup);
    Korganizer::KPrefsWidBool *onlyMyReminders = addWidBool(Akonadi::CalendarSettings::self()->onlyShowRemindersForMyEventsItem(), remindersGroup);
    remindersLayout->addWidget(onlyMyReminders->checkBox());
    personalLayout->addWidget(remindersGroup);

    personalLayout->addStretch(1);

    // Save Settings
    auto saveFrame = new QFrame(widget());
    tabWidget->addTab(saveFrame, QIcon::fromTheme(QStringLiteral("document-save")), i18nc("@title:tab", "Save"));
    auto saveLayout = new QVBoxLayout(saveFrame);

    Korganizer::KPrefsWidBool *confirmItem = addWidBool(KOPrefs::instance()->confirmItem(), saveFrame);
    saveLayout->addWidget(confirmItem->checkBox());
    const Korganizer::KPrefsWidRadios *destinationItem = addWidRadios(KOPrefs::instance()->destinationItem(), saveFrame);

    saveLayout->addWidget(destinationItem->groupBox());
    saveLayout->addStretch(1);

    // Calendar Account
    auto calendarFrame = new QFrame(widget());
    tabWidget->addTab(calendarFrame, QIcon::fromTheme(QStringLiteral("office-calendar")), i18nc("@title:tab calendar account settings", "Calendars"));
    auto calendarFrameLayout = new QHBoxLayout;
    calendarFrame->setLayout(calendarFrameLayout);
    auto manageAccountWidget = new Akonadi::ManageAccountWidget(widget());
    manageAccountWidget->setDescriptionLabelText(i18nc("@title", "Calendar Accounts"));
    calendarFrameLayout->addWidget(manageAccountWidget);

    manageAccountWidget->setMimeTypeFilter(QStringList() << QStringLiteral("text/calendar"));
    // show only resources, no agents
    manageAccountWidget->setCapabilityFilter(QStringList() << QStringLiteral("Resource"));

#if HAVE_ACTIVITY_SUPPORT
    auto activitiesFrame = new QFrame(widget());
    tabWidget->addTab(activitiesFrame, QIcon::fromTheme(QStringLiteral("activities")), i18nc("@title:tab activities settings", "Activities"));
    auto activitiesLayout = new QVBoxLayout(activitiesFrame);

    Korganizer::KPrefsWidBool *activitiesItem = addWidBool(KOPrefs::instance()->enabledActivitiesItem(), activitiesFrame);
    activitiesLayout->addWidget(activitiesItem->checkBox());

    activitiesLayout->addStretch(1);
    manageAccountWidget->setEnablePlasmaActivities(KOPrefs::instance()->enabledActivities());
    manageAccountWidget->setAccountActivitiesAbstract(ActivitiesManager::self()->accountActivities());
    connect(activitiesItem->checkBox(), &QCheckBox::toggled, manageAccountWidget, &Akonadi::ManageAccountWidget::setEnablePlasmaActivities);
#endif
    load();
}

void KOPrefsDialogMain::usrWriteConfig()
{
    Korganizer::KPrefsModule::usrWriteConfig();
    IncidenceEditorNG::IncidenceEditorSettings::self()->save();
    CalendarSupport::KCalPrefs::instance()->save();
    setNeedsSave(false);
}

void KOPrefsDialogMain::toggleEmailSettings(bool on)
{
    mUserEmailSettings->setEnabled(!on);
    /*  if (on) {
        KEMailSettings settings;
        mNameEdit->setText( settings.getSetting(KEMailSettings::RealName) );
        mEmailEdit->setText( settings.getSetting(KEMailSettings::EmailAddress) );
      } else {
        mNameEdit->setText( CalendarSupport::KCalPrefs::instance()->mName );
        mEmailEdit->setText( CalendarSupport::KCalPrefs::instance()->mEmail );
      }*/
}

#include "koprefsdialogmain.moc"

#include "moc_koprefsdialogmain.cpp"
