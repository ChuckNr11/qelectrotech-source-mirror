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
#include "PlcReportsDialog.h"

#include "PlcReportQueryWidget.h"
#include "../PlcExports.h"
#include "../PlcModel.h"
#include "qetmessagebox.h"
#include "qetproject.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDir>
#include <QFileDialog>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

PlcReportsDialog::PlcReportsDialog(QETProject *project, QWidget *parent) :
	QDialog(parent),
	m_project(project)
{
	setObjectName(QStringLiteral("plc_reports_dialog"));
	setWindowTitle(tr("PLC reports"));
	resize(1100, 680);

	auto *layout = new QVBoxLayout(this);
	auto *choices = new QHBoxLayout();
	choices->addWidget(new QLabel(tr("List:"), this));
	m_report_combo = new QComboBox(this);
	m_report_combo->setObjectName(QStringLiteral("plc_reports_kind"));
	for (const PlcReports::Definition &definition : PlcReports::all())
		m_report_combo->addItem(definition.title, definition.id);
	choices->addWidget(m_report_combo, 1);
	choices->addWidget(new QLabel(tr("Station:"), this));
	m_station_combo = new QComboBox(this);
	m_station_combo->setObjectName(QStringLiteral("plc_reports_station"));
	m_station_combo->addItem(tr("Whole project"), QString());
	if (project) {
		for (const PlcStation &station : project->plcManager().stations)
			m_station_combo->addItem(station.name.isEmpty() ? station.plant
															: station.name,
									 station.uuid.toString());
	}
	choices->addWidget(m_station_combo, 1);
	layout->addLayout(choices);

	m_status = new QLabel(this);
	m_status->setObjectName(QStringLiteral("plc_reports_status"));
	layout->addWidget(m_status);

	m_table_widget = new QTableWidget(this);
	m_table_widget->setObjectName(QStringLiteral("plc_reports_table"));
	m_table_widget->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table_widget->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_table_widget->setAlternatingRowColors(true);
	m_table_widget->verticalHeader()->setVisible(false);
	m_table_widget->horizontalHeader()->setStretchLastSection(true);
	layout->addWidget(m_table_widget, 1);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	auto *refresh_button = buttons->addButton(tr("Refresh"), QDialogButtonBox::ActionRole);
	auto *columns_button = buttons->addButton(tr("Columns..."), QDialogButtonBox::ActionRole);
	m_csv_button = buttons->addButton(tr("Export to CSV..."), QDialogButtonBox::ActionRole);
	m_xlsx_button = buttons->addButton(tr("Export to XLSX..."), QDialogButtonBox::ActionRole);
	m_pdf_button = buttons->addButton(tr("Export to PDF..."), QDialogButtonBox::ActionRole);
	m_mapping_button = buttons->addButton(tr("Export mapping..."), QDialogButtonBox::ActionRole);
	m_csv_button->setObjectName(QStringLiteral("plc_reports_csv"));
	m_xlsx_button->setObjectName(QStringLiteral("plc_reports_xlsx"));
	m_pdf_button->setObjectName(QStringLiteral("plc_reports_pdf"));
	m_mapping_button->setObjectName(QStringLiteral("plc_reports_mapping"));
	layout->addWidget(buttons);

	connect(refresh_button, &QPushButton::clicked, this, [this]() { refresh(); });
	connect(columns_button, &QPushButton::clicked, this, [this]() { chooseColumns(); });
	connect(m_csv_button, &QPushButton::clicked, this, [this]() { exportCsv(); });
	connect(m_xlsx_button, &QPushButton::clicked, this, [this]() { exportXlsx(); });
	connect(m_pdf_button, &QPushButton::clicked, this, [this]() { exportPdf(); });
	connect(m_mapping_button, &QPushButton::clicked, this, [this]() {
		const QList<PlcExports::MappingFormat> formats = PlcExports::mappingFormats();
		QStringList titles;
		QStringList ids;
		for (const PlcExports::MappingFormat &format : formats) {
			titles << format.title;
			ids << format.id;
		}
		bool ok = false;
		const QString title = QInputDialog::getItem(this, tr("Export mapping"),
				tr("Format:"), titles, 0, false, &ok);
		if (!ok)
			return;
		const QString format = ids.value(titles.indexOf(title), QStringLiteral("tia"));
		const QString path = chooseFile(tr("Mapping list (*.csv *.xlsx *.json)"),
										format == QLatin1String("tia")
										? QStringLiteral(".csv") : QStringLiteral(".csv"));
		if (!path.isEmpty())
			exportMapping(format, path);
	});
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(m_report_combo, qOverload<int>(&QComboBox::currentIndexChanged),
			this, [this](int index) {
		setReport(m_report_combo->itemData(index).toString());
	});
	connect(m_station_combo, qOverload<int>(&QComboBox::currentIndexChanged),
			this, [this](int) { refresh(); });
	if (project)
		connect(project, &QObject::destroyed, this, &QDialog::close);
	refresh();
}

QStringList PlcReportsDialog::columns() const
{
	if (!m_columns_by_report.contains(m_report_id))
		return PlcReports::defaultColumns(m_report_id);
	return m_columns_by_report.value(m_report_id);
}

QUuid PlcReportsDialog::currentStation() const
{
	return QUuid(m_station_combo->currentData().toString());
}

void PlcReportsDialog::setReport(const QString &report_id)
{
	if (!PlcReports::hasReport(report_id))
		return;
	m_report_id = report_id;
	const int index = m_report_combo->findData(report_id);
	if (index >= 0 && m_report_combo->currentIndex() != index) {
		const QSignalBlocker blocker(m_report_combo);
		m_report_combo->setCurrentIndex(index);
	}
	refresh();
}

