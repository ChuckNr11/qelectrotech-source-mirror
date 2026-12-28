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
#include "PlcReports.h"

#include "dataBase/projectdatabase.h"
#include "qetapp.h"
#include "qetproject.h"
#include "reports/projectreports.h"
#include "xlsxexport.h"

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>

namespace {

QList<PlcReports::Column> columns(std::initializer_list<std::pair<const char *, const char *>> list)
{
	QList<PlcReports::Column> result;
	for (const auto &entry : list) {
		result << PlcReports::Column{
			QString::fromLatin1(entry.first),
			QCoreApplication::translate("PlcReports", entry.second)};
	}
	return result;
}

QStringList keys(std::initializer_list<const char *> list)
{
	QStringList result;
	for (const char *key : list)
		result << QString::fromLatin1(key);
	return result;
}

QStringList effectiveColumns(const PlcReports::Definition &definition,
							 const QStringList &requested)
{
	const QStringList available = [&definition]() {
		QStringList result;
		for (const PlcReports::Column &column : definition.columns)
			result << column.key;
		return result;
	}();
	QStringList chosen;
	if (requested.isEmpty()) {
		chosen = definition.default_columns;
	} else {
		for (const QString &key : requested)
			if (available.contains(key) && !chosen.contains(key))
				chosen << key;
	}
	if (chosen.isEmpty())
		chosen = available;
	return chosen;
}

QByteArray csvField(const QString &value)
{
	QString field = value;
	if (field.contains(QLatin1Char(';')) || field.contains(QLatin1Char('"'))
			|| field.contains(QLatin1Char('\n')) || field.contains(QLatin1Char('\r'))) {
		field.replace(QLatin1Char('"'), QStringLiteral("\"\""));
		return QByteArray("\"") + field.toUtf8() + QByteArray("\"");
	}
	return field.toUtf8();
}

bool writeJson(const QString &path, const QJsonObject &root, QString *error)
{
	if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
		if (error)
			*error = QCoreApplication::translate("PlcReports",
					"Cannot create the directory for saved column sets.");
		return false;
	}
	QSaveFile file(path);
	if (!file.open(QIODevice::WriteOnly)) {
		if (error)
			*error = file.errorString();
		return false;
	}
	file.write(QJsonDocument(root).toJson());
	if (!file.commit()) {
		if (error)
			*error = file.errorString();
		return false;
	}
	return true;
}

QJsonObject readJson(const QString &path)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return QJsonObject();
	return QJsonDocument::fromJson(file.readAll()).object();
}

} // namespace

