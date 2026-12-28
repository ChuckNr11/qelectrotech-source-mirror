// SPDX-License-Identifier: GPL-2.0-or-later
/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 2 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "PlcReportQueryWidget.h"

#include "../PlcReports.h"

#include <QComboBox>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QStyle>
#include <QVBoxLayout>

PlcReportQueryWidget::PlcReportQueryWidget(const QString &report_id, QWidget *parent) :
	QWidget(parent)
{
	auto *layout = new QVBoxLayout(this);

	auto *report_row = new QHBoxLayout();
	m_report_label = new QLabel(tr("List:"), this);
	report_row->addWidget(m_report_label);
	m_report_combo = new QComboBox(this);
	m_report_combo->setObjectName(QStringLiteral("plc_report_kind"));
	for (const PlcReports::Definition &definition : PlcReports::all())
		m_report_combo->addItem(definition.title, definition.id);
	report_row->addWidget(m_report_combo, 1);
	layout->addLayout(report_row);

	auto *lists = new QHBoxLayout();
	auto *left = new QVBoxLayout();
	left->addWidget(new QLabel(tr("Available information"), this));
	m_available_list = new QListWidget(this);
	m_available_list->setObjectName(QStringLiteral("plc_report_available"));
	left->addWidget(m_available_list);

	auto *buttons = new QVBoxLayout();
	buttons->addStretch();
	const auto make_button = [this](QStyle::StandardPixmap icon, const QString &tip) {
		auto *button = new QPushButton(this);
		button->setIcon(style()->standardIcon(icon));
		button->setToolTip(tip);
		return button;
	};
	auto *add_button = make_button(QStyle::SP_ArrowRight, tr("Add selection"));
	auto *remove_button = make_button(QStyle::SP_ArrowLeft, tr("Delete selection"));
	auto *up_button = make_button(QStyle::SP_ArrowUp, tr("move up the selection"));
	auto *down_button = make_button(QStyle::SP_ArrowDown, tr("move down the selection"));
	buttons->addWidget(add_button);
	buttons->addWidget(remove_button);
	buttons->addWidget(up_button);
	buttons->addWidget(down_button);
	buttons->addStretch();

	auto *right = new QVBoxLayout();
	right->addWidget(new QLabel(tr("Information to display"), this));
	m_choosen_list = new QListWidget(this);
	m_choosen_list->setObjectName(QStringLiteral("plc_report_chosen"));
	right->addWidget(m_choosen_list);

	lists->addLayout(left);
	lists->addLayout(buttons);
	lists->addLayout(right);
	layout->addLayout(lists);

	auto *profile_row = new QHBoxLayout();
	profile_row->addWidget(new QLabel(tr("Column set:"), this));
	m_profile_combo = new QComboBox(this);
	m_profile_combo->setObjectName(QStringLiteral("plc_report_profile"));
	profile_row->addWidget(m_profile_combo, 1);
	auto *load_button = new QPushButton(tr("Load"), this);
	auto *save_button = new QPushButton(tr("Save..."), this);
	auto *delete_button = new QPushButton(tr("Delete"), this);
	profile_row->addWidget(load_button);
	profile_row->addWidget(save_button);
	profile_row->addWidget(delete_button);
	layout->addLayout(profile_row);

	m_query_line = new QLineEdit(this);
	m_query_line->setObjectName(QStringLiteral("plc_report_query"));
	m_query_line->setReadOnly(true);
	layout->addWidget(m_query_line);

	setMinimumSize(QSize(560, 420));

	connect(m_report_combo, qOverload<int>(&QComboBox::currentIndexChanged),
			this, &PlcReportQueryWidget::onReportIndexChanged);
	connect(add_button, &QPushButton::clicked, this, &PlcReportQueryWidget::addField);
	connect(remove_button, &QPushButton::clicked, this, &PlcReportQueryWidget::removeField);
	connect(up_button, &QPushButton::clicked, this, &PlcReportQueryWidget::moveFieldUp);
	connect(down_button, &QPushButton::clicked, this, &PlcReportQueryWidget::moveFieldDown);
	connect(load_button, &QPushButton::clicked, this, &PlcReportQueryWidget::loadProfile);
	connect(save_button, &QPushButton::clicked, this, &PlcReportQueryWidget::saveProfile);
	connect(delete_button, &QPushButton::clicked, this, &PlcReportQueryWidget::deleteProfile);
	connect(m_available_list, &QListWidget::itemDoubleClicked,
			this, &PlcReportQueryWidget::onAvailableItemDoubleClicked);
	connect(m_choosen_list, &QListWidget::itemDoubleClicked,
			this, &PlcReportQueryWidget::onChosenItemDoubleClicked);

	setReport(report_id);
}

