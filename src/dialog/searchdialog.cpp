/*
  This file is part of KOrganizer.

  SPDX-FileCopyrightText: 1998 Preston Brown <pbrown@kde.org>
  SPDX-FileCopyrightText: 2000, 2001 Cornelius Schumacher <schumacher@kde.org>
  SPDX-FileCopyrightText: 2003-2004 Reinhold Kainhofer <reinhold@kainhofer.com>

  SPDX-License-Identifier: GPL-2.0-or-later WITH LicenseRef-Qt-Commercial-exception-1.0
*/

#include "searchdialog.h"

#include "calendarview.h"
#include "koeventpopupmenu.h"
#include "korganizer_debug.h"
#include "ui_searchdialog_base.h"

#include <EventViews/ListView>
#include <PimCommon/PimUtil>

#include <KConfigGroup>
#include <KMessageBox>
#include <KSharedConfig>
#include <KWindowConfig>
#include <QWindow>
#include <kconfig_version.h>

#include <QDialogButtonBox>
#include <QPushButton>
using namespace Qt::Literals::StringLiterals;

namespace
{
constexpr auto mySearchDialogConfigGroupName = "SearchDialog"_L1;
}

SearchDialog::SearchDialog(CalendarView *calendarview)
    : QDialog(calendarview)
    , m_ui(new Ui::SearchDialog)
    , m_calendarview(calendarview)
{
    setWindowTitle(i18nc("@title:window", "Find in Calendars"));
    setModal(false);

    auto mainLayout = new QVBoxLayout(this);

    auto mainWidget = new QWidget(this);
    m_ui->setupUi(mainWidget);

    // Set nice initial start and end dates for the search
    const QDate currDate = QDate::currentDate();
    m_ui->startDate->setDate(currDate);
    m_ui->endDate->setDate(currDate.addYears(1));

    connect(m_ui->searchEdit, &QLineEdit::textChanged, this, &SearchDialog::searchPatternChanged);

    connect(m_ui->dateRangeCheckbox, &QCheckBox::toggled, this, &SearchDialog::dateRangeCheckboxToggled);
    dateRangeCheckboxToggled();

    // Results list view
    auto layout = new QVBoxLayout;
    layout->setContentsMargins({});
    m_listView = new EventViews::ListView(this);
    layout->addWidget(m_listView);
    m_ui->listViewFrame->setLayout(layout);

    auto buttonBox = new QDialogButtonBox(QDialogButtonBox::Close | QDialogButtonBox::Help, this);
    mainLayout->addWidget(mainWidget);
    m_user1Button = new QPushButton;
    buttonBox->addButton(m_user1Button, QDialogButtonBox::ActionRole);
    connect(buttonBox, &QDialogButtonBox::rejected, this, &SearchDialog::reject);
    connect(buttonBox, &QDialogButtonBox::helpRequested, this, &SearchDialog::slotHelpRequested);
    mainLayout->addWidget(buttonBox);
    m_user1Button->setDefault(true);
    KGuiItem::assign(m_user1Button, KGuiItem(i18nc("@action:button search in calendar", "&Search")));
    m_user1Button->setIcon(QIcon::fromTheme(QStringLiteral("search")));
    m_user1Button->setToolTip(i18nc("@info:tooltip", "Start the search"));
    m_user1Button->setWhatsThis(i18nc("@info:whatsthis", "Press this button to start the search."));

    connect(m_user1Button, &QPushButton::clicked, this, &SearchDialog::doSearch);

    // Propagate edit and delete event signals from event list view
    connect(m_listView, &EventViews::ListView::showIncidenceSignal, this, &SearchDialog::showIncidenceSignal);
    connect(m_listView, &EventViews::ListView::editIncidenceSignal, this, &SearchDialog::editIncidenceSignal);
    connect(m_listView, &EventViews::ListView::deleteIncidenceSignal, this, &SearchDialog::deleteIncidenceSignal);

    m_popupMenu = new KOEventPopupMenu(KOEventPopupMenu::MiniList, this);
    connect(m_listView, &EventViews::ListView::showIncidencePopupSignal, m_popupMenu, &KOEventPopupMenu::showIncidencePopup);

    connect(m_popupMenu, &KOEventPopupMenu::showIncidenceSignal, this, &SearchDialog::showIncidenceSignal);
    connect(m_popupMenu, &KOEventPopupMenu::editIncidenceSignal, this, &SearchDialog::editIncidenceSignal);
    connect(m_popupMenu, &KOEventPopupMenu::deleteIncidenceSignal, this, &SearchDialog::deleteIncidenceSignal);
    // TODO: add these
    //   connect(m_popupMenu, &KOEventPopupMenu::toggleAlarmSignal, this,
    //           &SearchDialog::toggleAlarmSignal);
    //   connect(m_popupMenu, &KOEventPopupMenu::toggleTodoCompletedSignal, this,
    //           &SearchDialog::toggleTodoCompletedSignal);

    const auto enabledCalendars = m_calendarview->enabledCalendars();
    for (const auto &calendar : enabledCalendars) {
        m_listView->addCalendar(calendar);
    }

    readConfig();
}