QList<PlcReports::Definition> PlcReports::all()
{
	QList<Definition> list;
	{
		Definition report;
		report.id = QStringLiteral("io");
		report.title = tr("PLC I/O list");
		report.source = QStringLiteral("qet_plc_report_io");
		report.order_by = QStringLiteral("station_name, device_name, module_position, channel_number");
		report.columns = columns({
			{"station_name", "Station"}, {"plant", "Plant"}, {"location", "Location"},
			{"higher_plant", "Higher plant"}, {"higher_location", "Higher location"},
			{"device_name", "Device"}, {"device_kind", "Device kind"},
			{"device_label", "Device label"}, {"device_type", "Device type"},
			{"device_manufacturer", "Device manufacturer"},
			{"device_order_number", "Device order number"},
			{"module_name", "Module"}, {"module_position", "Slot"},
			{"module_label", "Module label"}, {"module_type", "Module type"},
			{"module_manufacturer", "Module manufacturer"},
			{"module_order_number", "Module order number"},
			{"catalog_name", "Catalog"},
			{"channel_number", "Channel"}, {"io_type", "Direction"},
			{"signal_kind", "Signal"}, {"data_type", "Data type"},
			{"address", "Address"}, {"address_offset", "Address offset"},
			{"address_length", "Address length"}, {"tag", "Tag"},
			{"function_text", "Function"}, {"comment", "Comment"},
			{"scale_min", "Scale minimum"}, {"scale_max", "Scale maximum"},
			{"scale_offset", "Scale offset"}, {"scale_factor", "Scale factor"},
			{"unit", "Unit"}, {"status", "Status"},
			{"terminal_connector", "Terminal connector"},
			{"terminal_number", "Terminal number"},
			{"terminal_name", "Terminal name"}, {"terminal_kind", "Terminal kind"},
			{"placement_count", "Placements"},
			{"placement_refs", "Placement positions"},
			{"placement_folios", "Placement sheets"},
			{"placement_xrefs", "Cross references"},
			{"overview_count", "Overview placements"},
			{"overview_refs", "Overview positions"},
			{"overview_folios", "Overview sheets"},
			{"overview_xrefs", "Overview cross references"},
			{"field_device", "Field device"}});
		report.default_columns = keys({
			"station_name", "plant", "location", "device_name", "device_label",
			"module_name", "module_position", "channel_number", "io_type",
			"signal_kind", "data_type", "address", "tag", "function_text",
			"comment", "terminal_name", "placement_folios", "placement_xrefs",
			"field_device", "status"});
		list << report;
	}
	{
		Definition report;
		report.id = QStringLiteral("modules");
		report.title = tr("PLC module list");
		report.source = QStringLiteral("qet_plc_report_modules");
		report.order_by = QStringLiteral("station_name, device_name, module_position, module_name");
		report.columns = columns({
			{"station_name", "Station"}, {"plant", "Plant"}, {"location", "Location"},
			{"device_name", "Device"}, {"device_label", "Device label"},
			{"device_type", "Device type"}, {"module_name", "Module"},
			{"module_position", "Slot"}, {"module_label", "Module label"},
			{"manufacturer", "Manufacturer"}, {"type", "Type"},
			{"order_number", "Order number"}, {"catalog_name", "Catalog"},
			{"catalog_linked", "Catalog linked"}, {"catalog_version", "Catalog version"},
			{"channel_count", "Channels"}, {"addressed_count", "Addressed"},
			{"tagged_count", "Tagged"}, {"placed_count", "Placed"},
			{"free_count", "Free"}, {"module_placement_refs", "Placement positions"},
			{"module_placement_folios", "Placement sheets"},
			{"module_xrefs", "Cross references"}});
		report.default_columns = keys({
			"station_name", "plant", "location", "device_name", "module_position",
			"module_name", "module_label", "manufacturer", "type", "order_number",
			"catalog_name", "channel_count", "addressed_count", "tagged_count",
			"placed_count", "free_count", "module_placement_folios", "module_xrefs"});
		list << report;
	}
	{
		Definition report;
		report.id = QStringLiteral("addresses");
		report.title = tr("PLC address list");
		report.source = QStringLiteral("qet_plc_report_addresses");
		report.order_by = QStringLiteral("station_name, device_name, module_position, "
			"CASE io_type WHEN 'input' THEN 0 WHEN 'output' THEN 1 ELSE 2 END, "
			"COALESCE(address_offset, 2147483647), channel_number");
		report.columns = columns({
			{"station_name", "Station"}, {"plant", "Plant"}, {"location", "Location"},
			{"device_name", "Device"}, {"device_label", "Device label"},
			{"module_name", "Module"}, {"module_position", "Slot"},
			{"channel_number", "Channel"}, {"io_type", "Direction"},
			{"signal_kind", "Signal"}, {"data_type", "Data type"},
			{"address", "Address"}, {"address_offset", "Address offset"},
			{"address_length", "Address length"}, {"tag", "Tag"},
			{"function_text", "Function"}, {"duplicate_count", "Duplicates"},
			{"missing_address", "Missing address"}, {"gap_before", "Gap before"},
			{"placement_folios", "Sheets"}});
		report.default_columns = keys({
			"station_name", "device_name", "module_position", "channel_number",
			"io_type", "signal_kind", "data_type", "address", "address_offset",
			"address_length", "tag", "duplicate_count", "gap_before"});
		list << report;
	}
	{
		Definition report;
		report.id = QStringLiteral("crossref");
		report.title = tr("PLC cross-reference list");
		report.source = QStringLiteral("qet_plc_report_xref");
		report.order_by = QStringLiteral("station_name, device_name, module_position, channel_number");
		report.columns = columns({
			{"station_name", "Station"}, {"plant", "Plant"}, {"location", "Location"},
			{"device_name", "Device"}, {"module_name", "Module"},
			{"module_position", "Slot"}, {"channel_number", "Channel"},
			{"tag", "Tag"}, {"address", "Address"},
			{"placement_refs", "Channel positions"},
			{"placement_folios", "Channel sheets"},
			{"placement_xrefs", "Channel cross references"},
			{"overview_count", "Overview placements"},
			{"overview_refs", "Overview positions"},
			{"overview_folios", "Overview sheets"},
			{"overview_xrefs", "Overview cross references"},
			{"field_device", "Field device"},
			{"terminal_connector", "Terminal connector"},
			{"terminal_number", "Terminal number"},
			{"terminal_name", "Terminal name"}, {"terminal_kind", "Terminal kind"}});
		report.default_columns = keys({
			"station_name", "device_name", "module_name", "module_position",
			"channel_number", "tag", "address", "placement_folios",
			"placement_xrefs", "overview_folios", "overview_xrefs",
			"field_device", "terminal_name"});
		list << report;
	}
	{
		Definition report;
		report.id = QStringLiteral("terminals");
		report.title = tr("PLC terminal list");
		report.source = QStringLiteral("qet_plc_report_terminals");
		report.order_by = QStringLiteral("station_name, device_name, module_position, channel_number");
		report.columns = columns({
			{"station_name", "Station"}, {"plant", "Plant"}, {"location", "Location"},
			{"device_name", "Device"}, {"module_name", "Module"},
			{"module_position", "Slot"}, {"channel_number", "Channel"},
			{"tag", "Tag"}, {"address", "Address"}, {"io_type", "Direction"},
			{"signal_kind", "Signal"}, {"data_type", "Data type"},
			{"terminal_connector", "Terminal connector"},
			{"terminal_number", "Terminal number"},
			{"terminal_name", "Terminal name"}, {"terminal_kind", "Terminal kind"},
			{"terminal_designation", "Terminal"},
			{"terminal_ref_count", "External terminals"},
			{"external_terminal_refs", "Terminal references"},
			{"placement_folios", "Sheets"},
			{"placement_xrefs", "Cross references"}});
		report.default_columns = keys({
			"station_name", "device_name", "module_name", "module_position",
			"channel_number", "tag", "address", "terminal_designation",
			"terminal_name", "terminal_ref_count", "external_terminal_refs",
			"placement_folios"});
		list << report;
	}
	{
		Definition report;
		report.id = QStringLiteral("marshalling");
		report.title = tr("PLC marshalling list");
		report.source = QStringLiteral("qet_plc_report_marshalling");
		report.order_by = QStringLiteral("station_name, device_name, module_position, "
			"channel_number, strip_name, terminal_label");
		report.columns = columns({
			{"station_name", "Station"}, {"plant", "Plant"}, {"location", "Location"},
			{"device_name", "Device"}, {"module_name", "Module"},
			{"module_position", "Slot"}, {"channel_number", "Channel"},
			{"tag", "Tag"}, {"address", "Address"}, {"io_type", "Direction"},
			{"signal_kind", "Signal"}, {"data_type", "Data type"},
			{"hardware_terminal", "Hardware terminal"},
			{"strip_name", "Terminal strip"}, {"terminal_label", "Terminal"},
			{"terminal_id", "Terminal designation"},
			{"terminal_folio", "Terminal sheet"},
			{"element_label", "Terminal symbol"},
			{"role", "Role"}, {"comment", "Comment"}});
		report.default_columns = keys({
			"station_name", "device_name", "module_name", "module_position",
			"channel_number", "tag", "address", "hardware_terminal",
			"strip_name", "terminal_label", "terminal_id", "role", "comment"});
		list << report;
	}
	{
		Definition report;
		report.id = QStringLiteral("parts");
		report.title = tr("PLC parts list");
		report.source = QStringLiteral("qet_plc_report_parts");
		report.order_by = QStringLiteral("station_name, manufacturer, type, order_number, kind");
		report.columns = columns({
			{"station_name", "Station"}, {"plant", "Plant"}, {"location", "Location"},
			{"kind", "Kind"}, {"manufacturer", "Manufacturer"}, {"type", "Type"},
			{"order_number", "Order number"}, {"catalog_name", "Catalog"},
			{"quantity", "Quantity"}, {"part_references", "References"}});
		report.default_columns = keys({
			"station_name", "plant", "location", "kind", "manufacturer",
			"type", "order_number", "catalog_name", "quantity", "part_references"});
		list << report;
	}
	{
		Definition report;
		report.id = QStringLiteral("open");
		report.title = tr("PLC open points");
		report.source = QStringLiteral("qet_plc_report_open");
		report.order_by = QStringLiteral("CASE severity WHEN 'error' THEN 0 ELSE 1 END, "
			"station_name, device_name, module_position, channel_number, kind");
		report.columns = columns({
			{"kind", "Kind"}, {"severity", "Severity"},
			{"object_type", "Object type"}, {"station_name", "Station"},
			{"device_name", "Device"}, {"module_name", "Module"},
			{"module_position", "Slot"}, {"channel_number", "Channel"},
			{"address", "Address"}, {"tag", "Tag"}, {"detail", "Detail"}});
		report.default_columns = keys({
			"severity", "kind", "object_type", "station_name", "device_name",
			"module_name", "module_position", "channel_number", "address",
			"tag", "detail"});
		list << report;
	}
	{
		Definition report;
		report.id = QStringLiteral("overview");
		report.title = tr("PLC overview");
		report.source = QStringLiteral("qet_plc_report_overview");
		report.order_by = QStringLiteral("station_name, device_name, module_position, module_name");
		report.columns = columns({
			{"station_name", "Station"}, {"plant", "Plant"}, {"location", "Location"},
			{"device_name", "Device"}, {"device_kind", "Device kind"},
			{"device_type", "Device type"}, {"module_name", "Module"},
			{"module_position", "Slot"}, {"module_type", "Module type"},
			{"channel_count", "Channels"}, {"addressed_count", "Addressed"},
			{"tagged_count", "Tagged"}, {"placed_count", "Placed"},
			{"device_channel_count", "Device channels"},
			{"device_placed_count", "Device placed"},
			{"overview_folios", "Overview sheets"},
			{"overview_xrefs", "Overview cross references"},
			{"device_overview_folios", "Device overview sheets"},
			{"device_overview_xrefs", "Device overview cross references"}});
		report.default_columns = keys({
			"station_name", "plant", "location", "device_name", "device_kind",
			"device_type", "module_name", "module_position", "module_type",
			"channel_count", "addressed_count", "tagged_count", "placed_count",
			"device_channel_count", "device_placed_count", "overview_folios",
			"overview_xrefs"});
		list << report;
	}
	return list;
}