PlcReportQueryWidget::~PlcReportQueryWidget() = default;

QString PlcReportQueryWidget::modelIdentifier() const
{
	return PlcReports::modelIdentifier(m_report_id);
}

void PlcReportQueryWidget::setReportSelectorVisible(bool visible)
{
	if (m_report_label)
		m_report_label->setVisible(visible);
	m_report_combo->setVisible(visible);
}

void PlcReportQueryWidget::setReport(const QString &report_id)
{
	const QString id = PlcReports::hasReport(report_id)
			? report_id : QStringLiteral("io");
	const int index = m_report_combo->findData(id);
	if (index >= 0) {
		const QSignalBlocker blocker(m_report_combo);
		m_report_combo->setCurrentIndex(index);
	}
	m_report_id = id;
	populateReport();
	emit reportChanged(m_report_id);
}

void PlcReportQueryWidget::populateReport()
{
	resetLists();
	m_items_list.clear();
	const PlcReports::Definition definition = PlcReports::report(m_report_id);
	for (const PlcReports::Column &column : definition.columns) {
		auto *item = new QListWidgetItem(column.title, m_available_list);
		item->setData(Qt::UserRole, column.key);
		m_items_list << item;
	}
	setFields(PlcReports::defaultColumns(m_report_id));
	refreshProfiles();
	updateQueryLine();
}

void PlcReportQueryWidget::refreshProfiles()
{
	const QSignalBlocker blocker(m_profile_combo);
	m_profile_combo->clear();
	m_profile_combo->addItems(PlcReports::profileNames(m_report_id));
}

QVector<TableVariables::Variable> PlcReportQueryWidget::titleVariables() const
{
	QVector<TableVariables::Variable> variables;
	for (const PlcReports::Column &column : PlcReports::report(m_report_id).columns)
		variables << TableVariables::Variable{column.title, column.key};
	return variables;
}

QString PlcReportQueryWidget::queryStr() const
{
	return PlcReports::sql(m_report_id, selectedKeys());
}

QString PlcReportQueryWidget::queryStr(const QStringList &columns) const
{
	return PlcReports::sql(m_report_id, columns);
}

QStringList PlcReportQueryWidget::selectedKeys() const
{
	QStringList keys;
	for (int row = 0 ; auto *item = m_choosen_list->item(row) ; ++row)
		keys << item->data(Qt::UserRole).toString();
	return keys;
}

QStringList PlcReportQueryWidget::availableKeys() const
{
	QStringList keys;
	for (const QListWidgetItem *item : m_items_list)
		keys << item->data(Qt::UserRole).toString();
	return keys;
}

void PlcReportQueryWidget::resetLists()
{
	while (auto *item = m_choosen_list->takeItem(0))
		delete item;
	while (auto *item = m_available_list->takeItem(0))
		delete item;
	m_items_list.clear();
}

bool PlcReportQueryWidget::setFields(const QStringList &fields)
{
	while (auto *item = m_choosen_list->takeItem(0))
		m_available_list->addItem(item);
	QList<QListWidgetItem *> ordered;
	const QStringList available = PlcReports::availableKeys(m_report_id);
	for (const QString &key : fields) {
		if (!available.contains(key))
			continue;
		for (int row = 0 ; row < m_available_list->count() ; ++row) {
			QListWidgetItem *item = m_available_list->item(row);
			if (item->data(Qt::UserRole).toString() == key) {
				m_available_list->takeItem(row);
				ordered << item;
				break;
			}
		}
	}
	for (QListWidgetItem *item : ordered)
		m_choosen_list->addItem(item);
	updateQueryLine();
	return !ordered.isEmpty();
}