SearchDialog::~SearchDialog()
{
    writeConfig();
    delete m_popupMenu;
    delete m_ui;
}

void SearchDialog::showEvent(QShowEvent *event)
{
    Q_UNUSED(event)
    activateWindow();
    m_ui->searchEdit->setFocus();
}

void SearchDialog::searchPatternChanged(const QString &pattern)
{
    m_user1Button->setEnabled(!pattern.isEmpty());
}

void SearchDialog::dateRangeCheckboxToggled()
{
    m_ui->startDate->setEnabled(m_ui->dateRangeCheckbox->isChecked());
    m_ui->startDateLabel->setEnabled(m_ui->dateRangeCheckbox->isChecked());
    m_ui->endDate->setEnabled(m_ui->dateRangeCheckbox->isChecked());
    m_ui->endDateLabel->setEnabled(m_ui->dateRangeCheckbox->isChecked());
    m_ui->inclusiveCheck->setEnabled(m_ui->dateRangeCheckbox->isChecked());
    m_ui->includeUndatedTodos->setEnabled(m_ui->dateRangeCheckbox->isChecked());
}

void SearchDialog::doSearch()
{
    QRegularExpression re;
    re.setPatternOptions(QRegularExpression::CaseInsensitiveOption);
    QRegularExpression::WildcardConversionOptions options;
    options |= QRegularExpression::UnanchoredWildcardConversion;
    options |= QRegularExpression::NonPathWildcardConversion;
    const QString pattern = QRegularExpression::wildcardToRegularExpression(m_ui->searchEdit->text(), options);
    re.setPattern(pattern);
    if (!re.isValid()) {
        KMessageBox::error(this,
                           i18nc("@info",
                                 "Invalid search expression, cannot perform the search. "
                                 "Please enter a search expression using the wildcard characters "
                                 "'*' and '?' where needed."));
        return;
    }

    search(re);
    m_listView->showIncidences(m_matchedEvents, QDate());
    updateMatchesText();
    if (m_matchedEvents.isEmpty()) {
        m_ui->numItems->setText(QString());
        KMessageBox::information(this,
                                 i18nc("@info", "No items were found that match your search pattern."),
                                 i18nc("@title:window", "Search Results"),
                                 QStringLiteral("NoSearchResults"));
    }
}

void SearchDialog::popupMenu(const QPoint &point)
{
    m_listView->popupMenu(point);
}

void SearchDialog::updateMatchesText()
{
    if (m_matchedEvents.isEmpty()) {
        m_ui->numItems->setText(QString());
    } else {
        m_ui->numItems->setText(i18ncp("@label", "%1 match", "%1 matches", m_matchedEvents.count()));
    }
}

void SearchDialog::updateView()
{
    QRegularExpression re;
    re.setPatternOptions(QRegularExpression::CaseInsensitiveOption);
    re.setPattern(m_ui->searchEdit->text());
    m_listView->clear();
    if (re.isValid()) {
        search(re);
    } else {
        m_matchedEvents.clear();
    }
    m_listView->showIncidences(m_matchedEvents, QDate());
    updateMatchesText();
}