PlcReports::Definition PlcReports::report(const QString &id)
{
	for (const Definition &definition : all())
		if (definition.id == id)
			return definition;
	return Definition();
}

QStringList PlcReports::reportIds()
{
	QStringList ids;
	for (const Definition &definition : all())
		ids << definition.id;
	return ids;
}

QString PlcReports::reportTitle(const QString &id)
{
	return report(id).title;
}

bool PlcReports::hasReport(const QString &id)
{
	return !report(id).id.isEmpty();
}

QStringList PlcReports::availableKeys(const QString &id)
{
	QStringList result;
	for (const Column &column : report(id).columns)
		result << column.key;
	return result;
}

QStringList PlcReports::defaultColumns(const QString &id)
{
	return effectiveColumns(report(id), QStringList());
}

QString PlcReports::columnTitle(const QString &id, const QString &key)
{
	for (const Column &column : report(id).columns)
		if (column.key == key)
			return column.title;
	return QString();
}

QString PlcReports::modelIdentifier(const QString &id)
{
	return QStringLiteral("plc_report_") + id;
}

QString PlcReports::reportIdFromModelIdentifier(const QString &identifier)
{
	if (!identifier.startsWith(QStringLiteral("plc_report_")))
		return QString();
	const QString id = identifier.mid(QStringLiteral("plc_report_").size());
	return hasReport(id) ? id : QString();
}

