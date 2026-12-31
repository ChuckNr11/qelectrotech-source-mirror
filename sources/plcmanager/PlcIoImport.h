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
#ifndef PLCIOIMPORT_H
#define PLCIOIMPORT_H

#include "PlcAddressing.h"
#include "PlcCatalog.h"
#include "PlcModel.h"

#include <QCoreApplication>
#include <QHash>
#include <QList>
#include <QString>
#include <QStringList>
#include <QUuid>

class QETProject;

/// Rows read from a CSV file or one worksheet of an XLSX workbook.
struct PlcTableData
{
	QString source_path;
	QString sheet_name;
	QString delimiter;
	QStringList headers;
	QList<QStringList> rows;
	QList<int> row_numbers;
	QStringList warnings;

	bool isEmpty() const {return headers.isEmpty() && rows.isEmpty();}
};

enum class PlcIoImportState {
	Create,
	Update,
	Unchanged,
	Conflict,
	Error
};

enum class PlcIoMatchKey {
	SlotChannel,
	Tag,
	Address
};

enum class PlcIoConflictPolicy {
	UpdateExisting,
	FillEmptyOnly,
	SkipExisting
};

struct PlcIoImportOptions
{
	QString address_scheme;
	bool create_missing = true;
	PlcIoMatchKey match_key = PlcIoMatchKey::SlotChannel;
	PlcIoConflictPolicy conflict_policy = PlcIoConflictPolicy::UpdateExisting;
	QHash<QString, int> column_map;
	QString default_station = QStringLiteral("Station_1");
	QString default_device = QStringLiteral("Device_1");
	QString default_module = QStringLiteral("Module");
};

struct PlcCatalogImportOptions
{
	QString catalog_name;
	QString manufacturer;
	QString series;
	QString comment;
	QHash<QString, int> column_map;
};

struct PlcIoImportRow
{
	int source_row = 0;
	PlcIoImportState state = PlcIoImportState::Error;
	PlcChannel channel;
	QUuid existing_channel_uuid;
	QString station_name;
	QString plant;
	QString location;
	QString higher_plant;
	QString higher_location;
	QUuid existing_station_uuid;
	QString device_name;
	QString module_name;
	QString module_type;
	QString module_order_number;
	QString module_position;
	QString terminal_text;
	QString field_device;
	QStringList messages;
};

struct PlcIoImportPreview
{
	QList<PlcIoImportRow> rows;
	int create_count = 0;
	int update_count = 0;
	int unchanged_count = 0;
	int conflict_count = 0;
	int error_count = 0;
};

/**
	Reads CSV/XLSX I/O lists, maps columns to PLC fields, previews the
	changes against the project model and applies them as one undo step.
	Numbers stay text as written (01, 1E3, -K1); only expected fields are
	interpreted (channel number, address, type and signal kind).
*/
class PlcIoImport
{
	Q_DECLARE_TR_FUNCTIONS(PlcIoImport)

	public:
		static bool readFile(const QString &path, const QString &sheet_name,
							 const QString &csv_delimiter,
							 PlcTableData *data,
							 QString *error = nullptr);
		static bool readCsvBytes(const QByteArray &bytes,
								 const QString &delimiter,
								 PlcTableData *data,
								 QString *error = nullptr);
		static bool readXlsxFile(const QString &path, const QString &sheet_name,
								 PlcTableData *data,
								 QString *error = nullptr);
		static bool xlsxSheetNames(const QString &path, QStringList *names,
								   QString *error = nullptr);

		static QStringList profileNames();
		static bool saveProfile(const QString &name,
								const PlcIoImportOptions &options,
								QString *error = nullptr);
		static bool loadProfile(const QString &name,
								PlcIoImportOptions *options,
								QString *error = nullptr);
		static bool removeProfile(const QString &name,
								  QString *error = nullptr);
		static QString lastDirectory();
		static void setLastDirectory(const QString &directory);

		static QStringList targetFields();
		static QString targetFieldLabel(const QString &key);
		static QHash<QString, int> detectColumnMapping(
				const QStringList &headers);

		static PlcIoImportPreview preview(
				const PlcManager &manager, const PlcTableData &data,
				const PlcIoImportOptions &options);
		static bool apply(
				QETProject *project, const PlcIoImportPreview &preview,
				QString *error = nullptr);

		static QString stateLabel(PlcIoImportState state);

		static QStringList catalogTargetFields();
		static QString catalogTargetFieldLabel(const QString &key);
		static QHash<QString, int> detectCatalogColumnMapping(
				const QStringList &headers);
		static PlcCatalog buildCatalog(
				const PlcTableData &data,
				const PlcCatalogImportOptions &options,
				QString *error = nullptr);
};

#endif // PLCIOIMPORT_H
