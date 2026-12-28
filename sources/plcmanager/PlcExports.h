// SPDX-License-Identifier: GPL-2.0-or-later
/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#ifndef PLCEXPORTS_H
#define PLCEXPORTS_H

#include "PlcReports.h"

#include <QList>
#include <QString>
#include <QUuid>

class QETProject;

/**
	Export of PLC Navigator channel mappings for controller engineering
	tools. TIA Portal tag tables and a neutral manufacturer mapping list
	are built from the same public PLC report view as the standard lists,
	so they follow the model and can be written as CSV, XLSX or JSON.
*/
class PlcExports
{
	Q_DECLARE_TR_FUNCTIONS(PlcExports)

	public:
		struct MappingFormat
		{
			QString id;
			QString title;
		};

		static QList<MappingFormat> mappingFormats();
		static QString mappingFormatTitle(const QString &id);
		static bool hasMappingFormat(const QString &id);

			/// The mapping list as a table with the selected format's columns.
		static PlcReports::Table mappingTable(QETProject *project,
											 const QString &format = QStringLiteral("tia"),
											 const QUuid &station_uuid = QUuid(),
											 QString *error = nullptr);

			/// Write @p table according to the path suffix: .xlsx, .json or .csv.
		static bool writeTable(const PlcReports::Table &table,
							   const QString &path,
							   QString *error = nullptr);

		static bool writeMapping(QETProject *project, const QString &format,
								 const QString &path,
								 const QUuid &station_uuid = QUuid(),
								 QString *error = nullptr);
};

#endif // PLCEXPORTS_H