QString PlcReports::sql(const QString &id, const QStringList &columns,
						const QUuid &station_uuid)
{
	const Definition definition = report(id);
	if (definition.id.isEmpty())
		return QString();
	const QStringList chosen = effectiveColumns(definition, columns);
	if (chosen.isEmpty())
		return QString();
	QString statement = QStringLiteral("SELECT %1 FROM %2")
			.arg(chosen.join(QStringLiteral(", ")), definition.source);
	if (!station_uuid.isNull()) {
		statement += QStringLiteral(" WHERE station_uuid = '%1'")
				.arg(station_uuid.toString());
	}
	if (!definition.order_by.isEmpty())
		statement += QStringLiteral(" ORDER BY ") + definition.order_by;
	return statement;
}

PlcReports::Table PlcReports::read(QETProject *project, const QString &id,
								   const QStringList &columns,
								   const QUuid &station_uuid)
{
	Table table;
	const Definition definition = report(id);
	if (definition.id.isEmpty()) {
		table.error = tr("Unknown PLC report '%1'.").arg(id);
		return table;
	}
	table.report_id = id;
	table.title = definition.title;
	table.column_keys = effectiveColumns(definition, columns);
	for (const QString &key : std::as_const(table.column_keys))
		table.headers << columnTitle(id, key);
	if (!project || !project->dataBase()) {
		table.error = tr("The project has no database.");
		return table;
	}
	project->dataBase()->updateDB();
	const QString statement = sql(id, table.column_keys, station_uuid);
	QString error;
	QSqlQuery query = project->dataBase()->newQuery(statement, &error);
	if (!error.isEmpty()) {
		table.error = error;
		return table;
	}
	while (query.next()) {
		QStringList row;
		for (int i = 0 ; i < table.column_keys.size() ; ++i)
			row << query.value(i).toString();
		table.rows << row;
	}
	if (query.lastError().isValid())
		table.error = query.lastError().text();
	return table;
}

