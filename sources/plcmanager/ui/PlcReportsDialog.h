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
#ifndef PLCREPORTSDIALOG_H
#define PLCREPORTSDIALOG_H

#include "../PlcReports.h"

#include <QDialog>
#include <QHash>
#include <QPointer>
#include <QStringList>

class QComboBox;
class QLabel;
class QPushButton;
class QTableWidget;
class QETProject;

/**
	Shows one of the PLC Navigator's standard lists for the whole project
	or one station, with configurable columns and CSV/XLSX/PDF export.
*/
class PlcReportsDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcReportsDialog(QETProject *project, QWidget *parent = nullptr);

		QString reportId() const {return m_report_id;}
		QStringList columns() const;
		const PlcReports::Table &table() const {return m_table;}
		void setReport(const QString &report_id);
		void setStation(const QUuid &station_uuid);
		void setColumns(const QStringList &columns);

	public slots:
		bool refresh();
		bool chooseColumns();
		bool exportCsv(const QString &path = QString());
		bool exportXlsx(const QString &path = QString());
		bool exportPdf(const QString &path = QString());
		bool exportMapping(const QString &format, const QString &path);

	private:
		QUuid currentStation() const;
		QString chooseFile(const QString &filter, const QString &suffix);

		QPointer<QETProject> m_project;
		QComboBox *m_report_combo = nullptr;
		QComboBox *m_station_combo = nullptr;
		QLabel *m_status = nullptr;
		QTableWidget *m_table_widget = nullptr;
		QPushButton *m_csv_button = nullptr;
		QPushButton *m_xlsx_button = nullptr;
		QPushButton *m_pdf_button = nullptr;
		QPushButton *m_mapping_button = nullptr;
		QString m_report_id = QStringLiteral("io");
		QHash<QString, QStringList> m_columns_by_report;
		PlcReports::Table m_table;
};

#endif // PLCREPORTSDIALOG_H
