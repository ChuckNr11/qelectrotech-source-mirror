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
#include "PlcExports.h"

#include "qetproject.h"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QTextStream>

namespace {

struct Column
{
	const char *key;
	const char *title;
};

QString tiaDataType(const QString &raw)
{
	const QString type = raw.trimmed().toLower();
	if (type == QLatin1String("bool") || type == QLatin1String("boolean"))
		return QStringLiteral("Bool");
	if (type == QLatin1String("byte"))
		return QStringLiteral("Byte");
	if (type == QLatin1String("sint"))
		return QStringLiteral("SInt");
	if (type == QLatin1String("usint"))
		return QStringLiteral("USInt");
	if (type == QLatin1String("int") || type == QLatin1String("int16"))
		return QStringLiteral("Int");
	if (type == QLatin1String("uint") || type == QLatin1String("uint16"))
		return QStringLiteral("UInt");
	if (type == QLatin1String("word"))
		return QStringLiteral("Word");
	if (type == QLatin1String("dint") || type == QLatin1String("int32"))
		return QStringLiteral("DInt");
	if (type == QLatin1String("udint") || type == QLatin1String("uint32"))
		return QStringLiteral("UDInt");
	if (type == QLatin1String("dword"))
		return QStringLiteral("DWord");
	if (type == QLatin1String("real") || type == QLatin1String("float"))
		return QStringLiteral("Real");
	if (type == QLatin1String("lreal") || type == QLatin1String("double"))
		return QStringLiteral("LReal");
	if (type == QLatin1String("time"))
		return QStringLiteral("Time");
	return raw.trimmed().isEmpty() ? QStringLiteral("Bool") : raw.trimmed();
}

PlcReports::Table tableWithColumns(const QString &title,
								   const QList<Column> &columns,
								   const QList<QStringList> &rows)
{
	PlcReports::Table table;
	table.title = title;
	for (const Column &column : columns) {
		table.column_keys << QString::fromLatin1(column.key);
		table.headers << QCoreApplication::translate("PlcExports", column.title);
	}
	table.rows = rows;
	return table;
}

QString tiaComment(const QStringList &function, const QStringList &comment)
{
	const QString first = function.value(0).trimmed();
	const QString second = comment.value(0).trimmed();
	if (first.isEmpty())
		return second;
	if (second.isEmpty())
		return first;
	return first + QStringLiteral(" - ") + second;
}

} // namespace

QList<PlcExports::MappingFormat> PlcExports::mappingFormats()
{
	return {
		{QStringLiteral("tia"), tr("TIA Portal tag table")},
		{QStringLiteral("generic"), tr("Neutral mapping list")}
	};
}

QString PlcExports::mappingFormatTitle(const QString &id)
{
	for (const MappingFormat &format : mappingFormats())
		if (format.id == id.toLower())
			return format.title;
	return QString();
}

bool PlcExports::hasMappingFormat(const QString &id)
{
	return !mappingFormatTitle(id).isEmpty();
}