QString PlcReports::profilePath()
{
	return QETApp::configDir() + QStringLiteral("/plc_reports.json");
}

QStringList PlcReports::profileNames(const QString &id)
{
	const QJsonObject root = readJson(profilePath());
	const QJsonObject report_object = root.value(id).toObject();
	QStringList names = report_object.keys();
	names.sort(Qt::CaseInsensitive);
	return names;
}

bool PlcReports::saveProfile(const QString &id, const QString &name,
							 const QStringList &columns, QString *error)
{
	if (error)
		error->clear();
	if (!hasReport(id)) {
		if (error)
			*error = tr("Unknown PLC report '%1'.").arg(id);
		return false;
	}
	const QString profile_name = name.trimmed();
	if (profile_name.isEmpty()) {
		if (error)
			*error = tr("No name given for the column set.");
		return false;
	}
	QJsonObject root = readJson(profilePath());
	QJsonObject report_object = root.value(id).toObject();
	QJsonArray values;
	const QStringList available = availableKeys(id);
	for (const QString &key : columns)
		if (available.contains(key))
			values.append(key);
	if (values.isEmpty()) {
		if (error)
			*error = tr("The column set contains no columns.");
		return false;
	}
	report_object.insert(profile_name, values);
	root.insert(id, report_object);
	return writeJson(profilePath(), root, error);
}

bool PlcReports::loadProfile(const QString &id, const QString &name,
							 QStringList *columns, QString *error)
{
	if (error)
		error->clear();
	QJsonObject root = readJson(profilePath());
	const QJsonValue value = root.value(id).toObject().value(name);
	if (!value.isArray()) {
		if (error)
			*error = tr("The column set '%1' does not exist.").arg(name);
		return false;
	}
	const QStringList available = availableKeys(id);
	QStringList result;
	for (const QJsonValue &entry : value.toArray()) {
		const QString key = entry.toString();
		if (available.contains(key) && !result.contains(key))
			result << key;
	}
	if (result.isEmpty()) {
		if (error)
			*error = tr("The column set '%1' has no known columns.").arg(name);
		return false;
	}
	if (columns)
		*columns = result;
	return true;
}

bool PlcReports::removeProfile(const QString &id, const QString &name,
							   QString *error)
{
	if (error)
		error->clear();
	QJsonObject root = readJson(profilePath());
	QJsonObject report_object = root.value(id).toObject();
	if (!report_object.contains(name)) {
		if (error)
			*error = tr("The column set '%1' does not exist.").arg(name);
		return false;
	}
	report_object.remove(name);
	if (report_object.isEmpty())
		root.remove(id);
	else
		root.insert(id, report_object);
	return writeJson(profilePath(), root, error);
}

bool PlcReports::writeCsv(const Table &table, const QString &path,
						  QString *error)
{
	if (error)
		error->clear();
	QSaveFile file(path);
	if (!file.open(QIODevice::WriteOnly)) {
		if (error)
			*error = file.errorString();
		return false;
	}
	const auto line = [&file](const QStringList &fields) {
		QList<QByteArray> cells;
		for (const QString &field : fields)
			cells << csvField(field);
		file.write(cells.join(';'));
		file.write("\n");
	};
	line(table.headers);
	for (const QStringList &row : table.rows)
		line(row);
	if (!file.commit()) {
		if (error)
			*error = file.errorString();
		return false;
	}
	return true;
}

bool PlcReports::writeXlsx(const Table &table, const QString &path,
						   QString *error)
{
	if (error)
		error->clear();
	QList<QStringList> rows;
	rows << table.headers;
	rows << table.rows;
	return XlsxExport::writeRows(path, rows, error);
}

int PlcReports::writePdf(const Table &table, const QString &report_title,
						 const QString &subtitle, const QString &path,
						 QString *error)
{
	if (error)
		error->clear();
	ProjectReports::Table pdf_table;
	pdf_table.headers = table.headers;
	pdf_table.rows = table.rows;
	return ProjectReports::writePdf(pdf_table, report_title, subtitle, path, error);
}

bool PlcReports::writeFile(const Table &table, const QString &report_id,
						   const QString &path, const QString &subtitle,
						   QString *error)
{
	const QString suffix = QFileInfo(path).suffix().toLower();
	if (suffix == QStringLiteral("xlsx"))
		return writeXlsx(table, path, error);
	if (suffix == QStringLiteral("pdf"))
		return writePdf(table, reportTitle(report_id), subtitle, path, error) > 0;
	return writeCsv(table, path, error);
}
