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
#ifndef PLCREPORTS_H
#define PLCREPORTS_H

#include <QCoreApplication>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUuid>

class QETProject;

/**
	The PLC Navigator's standard lists: I/O, modules, addresses, cross
	references, terminals, parts, open points and the overall overview.
	Each list is a query over a public qet_plc_report_* view. Columns are
	configurable, column sets can be saved per report, and a list can be
	exported as CSV, XLSX or PDF without a visible user interface.
*/
class PlcReports
{
	Q_DECLARE_TR_FUNCTIONS(PlcReports)

	public:
		struct Column
		{
			QString key;
			QString title;
		};

		struct Definition
		{
			QString id;
			QString title;
			QString source;
			QString order_by;
			QList<Column> columns;
			QStringList default_columns;
		};

		struct Table
		{
			QString report_id;
			QString title;
			QStringList column_keys;
			QStringList headers;
			QList<QStringList> rows;
			QString error;

			bool isEmpty() const {return rows.isEmpty();}
		};

		static QList<Definition> all();
		static Definition report(const QString &id);
		static QStringList reportIds();
		static QString reportTitle(const QString &id);
		static bool hasReport(const QString &id);
		static QStringList availableKeys(const QString &id);
		static QStringList defaultColumns(const QString &id);
		static QString columnTitle(const QString &id, const QString &key);

		static QString modelIdentifier(const QString &id);
		static QString reportIdFromModelIdentifier(const QString &identifier);

		static QString sql(const QString &id,
						   const QStringList &columns = QStringList(),
						   const QUuid &station_uuid = QUuid());
		static Table read(QETProject *project, const QString &id,
						  const QStringList &columns = QStringList(),
						  const QUuid &station_uuid = QUuid());

		static QStringList profileNames(const QString &id);
		static bool saveProfile(const QString &id, const QString &name,
								const QStringList &columns,
								QString *error = nullptr);
		static bool loadProfile(const QString &id, const QString &name,
								QStringList *columns,
								QString *error = nullptr);
		static bool removeProfile(const QString &id, const QString &name,
								  QString *error = nullptr);

		static bool writeCsv(const Table &table, const QString &path,
							 QString *error = nullptr);
		static bool writeXlsx(const Table &table, const QString &path,
							  QString *error = nullptr);
		static int writePdf(const Table &table, const QString &report_title,
							const QString &subtitle, const QString &path,
							QString *error = nullptr);
		static bool writeFile(const Table &table, const QString &report_id,
							  const QString &path,
							  const QString &subtitle = QString(),
							  QString *error = nullptr);

	private:
		static QString profilePath();
};

#endif // PLCREPORTS_H