PlcReports::Table PlcExports::mappingTable(QETProject *project,
										   const QString &format,
										   const QUuid &station_uuid,
										   QString *error)
{
	if (error)
		error->clear();
	const QString id = format.trimmed().isEmpty()
			? QStringLiteral("tia") : format.trimmed().toLower();
	if (!hasMappingFormat(id)) {
		if (error)
			*error = tr("Unknown PLC mapping export format '%1'.").arg(format);
		return PlcReports::Table();
	}
	const QStringList source_columns{
		QStringLiteral("station_name"), QStringLiteral("plant"), QStringLiteral("location"),
		QStringLiteral("device_name"), QStringLiteral("device_type"),
		QStringLiteral("module_name"), QStringLiteral("module_position"),
		QStringLiteral("channel_number"), QStringLiteral("tag"),
		QStringLiteral("address"), QStringLiteral("data_type"),
		QStringLiteral("io_type"), QStringLiteral("signal_kind"),
		QStringLiteral("function_text"), QStringLiteral("comment"),
		QStringLiteral("terminal_name"), QStringLiteral("field_device"),
		QStringLiteral("placement_xrefs")};
	const PlcReports::Table source = PlcReports::read(project, QStringLiteral("io"),
													  source_columns, station_uuid);
	if (!source.error.isEmpty()) {
		if (error)
			*error = source.error;
		return PlcReports::Table();
	}
	const auto value = [&source](const QStringList &row, const QString &key) {
		const int index = source.column_keys.indexOf(key);
		return index >= 0 ? row.value(index) : QString();
	};
	if (id == QLatin1String("tia")) {
		const QList<Column> columns{
			{"name", "Name"}, {"path", "Path"}, {"data_type", "Data type"},
			{"address", "Address"}, {"comment", "Comment"},
			{"hmi_visible", "HMI visible"}, {"hmi_accessible", "HMI accessible"},
			{"hmi_writeable", "HMI writeable"}};
		QList<QStringList> rows;
		for (const QStringList &row : source.rows) {
			const QString station = value(row, QStringLiteral("station_name"));
			const QString device = value(row, QStringLiteral("device_name"));
			const QString module = value(row, QStringLiteral("module_name"));
			QStringList path_parts;
			if (!station.trimmed().isEmpty()) path_parts << station.trimmed();
			if (!device.trimmed().isEmpty()) path_parts << device.trimmed();
			if (!module.trimmed().isEmpty()) path_parts << module.trimmed();
			QString name = value(row, QStringLiteral("tag")).trimmed();
			if (name.isEmpty()) {
				const QString address = value(row, QStringLiteral("address")).trimmed();
				name = address.isEmpty()
						? QStringLiteral("Channel_%1").arg(value(row, QStringLiteral("channel_number")))
						: address;
			}
			rows << QStringList{
				name,
				path_parts.join(QStringLiteral("/")),
				tiaDataType(value(row, QStringLiteral("data_type"))),
				value(row, QStringLiteral("address")),
				tiaComment({value(row, QStringLiteral("function_text"))},
						   {value(row, QStringLiteral("comment"))}),
				QStringLiteral("True"), QStringLiteral("True"),
				QStringLiteral("True")};
		}
		return tableWithColumns(tr("TIA Portal tag table"), columns, rows);
	}
	const QList<Column> columns{
		{"station_name", "Station"}, {"plant", "Plant"},
		{"location", "Location"}, {"device_name", "Device"},
		{"device_type", "Device type"}, {"module_name", "Module"},
		{"module_position", "Slot"}, {"channel_number", "Channel"},
		{"tag", "Tag"}, {"address", "Address"}, {"data_type", "Data type"},
		{"io_type", "Direction"}, {"signal_kind", "Signal"},
		{"function_text", "Function"}, {"comment", "Comment"},
		{"terminal_name", "Terminal"}, {"field_device", "Field device"},
		{"placement_xrefs", "Cross reference"}};
	QList<QStringList> rows;
	for (const QStringList &row : source.rows) {
		QStringList output;
		for (const Column &column : columns)
			output << value(row, QString::fromLatin1(column.key));
		rows << output;
	}
	return tableWithColumns(tr("PLC mapping list"), columns, rows);
}

bool PlcExports::writeTable(const PlcReports::Table &table, const QString &path,
							QString *error)
{
	if (error)
		error->clear();
	const QString suffix = QFileInfo(path).suffix().toLower();
	if (suffix == QLatin1String("json")) {
		QJsonArray array;
		for (const QStringList &row : table.rows) {
			QJsonObject object;
			for (int i = 0 ; i < table.column_keys.size() ; ++i)
				object.insert(table.column_keys.at(i), row.value(i));
			array.append(object);
		}
		QSaveFile file(path);
		if (!file.open(QIODevice::WriteOnly)) {
			if (error)
				*error = file.errorString();
			return false;
		}
		file.write(QJsonDocument(array).toJson(QJsonDocument::Indented));
		if (!file.commit()) {
			if (error)
				*error = file.errorString();
			return false;
		}
		return true;
	}
	if (suffix == QLatin1String("xlsx"))
		return PlcReports::writeXlsx(table, path, error);
	return PlcReports::writeCsv(table, path, error);
}

bool PlcExports::writeMapping(QETProject *project, const QString &format,
							  const QString &path, const QUuid &station_uuid,
							  QString *error)
{
	QString mapping_error;
	const PlcReports::Table table = mappingTable(project, format, station_uuid,
												 &mapping_error);
	if (!mapping_error.isEmpty()) {
		if (error)
			*error = mapping_error;
		return false;
	}
	return writeTable(table, path, error);
}
