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
#ifndef PLCVENDORIMPORT_H
#define PLCVENDORIMPORT_H

#include "PlcIoImport.h"

#include <QByteArray>
#include <QList>
#include <QString>
#include <QStringList>

/**
	Reads common PLC engineering exports into the same PlcTableData rows
	as the CSV/XLSX/AML importers, so they can be previewed and applied
	through the P8 import pipeline:

	- TIA Portal symbol table (CSV/XLSX with Name, Path, Data type, Address)
	- Rockwell Studio 5000 L5X (XML) and L5K (text)
	- Beckhoff TwinCAT XTI/generic I/O XML
	- EtherCAT ESI device description (PDO entries as channels)
*/
class PlcVendorImport
{
	Q_DECLARE_TR_FUNCTIONS(PlcVendorImport)

	public:
		enum class Format {
			Unknown,
			TiaSymbolTable,
			RockwellL5X,
			RockwellL5K,
			TwinCatXti,
			EtherCatEsi
		};

		static QStringList fileSuffixes();
		static bool isVendorPath(const QString &path);
		static Format detectFormat(const QString &path,
								   const QByteArray &bytes = QByteArray());
		static QString formatName(Format format);

		static bool readFile(const QString &path, const QString &sheet_name,
							 const QString &csv_delimiter,
							 PlcTableData *data, QString *error = nullptr);
		static bool readBytes(const QByteArray &bytes,
							  const QString &source_name,
							  const QString &format_hint,
							  PlcTableData *data,
							  QString *error = nullptr);

			/// Converts a generic table read from CSV/XLSX when it looks like
			/// a TIA Portal symbol table. Returns true when converted;
			/// recognized is set to whether the headers were a TIA table.
		static bool convertTiaTable(const PlcTableData &source,
									PlcTableData *data,
									bool *recognized = nullptr,
									QString *error = nullptr);

		static bool readL5xBytes(const QByteArray &bytes,
								 const QString &source_name,
								 PlcTableData *data,
								 QString *error = nullptr);
		static bool readL5kBytes(const QByteArray &bytes,
								 const QString &source_name,
								 PlcTableData *data,
								 QString *error = nullptr);
		static bool readTwinCatBytes(const QByteArray &bytes,
									 const QString &source_name,
									 PlcTableData *data,
									 QString *error = nullptr);
		static bool readEsiBytes(const QByteArray &bytes,
								 const QString &source_name,
								 PlcTableData *data,
								 QString *error = nullptr);
};

#endif // PLCVENDORIMPORT_H