void PlcReportQueryWidget::setQuery(const QString &query)
{
	if (!query.startsWith(QStringLiteral("SELECT"), Qt::CaseInsensitive))
		return;
	QString source;
	for (const PlcReports::Definition &definition : PlcReports::all()) {
		if (query.contains(QStringLiteral("FROM ") + definition.source, Qt::CaseInsensitive)) {
			m_report_id = definition.id;
			source = definition.source;
			break;
		}
	}
	if (source.isEmpty())
		return;
	const int from = query.indexOf(QStringLiteral("FROM"), 0, Qt::CaseInsensitive);
	QString select = query.mid(7, from - 7).trimmed();
	QStringList fields = select.split(QLatin1Char(','));
	for (QString &field : fields)
		field = field.trimmed();
	const int index = m_report_combo->findData(m_report_id);
	if (index >= 0) {
		const QSignalBlocker blocker(m_report_combo);
		m_report_combo->setCurrentIndex(index);
	}
	populateReport();
	setFields(fields);
}

void PlcReportQueryWidget::onReportIndexChanged(int index)
{
	const QString id = m_report_combo->itemData(index).toString();
	if (id.isEmpty() || id == m_report_id)
		return;
	m_report_id = id;
	populateReport();
	emit reportChanged(m_report_id);
}

void PlcReportQueryWidget::updateQueryLine()
{
	m_query_line->setText(queryStr());
}

void PlcReportQueryWidget::onAvailableItemDoubleClicked(QListWidgetItem *)
{
	addField();
}

void PlcReportQueryWidget::onChosenItemDoubleClicked(QListWidgetItem *)
{
	removeField();
}

void PlcReportQueryWidget::addField()
{
	if (auto *item = m_available_list->takeItem(m_available_list->currentRow()))
		m_choosen_list->addItem(item);
	updateQueryLine();
}

void PlcReportQueryWidget::removeField()
{
	if (auto *item = m_choosen_list->takeItem(m_choosen_list->currentRow()))
		m_available_list->addItem(item);
	updateQueryLine();
}

void PlcReportQueryWidget::moveFieldUp()
{
	const int row = m_choosen_list->currentRow();
	if (row <= 0)
		return;
	QListWidgetItem *item = m_choosen_list->takeItem(row);
	m_choosen_list->insertItem(row - 1, item);
	m_choosen_list->setCurrentItem(item);
	updateQueryLine();
}

void PlcReportQueryWidget::moveFieldDown()
{
	const int row = m_choosen_list->currentRow();
	if (row < 0 || row >= m_choosen_list->count() - 1)
		return;
	QListWidgetItem *item = m_choosen_list->takeItem(row);
	m_choosen_list->insertItem(row + 1, item);
	m_choosen_list->setCurrentItem(item);
	updateQueryLine();
}

void PlcReportQueryWidget::saveProfile()
{
	bool ok = false;
	const QString name = QInputDialog::getText(this, tr("Save column set"),
			tr("Name:"), QLineEdit::Normal,
			m_profile_combo->currentText(), &ok).trimmed();
	if (!ok || name.isEmpty())
		return;
	QString error;
	if (!PlcReports::saveProfile(m_report_id, name, selectedKeys(), &error)) {
		QMessageBox::warning(this, tr("Save column set"), error);
		return;
	}
	refreshProfiles();
	const int index = m_profile_combo->findText(name);
	if (index >= 0)
		m_profile_combo->setCurrentIndex(index);
}

void PlcReportQueryWidget::loadProfile()
{
	const QString name = m_profile_combo->currentText();
	if (name.isEmpty())
		return;
	QStringList columns;
	QString error;
	if (!PlcReports::loadProfile(m_report_id, name, &columns, &error)) {
		QMessageBox::warning(this, tr("Load column set"), error);
		return;
	}
	setFields(columns);
}

void PlcReportQueryWidget::deleteProfile()
{
	const QString name = m_profile_combo->currentText();
	if (name.isEmpty())
		return;
	QString error;
	if (!PlcReports::removeProfile(m_report_id, name, &error)) {
		QMessageBox::warning(this, tr("Delete column set"), error);
		return;
	}
	refreshProfiles();
}