void PlcReportsDialog::setStation(const QUuid &station_uuid)
{
	const int index = m_station_combo->findData(station_uuid.toString());
	if (index < 0)
		return;
	const QSignalBlocker blocker(m_station_combo);
	m_station_combo->setCurrentIndex(index);
	refresh();
}

void PlcReportsDialog::setColumns(const QStringList &columns)
{
	m_columns_by_report.insert(m_report_id, columns);
	refresh();
}

bool PlcReportsDialog::refresh()
{
	m_table = PlcReports::read(m_project, m_report_id, columns(), currentStation());
	m_table_widget->setSortingEnabled(false);
	m_table_widget->clear();
	m_table_widget->setColumnCount(int(m_table.headers.size()));
	m_table_widget->setRowCount(int(m_table.rows.size()));
	m_table_widget->setHorizontalHeaderLabels(m_table.headers);
	for (int row = 0 ; row < m_table.rows.size() ; ++row)
		for (int column = 0 ; column < m_table.headers.size() ; ++column)
			m_table_widget->setItem(row, column,
					new QTableWidgetItem(m_table.rows.at(row).value(column)));
	m_table_widget->resizeColumnsToContents();
	if (m_table.error.isEmpty())
		m_status->setText(tr("%n row(s).", nullptr, int(m_table.rows.size())));
	else
		m_status->setText(m_table.error);
	const bool ok = m_table.error.isEmpty();
	m_csv_button->setEnabled(ok);
	m_xlsx_button->setEnabled(ok);
	m_pdf_button->setEnabled(ok && !m_table.rows.isEmpty());
	return ok;
}

bool PlcReportsDialog::chooseColumns()
{
	QDialog dialog(this);
	dialog.setWindowTitle(tr("Columns"));
	auto *layout = new QVBoxLayout(&dialog);
	auto *chooser = new PlcReportQueryWidget(m_report_id, &dialog);
	chooser->setObjectName(QStringLiteral("plc_reports_columns"));
	chooser->setReportSelectorVisible(false);
	chooser->setFields(columns());
	layout->addWidget(chooser);
	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok
										 | QDialogButtonBox::Cancel, &dialog);
	layout->addWidget(buttons);
	connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
	if (dialog.exec() != QDialog::Accepted)
		return false;
	m_columns_by_report.insert(m_report_id, chooser->selectedKeys());
	return refresh();
}

QString PlcReportsDialog::chooseFile(const QString &filter, const QString &suffix)
{
	const QString directory = m_project && !m_project->filePath().isEmpty()
			? QFileInfo(m_project->filePath()).absolutePath() : QString();
	const QString suggestion = directory.isEmpty()
			? m_report_id + suffix
			: QDir(directory).filePath(m_report_id + suffix);
	QString path = QFileDialog::getSaveFileName(this, tr("Export the list"),
												suggestion, filter);
	if (!path.isEmpty() && QFileInfo(path).suffix().isEmpty())
		path += suffix;
	return path;
}

bool PlcReportsDialog::exportCsv(const QString &given)
{
	const QString path = given.isEmpty()
			? chooseFile(tr("CSV files (*.csv)"), QStringLiteral(".csv")) : given;
	if (path.isEmpty())
		return false;
	QString error;
	if (!PlcReports::writeCsv(m_table, path, &error)) {
		if (given.isEmpty())
			QET::QetMessageBox::critical(this, tr("Export to CSV"),
				tr("Cannot write the file:\n%1").arg(error));
		return false;
	}
	m_status->setText(tr("%n row(s) written to %1.", nullptr,
						 int(m_table.rows.size())).arg(path));
	return true;
}

bool PlcReportsDialog::exportXlsx(const QString &given)
{
	const QString path = given.isEmpty()
			? chooseFile(tr("Excel workbooks (*.xlsx)"), QStringLiteral(".xlsx")) : given;
	if (path.isEmpty())
		return false;
	QString error;
	if (!PlcReports::writeXlsx(m_table, path, &error)) {
		if (given.isEmpty())
			QET::QetMessageBox::critical(this, tr("Export to XLSX"),
				tr("Cannot write the file:\n%1").arg(error));
		return false;
	}
	m_status->setText(tr("%n row(s) written to %1.", nullptr,
						 int(m_table.rows.size())).arg(path));
	return true;
}

bool PlcReportsDialog::exportPdf(const QString &given)
{
	const QString path = given.isEmpty()
			? chooseFile(tr("PDF files (*.pdf)"), QStringLiteral(".pdf")) : given;
	if (path.isEmpty())
		return false;
	const QString subtitle = m_project ? m_project->title() : QString();
	QString error;
	const int pages = PlcReports::writePdf(m_table, PlcReports::reportTitle(m_report_id),
										  subtitle, path, &error);
	if (!pages) {
		if (given.isEmpty())
			QET::QetMessageBox::critical(this, tr("Export to PDF"),
				tr("Cannot write the file:\n%1").arg(error));
		return false;
	}
	m_status->setText(tr("%n page(s) written to %1.", nullptr, pages).arg(path));
	return true;
}

bool PlcReportsDialog::exportMapping(const QString &format, const QString &path)
{
	QString error;
	if (!PlcExports::writeMapping(m_project, format, path,
								  currentStation(), &error)) {
		QET::QetMessageBox::critical(this, tr("Export mapping"),
			tr("Cannot write the file:\n%1").arg(error));
		return false;
	}
	m_status->setText(tr("Mapping list written to %1.").arg(path));
	return true;
}