void SearchDialog::search(const QRegularExpression &regularExpression)
{
    const QDate startDt = m_ui->startDate->date();
    const QDate endDt = m_ui->endDate->date();

    KCalendarCore::Event::List events;
    KCalendarCore::Todo::List todos;
    KCalendarCore::Journal::List journals;
    const auto enabledCalendars = m_calendarview->enabledCalendars();
    for (const auto &calendar : enabledCalendars) {
        if (m_ui->dateRangeCheckbox->isChecked()) {
            if (m_ui->eventsCheck->isChecked()) {
                if (m_ui->unfiltered->isChecked()) {
                    events += calendar->rawEvents(startDt, endDt, QTimeZone::systemTimeZone(), m_ui->inclusiveCheck->isChecked());
                } else {
                    events += calendar->events(startDt, endDt, QTimeZone::systemTimeZone(), m_ui->inclusiveCheck->isChecked());
                }
            }
            if (m_ui->includeUndatedTodos->isChecked()) {
                KCalendarCore::Todo::List tmpTodos;
                if (m_ui->unfiltered->isChecked()) {
                    tmpTodos = calendar->rawTodos();
                } else {
                    tmpTodos = calendar->todos();
                }
                for (const KCalendarCore::Todo::Ptr &todo : std::as_const(tmpTodos)) {
                    Q_ASSERT(todo);
                    if ((!todo->hasStartDate() && !todo->hasDueDate()) // undated
                        || (todo->hasStartDate() && (todo->dtStart().toLocalTime().date() >= startDt)
                            && (todo->dtStart().toLocalTime().date() <= endDt)) // start dt in range
                        || (todo->hasDueDate() && (todo->dtDue().toLocalTime().date() >= startDt)
                            && (todo->dtDue().toLocalTime().date() <= endDt)) // due dt in range
                        || (todo->hasCompletedDate() && (todo->completed().toLocalTime().date() >= startDt)
                            && (todo->completed().toLocalTime().date() <= endDt))) { // completed dt in range
                        todos.append(todo);
                    }
                }
            } else {
                if (m_ui->unfiltered->isChecked()) {
                    todos += calendar->rawTodos(startDt, endDt, QTimeZone::systemTimeZone(), m_ui->inclusiveCheck->isChecked());
                } else {
                    todos += calendar->todos(startDt, endDt, QTimeZone::systemTimeZone(), m_ui->inclusiveCheck->isChecked());
                }
            }

            if (m_ui->journalsCheck->isChecked()) {
                for (auto dt = startDt; dt <= endDt; dt = dt.addDays(1)) {
                    if (m_ui->unfiltered->isChecked()) {
                        journals += calendar->rawJournalsForDate(dt);
                    } else {
                        journals += calendar->journals(dt);
                    }
                }
            }

        } else {
            if (m_ui->eventsCheck->isChecked()) {
                if (m_ui->unfiltered->isChecked()) {
                    events += calendar->rawEvents();
                } else {
                    events += calendar->events();
                }
            }
            if (m_ui->todosCheck->isChecked()) {
                if (m_ui->unfiltered->isChecked()) {
                    todos += calendar->rawTodos();
                } else {
                    todos += calendar->todos();
                }
            }
            if (m_ui->journalsCheck->isChecked()) {
                if (m_ui->unfiltered->isChecked()) {
                    journals += calendar->rawJournals();
                } else {
                    journals += calendar->journals();
                }
            }
        }
    }

    m_matchedEvents.clear();
    const KCalendarCore::Incidence::List incidences = Akonadi::ETMCalendar::mergeIncidenceList(events, todos, journals);
    for (const KCalendarCore::Incidence::Ptr &ev : incidences) {
        Q_ASSERT(ev);
        auto const collectionId = ev->customProperty("VOLATILE", "COLLECTION-ID").toLongLong();
        Akonadi::Item item;
        const auto enabledCalendars2 = m_calendarview->enabledCalendars();
        for (const auto &calendar : enabledCalendars2) {
            if (!collectionId) {
                item = calendar->item(ev);
                if (item.isValid()) {
                    break;
                }
            } else if (calendar->collection().id() == collectionId) {
                item = calendar->item(ev);
                break;
            }
        }
        if (!item.isValid()) {
            qCWarning(KORGANIZER_LOG) << "Failed to translate incidence " << ev->uid() << " to Akonadi Item";
            continue;
        }

        if (m_ui->summaryCheck->isChecked()) {
            if (regularExpression.match(ev->summary()).hasMatch()) {
                m_matchedEvents.append(std::move(item));
                continue;
            }
        }
        if (m_ui->descriptionCheck->isChecked()) {
            if (regularExpression.match(ev->description()).hasMatch()) {
                m_matchedEvents.append(std::move(item));
                continue;
            }
        }
        if (m_ui->categoryCheck->isChecked()) {
            if (regularExpression.match(ev->categoriesStr()).hasMatch()) {
                m_matchedEvents.append(std::move(item));
                continue;
            }
        }
        if (m_ui->locationCheck->isChecked()) {
            if (regularExpression.match(ev->location()).hasMatch()) {
                m_matchedEvents.append(std::move(item));
                continue;
            }
        }
        if (m_ui->attendeeCheck->isChecked()) {
            const KCalendarCore::Attendee::List lstAttendees = ev->attendees();
            if (std::ranges::any_of(lstAttendees, [regularExpression](const KCalendarCore::Attendee &attendee) {
                    return regularExpression.match(attendee.fullName()).hasMatch();
                })) {
                m_matchedEvents.append(std::move(item));
            }
        }
    }
}

void SearchDialog::readConfig()
{
    create(); // ensure a window is created
    windowHandle()->resize(QSize(775, 600));
    KConfigGroup const group(KSharedConfig::openStateConfig(), mySearchDialogConfigGroupName);
    KWindowConfig::restoreWindowSize(windowHandle(), group);
    resize(windowHandle()->size()); // workaround for QTBUG-40584

    m_listView->readSettings(group);

    KSharedConfig::Ptr config = KSharedConfig::openConfig();
    const KConfigGroup settings = config->group(QStringLiteral("Search"));
    m_ui->eventsCheck->setChecked(settings.readEntry("SearchForEvents", true));
    m_ui->journalsCheck->setChecked(settings.readEntry("SearchForJournals", false));
    m_ui->todosCheck->setChecked(settings.readEntry("SearchForTodos", true));

    m_ui->categoryCheck->setChecked(settings.readEntry("SearchInTags", false));
    m_ui->descriptionCheck->setChecked(settings.readEntry("SearchInDescriptions", false));
    m_ui->locationCheck->setChecked(settings.readEntry("SearchInLocations", false));
    m_ui->summaryCheck->setChecked(settings.readEntry("SearchInSummaries", true));
    m_ui->attendeeCheck->setChecked(settings.readEntry("SearchInAttendees", false));

    m_ui->dateRangeCheckbox->setChecked(settings.readEntry("DateRangeLimited", true));
    m_ui->startDate->setDate(settings.readEntry("DateRangeFrom", QDate::currentDate()));
    m_ui->endDate->setDate(settings.readEntry("DateRangeTo", m_ui->startDate->date().addYears(1)));
    m_ui->inclusiveCheck->setChecked(settings.readEntry("DateRangeExcludeEventsOutsideRange", false));
    m_ui->includeUndatedTodos->setChecked(settings.readEntry("DateRangeIncludeAllTodosInsideRange", true));
    m_ui->unfiltered->setChecked(settings.readEntry("DateRangeIncludeAllIncidencesMatchedByViewFilter", true));
}

void SearchDialog::writeConfig()
{
    KConfigGroup group(KSharedConfig::openStateConfig(), mySearchDialogConfigGroupName);
    KWindowConfig::saveWindowSize(windowHandle(), group);
    m_listView->writeSettings(group);
#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
    group.syncNow();
#else
    group.sync();
#endif

    KSharedConfig::Ptr config = KSharedConfig::openConfig();
    KConfigGroup settings = config->group(QStringLiteral("Search"));
    settings.writeEntry("SearchForEvents", m_ui->eventsCheck->isChecked());
    settings.writeEntry("SearchForJournals", m_ui->journalsCheck->isChecked());
    settings.writeEntry("SearchForTodos", m_ui->todosCheck->isChecked());

    settings.writeEntry("SearchInTags", m_ui->categoryCheck->isChecked());
    settings.writeEntry("SearchInDescriptions", m_ui->descriptionCheck->isChecked());
    settings.writeEntry("SearchInLocations", m_ui->locationCheck->isChecked());
    settings.writeEntry("SearchInSummaries", m_ui->summaryCheck->isChecked());
    settings.writeEntry("SearchInAttendees", m_ui->attendeeCheck->isChecked());

    settings.writeEntry("DateRangeLimited", m_ui->dateRangeCheckbox->isChecked());
    settings.writeEntry("DateRangeFrom", m_ui->startDate->date());
    settings.writeEntry("DateRangeTo", m_ui->endDate->date());
    settings.writeEntry("DateRangeExcludeEventsOutsideRange", m_ui->inclusiveCheck->isChecked());
    settings.writeEntry("DateRangeIncludeAllTodosInsideRange", m_ui->includeUndatedTodos->isChecked());
    settings.writeEntry("DateRangeIncludeAllIncidencesMatchedByViewFilter", m_ui->unfiltered->isChecked());

#if KCONFIG_VERSION >= QT_VERSION_CHECK(6, 33, 0)
    config->syncNow();
#else
    config->sync();
#endif
}

void SearchDialog::slotHelpRequested()
{
    PimCommon::Util::invokeHelp(QStringLiteral("korganizer/search-view.html"));
}

#include "moc_searchdialog.cpp"
