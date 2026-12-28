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
#include "PlcIoImport.h"

#include "PlcManagerCommand.h"
#include "container/qetzip.h"
#include "qetproject.h"

#include <QDate>
#include <QDir>
#include <cmath>
#include <QFile>
#include <QHash>
#include <QMap>
#include <QRegularExpression>
#include <QSet>
#include <QSettings>
#include <QStringDecoder>
#include <QXmlStreamReader>

namespace {

bool setError(QString *error, const QString &message)
{
	if (error)
		*error = message;
	return false;
}

QString profileKey(const QString &name)
{
	return QString::fromLatin1(name.trimmed().toUtf8().toBase64(
			QByteArray::Base64UrlEncoding | QByteArray::OmitTrailingEquals));
}

QString decodeText(const QByteArray &bytes, QString *error)
{
	QByteArray data = bytes;
	if (data.startsWith("\xEF\xBB\xBF")) {
		data.remove(0, 3);
		return QString::fromUtf8(data);
	}
	if (data.startsWith("\xFF\xFE")) {
		QStringDecoder decoder(QStringDecoder::Utf16LE);
		return decoder.decode(data.mid(2));
	}
	if (data.startsWith("\xFE\xFF")) {
		QStringDecoder decoder(QStringDecoder::Utf16BE);
		return decoder.decode(data.mid(2));
	}
	QString text = QString::fromUtf8(data);
	if (text.contains(QChar::ReplacementCharacter)) {
		setError(error, PlcIoImport::tr("File is not valid UTF-8."));
	}
	return text;
}

QChar csvDelimiter(const QString &text)
{
	int semicolon = 0;
	int comma = 0;
	int tab = 0;
	bool quoted = false;
	int lines = 0;
	for (int i = 0 ; i < text.size() && lines < 10 ; ++i) {
		const QChar c = text.at(i);
		if (c == QLatin1Char('"')) {
			if (quoted && i + 1 < text.size() && text.at(i + 1) == QLatin1Char('"')) {
				++i;
				continue;
			}
			quoted = !quoted;
			continue;
		}
		if (quoted)
			continue;
		if (c == QLatin1Char('\n'))
			++lines;
		else if (c == QLatin1Char(';'))
			++semicolon;
		else if (c == QLatin1Char(','))
			++comma;
		else if (c == QLatin1Char('\t'))
			++tab;
	}
	if (comma > semicolon && comma >= tab)
		return QLatin1Char(',');
	if (tab > semicolon && tab > comma)
		return QLatin1Char('\t');
	return QLatin1Char(';');
}

QStringList normalizedHeaders(const QStringList &headers)
{
	QStringList result;
	for (const QString &header : headers) {
		QString key;
		for (const QChar c : header.trimmed().toLower()) {
			if (c.isLetterOrNumber())
				key += c;
		}
		result << key;
	}
	return result;
}

QString cellFor(const QStringList &row, const PlcIoImportOptions &options,
				const QString &target)
{
	const auto it = options.column_map.constFind(target);
	if (it == options.column_map.cend() || *it < 0 || *it >= row.size())
		return QString();
	return row.at(*it).trimmed();
}

QString normalizeIo(QString *io_type, QString *signal_kind,
					const QString &io_raw, const QString &signal_raw)
{
	const QString io = io_raw.trimmed().toLower();
	const QString signal = signal_raw.trimmed().toLower();
	bool analog = signal.contains(QStringLiteral("analog"));
	QString direction;
	if (io == QLatin1String("di") || io == QLatin1String("digital input")
			|| io == QLatin1String("digitalin") || io == QLatin1String("input")
			|| io == QLatin1String("in") || io == QLatin1String("e")
			|| io == QLatin1String("i")) {
		direction = QStringLiteral("input");
	} else if (io == QLatin1String("do") || io == QLatin1String("digital output")
			   || io == QLatin1String("digitalout")
			   || io == QLatin1String("output")
			   || io == QLatin1String("out") || io == QLatin1String("a")
			   || io == QLatin1String("q")) {
		direction = QStringLiteral("output");
	} else if (io == QLatin1String("ai") || io == QLatin1String("analog input")
			   || io == QLatin1String("analogin")) {
		direction = QStringLiteral("input");
		analog = true;
	} else if (io == QLatin1String("ao") || io == QLatin1String("analog output")
			   || io == QLatin1String("analogout")) {
		direction = QStringLiteral("output");
		analog = true;
	} else if (io.contains(QStringLiteral("input"))
			   || io.contains(QStringLiteral("eingang"))) {
		direction = QStringLiteral("input");
		if (io.contains(QStringLiteral("analog")))
			analog = true;
	} else if (io.contains(QStringLiteral("output"))
			   || io.contains(QStringLiteral("ausgang"))) {
		direction = QStringLiteral("output");
		if (io.contains(QStringLiteral("analog")))
			analog = true;
	} else if (io == QLatin1String("memory") || io == QLatin1String("mem")
			   || io == QLatin1String("merker") || io == QLatin1String("m")) {
		direction = QStringLiteral("memory");
	} else if (io.contains(QStringLiteral("analog"))) {
		analog = true;
	}
	QString result_signal;
	if (signal == QLatin1String("analog") || signal.startsWith(QStringLiteral("analog")))
		result_signal = QStringLiteral("analog");
	else if (signal == QLatin1String("digital") || signal.startsWith(QStringLiteral("digital")))
		result_signal = QStringLiteral("digital");
	else if (!signal.isEmpty())
		result_signal = signal;
	else
		result_signal = analog ? QStringLiteral("analog") : QStringLiteral("digital");
	if (io_type)
		*io_type = direction;
	if (signal_kind)
		*signal_kind = result_signal;
	return direction;
}

QString normalizeDataType(const QString &raw)
{
	const QString value = raw.trimmed().toLower();
	if (value == QLatin1String("bool") || value == QLatin1String("boolean")
			|| value == QLatin1String("bit"))
		return QStringLiteral("bool");
	if (value == QLatin1String("byte") || value == QLatin1String("sint")
			|| value == QLatin1String("usint") || value == QLatin1String("char"))
		return QStringLiteral("byte");
	if (value == QLatin1String("int") || value == QLatin1String("int16")
			|| value == QLatin1String("integer") || value == QLatin1String("word")
			|| value == QLatin1String("uint") || value == QLatin1String("uint16"))
		return QStringLiteral("int");
	if (value == QLatin1String("dint") || value == QLatin1String("dword")
			|| value == QLatin1String("udint") || value == QLatin1String("int32")
			|| value == QLatin1String("uint32") || value == QLatin1String("time"))
		return QStringLiteral("dword");
	if (value == QLatin1String("real") || value == QLatin1String("float"))
		return QStringLiteral("real");
	return value;
}

void addMessage(PlcIoImportRow *row, const QString &message)
{
	if (!row->messages.contains(message))
		row->messages << message;
}

struct FoundDevice {
	const PlcStation *station = nullptr;
	const PlcDevice *device = nullptr;
	const PlcModule *module = nullptr;
	const PlcChannel *channel = nullptr;
};

FoundDevice findExisting(const PlcManager &manager,
						 const PlcIoImportRow &row,
						 PlcIoMatchKey key)
{
	FoundDevice result;
	if (key == PlcIoMatchKey::Tag || key == PlcIoMatchKey::Address) {
		const QString wanted = key == PlcIoMatchKey::Tag
				? row.channel.tag.trimmed() : row.channel.address.trimmed();
		if (wanted.isEmpty())
			return result;
		for (const PlcStation &station : manager.stations)
			for (const PlcDevice &device : station.devices)
				for (const PlcModule &module : device.modules)
					for (const PlcChannel &channel : module.channels) {
						const QString value = key == PlcIoMatchKey::Tag
								? channel.tag.trimmed() : channel.address.trimmed();
						if (value != wanted)
							continue;
						if (result.channel) {
							result.device = nullptr;
							result.station = nullptr;
							result.module = nullptr;
							result.channel = nullptr;
							return result;
						}
						result.station = &station;
						result.device = &device;
						result.module = &module;
						result.channel = &channel;
					}
		return result;
	}
	for (const PlcStation &station : manager.stations) {
		if (row.station_name.isEmpty()
				|| station.name.trimmed() != row.station_name)
			continue;
		result.station = &station;
		for (const PlcDevice &device : station.devices) {
			if (row.device_name.isEmpty()
					|| (device.name.trimmed() != row.device_name
						&& device.effectiveLabel().trimmed() != row.device_name))
				continue;
			result.device = &device;
			for (const PlcModule &module : device.modules) {
				const bool match = !row.module_position.isEmpty()
						? module.position.trimmed() == row.module_position
						: (!row.module_name.isEmpty()
						   && module.name.trimmed() == row.module_name);
				if (!match)
					continue;
				result.module = &module;
				for (const PlcChannel &channel : module.channels) {
					if (channel.number == row.channel.number) {
						result.channel = &channel;
						return result;
					}
				}
				return result;
			}
			return result;
		}
		return result;
	}
	return result;
}

PlcChannel mergeChannel(const PlcChannel &existing, const PlcChannel &imported,
						PlcIoConflictPolicy policy)
{
	if (policy == PlcIoConflictPolicy::SkipExisting)
		return existing;
	PlcChannel merged = existing;
	const bool fill_only = policy == PlcIoConflictPolicy::FillEmptyOnly;
	const auto take = [fill_only](QString &target, const QString &value) {
		if (value.isEmpty())
			return;
		if (fill_only && !target.trimmed().isEmpty())
			return;
		target = value;
	};
	take(merged.io_type, imported.io_type);
	take(merged.signal_kind, imported.signal_kind);
	take(merged.data_type, imported.data_type);
	if (!imported.address.isEmpty()
			&& (!fill_only || merged.address.trimmed().isEmpty())) {
		merged.address = imported.address;
		merged.address_offset = imported.address_offset;
		merged.address_length = imported.address_length;
	}
	take(merged.tag, imported.tag);
	take(merged.function_text, imported.function_text);
	take(merged.comment, imported.comment);
	take(merged.status, imported.status);
	take(merged.unit, imported.unit);
	return merged;
}

PlcStation *mutableStation(PlcManager &manager, const QString &name)
{
	for (PlcStation &station : manager.stations)
		if (station.name == name)
			return &station;
	return nullptr;
}

PlcDevice *mutableDevice(PlcManager &manager, PlcStation *station,
						 const QString &name)
{
	if (!station)
		return nullptr;
	for (PlcDevice &device : station->devices)
		if (device.name == name || device.effectiveLabel() == name)
			return &device;
	return nullptr;
}

PlcModule *mutableModule(PlcDevice *device, const PlcIoImportRow &row)
{
	if (!device)
		return nullptr;
	for (PlcModule &module : device->modules) {
		if (!row.module_position.isEmpty()) {
			if (module.position.trimmed() == row.module_position)
				return &module;
		} else if (!row.module_name.isEmpty()
				   && module.name.trimmed() == row.module_name) {
			return &module;
		}
	}
	return nullptr;
}

PlcChannel *mutableChannel(PlcManager &manager, const QUuid &uuid)
{
	for (PlcStation &station : manager.stations)
		for (PlcDevice &device : station.devices)
			for (PlcModule &module : device.modules)
				for (PlcChannel &channel : module.channels)
					if (channel.uuid == uuid)
						return &channel;
	return nullptr;
}

QString nextModulePosition(const PlcDevice &device)
{
	int highest = 0;
	for (const PlcModule &module : device.modules) {
		bool ok = false;
		const int position = module.position.toInt(&ok);
		if (ok)
			highest = qMax(highest, position);
	}
	return QString::number(highest + 1);
}

QUuid ensureTerminal(PlcModule &module, const QString &terminal_text,
					 const PlcChannel &channel)
{
	if (terminal_text.isEmpty())
		return QUuid();
	for (const PlcTerminal &terminal : module.terminals)
		if (terminal.displayText() == terminal_text || terminal.name == terminal_text)
			return terminal.uuid;
	PlcTerminal terminal;
	terminal.uuid = QUuid::createUuid();
	terminal.number = QString::number(channel.number);
	terminal.name = terminal_text;
	terminal.kind = QStringLiteral("io");
	module.terminals.append(terminal);
	return terminal.uuid;
}

PlcStation *mutableStationByUuid(PlcManager &manager, const QUuid &uuid)
{
	for (PlcStation &station : manager.stations)
		if (station.uuid == uuid)
			return &station;
	return nullptr;
}

bool applyStationFields(PlcStation &station, const PlcIoImportRow &row)
{
	bool changed = false;
	const auto set = [&changed](QString &target, const QString &value) {
		if (!value.isEmpty() && target != value) {
			target = value;
			changed = true;
		}
	};
	set(station.plant, row.plant);
	set(station.location, row.location);
	set(station.higher_plant, row.higher_plant);
	set(station.higher_location, row.higher_location);
	return changed;
}

bool isExcelDateFormat(int num_fmt_id, const QString &format_code)
{
	if ((num_fmt_id >= 14 && num_fmt_id <= 22)
			|| (num_fmt_id >= 27 && num_fmt_id <= 36)
			|| (num_fmt_id >= 45 && num_fmt_id <= 47)
			|| (num_fmt_id >= 50 && num_fmt_id <= 58))
		return true;
	QString code = format_code;
	code.remove(QRegularExpression(
			QStringLiteral("\"[^\"]*\"|\\[[^\\]]*\\]|\\\\.")));
	code = code.toLower();
	return code.contains(QLatin1Char('y'))
			|| code.contains(QLatin1Char('d'))
			|| code.contains(QLatin1Char('h'))
			|| code.contains(QLatin1Char('s'))
			|| code.contains(QLatin1Char('m'));
}

QString excelDateText(const QString &raw, bool date_1904)
{
	bool ok = false;
	const double serial = raw.toDouble(&ok);
	if (!ok || serial < 0.0)
		return raw;
	qint64 days = qint64(std::floor(serial));
	if (days >= 60 && !date_1904)
		--days;
	const QDate base = date_1904 ? QDate(1904, 1, 1)
								 : QDate(1899, 12, 31);
	const QDate date = base.addDays(days);
	if (!date.isValid())
		return raw;
	qint64 seconds = qRound((serial - std::floor(serial)) * 86400.0);
	if (seconds >= 86400)
		seconds %= 86400;
	if (seconds == 0)
		return date.toString(Qt::ISODate);
	const int hour = int(seconds / 3600);
	const int minute = int((seconds % 3600) / 60);
	const int second = int(seconds % 60);
	return QStringLiteral("%1 %2:%3:%4")
			.arg(date.toString(Qt::ISODate))
			.arg(hour, 2, 10, QLatin1Char('0'))
			.arg(minute, 2, 10, QLatin1Char('0'))
			.arg(second, 2, 10, QLatin1Char('0'));
}

bool applyFieldDevice(PlcManager &manager, const QUuid &channel_uuid,
					  const QString &field_device)
{
	if (field_device.isEmpty() || channel_uuid.isNull())
		return false;
	for (PlcTargetRef &ref : manager.target_refs) {
		if (ref.channel_uuid != channel_uuid
				|| ref.role != QLatin1String("field_device"))
			continue;
		if (ref.comment == field_device)
			return false;
		ref.comment = field_device;
		return true;
	}
	PlcTargetRef ref;
	ref.uuid = QUuid::createUuid();
	ref.channel_uuid = channel_uuid;
	ref.role = QStringLiteral("field_device");
	ref.comment = field_device;
	manager.target_refs.append(ref);
	return true;
}

} // namespace

QStringList PlcIoImport::targetFields()
{
	return {QStringLiteral("station"), QStringLiteral("plant"),
			QStringLiteral("location"), QStringLiteral("higher_plant"),
			QStringLiteral("higher_location"), QStringLiteral("device"),
			QStringLiteral("slot"), QStringLiteral("module"),
			QStringLiteral("type"), QStringLiteral("order_number"),
			QStringLiteral("channel"), QStringLiteral("io_type"),
			QStringLiteral("signal_kind"), QStringLiteral("data_type"),
			QStringLiteral("address"), QStringLiteral("tag"),
			QStringLiteral("function_text"), QStringLiteral("comment"),
			QStringLiteral("terminal"), QStringLiteral("status"),
			QStringLiteral("unit"), QStringLiteral("field_device")};
}

QString PlcIoImport::targetFieldLabel(const QString &key)
{
	if (key == QLatin1String("station")) return tr("Station");
	if (key == QLatin1String("plant")) return tr("Plant");
	if (key == QLatin1String("location")) return tr("Location");
	if (key == QLatin1String("higher_plant")) return tr("Higher plant");
	if (key == QLatin1String("higher_location")) return tr("Higher location");
	if (key == QLatin1String("device")) return tr("Device / CPU");
	if (key == QLatin1String("slot")) return tr("Slot / Rack");
	if (key == QLatin1String("module")) return tr("Module");
	if (key == QLatin1String("type")) return tr("Module type");
	if (key == QLatin1String("order_number")) return tr("Order number");
	if (key == QLatin1String("channel")) return tr("Channel number");
	if (key == QLatin1String("io_type")) return tr("Direction / IO type");
	if (key == QLatin1String("signal_kind")) return tr("Signal kind");
	if (key == QLatin1String("data_type")) return tr("Data type");
	if (key == QLatin1String("address")) return tr("Address");
	if (key == QLatin1String("tag")) return tr("Tag");
	if (key == QLatin1String("function_text")) return tr("Function text");
	if (key == QLatin1String("comment")) return tr("Comment");
	if (key == QLatin1String("terminal")) return tr("Terminal");
	if (key == QLatin1String("status")) return tr("Status");
	if (key == QLatin1String("unit")) return tr("Unit");
	if (key == QLatin1String("field_device")) return tr("Field device");
	return key;
}

bool PlcIoImport::readFile(const QString &path, const QString &sheet_name,
						   const QString &csv_delimiter,
						   PlcTableData *data, QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, tr("No import result."));
	if (path.endsWith(QStringLiteral(".xls"), Qt::CaseInsensitive))
		return setError(error, tr("Old .xls files are not supported; please use .xlsx."));
	if (path.endsWith(QStringLiteral(".xlsx"), Qt::CaseInsensitive)) {
		if (!readXlsxFile(path, sheet_name, data, error))
			return false;
	} else {
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly))
			return setError(error, file.errorString());
		if (!readCsvBytes(file.readAll(), csv_delimiter, data, error))
			return false;
	}
	data->source_path = path;
	return true;
}

bool PlcIoImport::readCsvBytes(const QByteArray &bytes, const QString &delimiter,
							   PlcTableData *data, QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, tr("No import result."));
	data->headers.clear();
	data->rows.clear();
	data->row_numbers.clear();
	data->warnings.clear();
	QString decode_error;
	QString text = decodeText(bytes, &decode_error);
	if (!decode_error.isEmpty())
		return setError(error, decode_error);
	if (text.isEmpty())
		return setError(error, tr("The file is empty."));
	text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
	text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
	QChar sep;
	if (delimiter.trimmed().isEmpty()) {
		sep = csvDelimiter(text);
	} else {
		const QString trimmed = delimiter.trimmed();
		if (trimmed == QLatin1String("\\t") || trimmed.compare(QStringLiteral("tab"), Qt::CaseInsensitive) == 0)
			sep = QLatin1Char('\t');
		else
			sep = trimmed.at(0);
	}
	data->delimiter = QString(sep);

	QList<QStringList> all_rows;
	QList<int> line_numbers;
	QStringList row;
	QString field;
	bool quoted = false;
	bool field_start = true;
	bool row_started = false;
	int line = 1;
	int row_start_line = 1;
	for (int i = 0 ; i < text.size() ; ++i) {
		const QChar c = text.at(i);
		if (quoted) {
			if (c == QLatin1Char('"')) {
				if (i + 1 < text.size() && text.at(i + 1) == QLatin1Char('"')) {
					field += QLatin1Char('"');
					++i;
				} else {
					quoted = false;
				}
			} else {
				if (c == QLatin1Char('\n'))
					++line;
				field += c;
			}
			continue;
		}
		if (c == QLatin1Char('"') && field_start) {
			quoted = true;
			field_start = false;
			row_started = true;
		} else if (c == sep) {
			row << field.trimmed();
			field.clear();
			field_start = true;
			row_started = true;
		} else if (c == QLatin1Char('\n')) {
			row << field.trimmed();
			all_rows << row;
			line_numbers << row_start_line;
			row.clear();
			field.clear();
			field_start = true;
			row_started = false;
			++line;
			row_start_line = line;
		} else {
			field += c;
			field_start = false;
			row_started = true;
		}
	}
	if (quoted) {
		data->warnings << tr("Unclosed quote in the last row.");
	}
	if (row_started) {
		row << field.trimmed();
		all_rows << row;
		line_numbers << row_start_line;
	}

	int header_index = -1;
	for (int i = 0 ; i < all_rows.size() ; ++i) {
		bool any = false;
		for (const QString &cell : all_rows.at(i))
			if (!cell.isEmpty()) {
				any = true;
				break;
			}
		if (any) {
			header_index = i;
			break;
		}
	}
	if (header_index < 0)
		return setError(error, tr("No table row found."));
	data->headers = all_rows.at(header_index);
	while (!data->headers.isEmpty() && data->headers.last().isEmpty())
		data->headers.removeLast();
	for (int i = header_index + 1 ; i < all_rows.size() ; ++i) {
		QStringList cells = all_rows.at(i);
		bool any = false;
		for (const QString &cell : cells)
			if (!cell.isEmpty()) {
				any = true;
				break;
			}
		if (!any)
			continue;
		while (!cells.isEmpty() && cells.size() > data->headers.size()
			   && cells.last().isEmpty())
			cells.removeLast();
		while (cells.size() < data->headers.size())
			cells << QString();
		data->rows << cells;
		data->row_numbers << line_numbers.at(i);
	}
	return true;
}

bool PlcIoImport::readXlsxFile(const QString &path, const QString &sheet_name,
							   PlcTableData *data, QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, tr("No import result."));
	data->headers.clear();
	data->rows.clear();
	data->row_numbers.clear();
	data->warnings.clear();
	QList<QetZip::Entry> entries;
	if (!QetZip::read(path, &entries, error))
		return false;
	QHash<QString, QByteArray> files;
	for (const QetZip::Entry &entry : entries) {
		QString name = entry.name;
		while (name.startsWith(QLatin1Char('/')))
			name.remove(0, 1);
		files.insert(name, entry.data);
	}
	if (!files.contains(QStringLiteral("xl/workbook.xml")))
		return setError(error, tr("No xl/workbook.xml found in the workbook."));

	QStringList sheet_names;
	QHash<QString, QString> sheet_targets;
	QHash<QString, QString> rel_targets;
	const QByteArray rels = files.value(QStringLiteral("xl/_rels/workbook.xml.rels"));
	if (!rels.isEmpty()) {
		QXmlStreamReader xml(rels);
		while (!xml.atEnd()) {
			xml.readNext();
			if (!xml.isStartElement() || xml.name() != QLatin1String("Relationship"))
				continue;
			const QString id = xml.attributes().value(QStringLiteral("Id")).toString();
			const QString target = xml.attributes().value(QStringLiteral("Target")).toString();
			if (!id.isEmpty() && !target.isEmpty())
				rel_targets.insert(id, target);
		}
		if (xml.hasError())
			return setError(error, tr("Could not read xl/_rels/workbook.xml.rels."));
	}
	bool date_1904 = false;
	{
		QXmlStreamReader xml(files.value(QStringLiteral("xl/workbook.xml")));
		while (!xml.atEnd()) {
			xml.readNext();
			if (!xml.isStartElement())
				continue;
			if (xml.name() == QLatin1String("workbookPr")) {
				const QString flag = xml.attributes().value(
							QStringLiteral("date1904")).toString().toLower();
				date_1904 = flag == QLatin1String("1") || flag == QLatin1String("true");
				continue;
			}
			if (xml.name() != QLatin1String("sheet"))
				continue;
			const QString name = xml.attributes().value(QStringLiteral("name")).toString();
			QString rel_id;
			for (const QXmlStreamAttribute &attribute : xml.attributes())
				if (attribute.name() == QLatin1String("id")
						&& !attribute.namespaceUri().isEmpty()) {
					rel_id = attribute.value().toString();
					break;
				}
			if (rel_id.isEmpty())
				rel_id = xml.attributes().value(QStringLiteral("id")).toString();
			QString target = rel_targets.value(rel_id);
			if (target.startsWith(QLatin1Char('/')))
				target.remove(0, 1);
			else if (!target.isEmpty())
				target = QDir::cleanPath(QStringLiteral("xl/") + target);
			sheet_names << name;
			sheet_targets.insert(name, target);
		}
		if (xml.hasError())
			return setError(error, tr("Could not read xl/workbook.xml."));
	}
	if (sheet_names.isEmpty())
		return setError(error, tr("The workbook contains no worksheet."));
	QString chosen = sheet_name;
	if (chosen.isEmpty())
		chosen = sheet_names.first();
	if (!sheet_targets.contains(chosen))
		return setError(error, tr("Worksheet '%1' not found.").arg(chosen));
	QString sheet_path = sheet_targets.value(chosen);
	if (sheet_path.isEmpty() || !files.contains(sheet_path))
		return setError(error, tr("Worksheet '%1' is missing from the file.").arg(chosen));
	data->sheet_name = chosen;

	QStringList shared_strings;
	const QByteArray shared_xml = files.value(QStringLiteral("xl/sharedStrings.xml"));
	if (!shared_xml.isEmpty()) {
		QXmlStreamReader xml(shared_xml);
		QString current;
		bool in_si = false;
		while (!xml.atEnd()) {
			xml.readNext();
			if (xml.isStartElement()) {
				if (xml.name() == QLatin1String("si")) {
					current.clear();
					in_si = true;
				} else if (in_si && xml.name() == QLatin1String("t")) {
					current += xml.readElementText();
				}
			} else if (xml.isEndElement() && xml.name() == QLatin1String("si")) {
				shared_strings << current;
				in_si = false;
			}
		}
		if (xml.hasError())
			return setError(error, tr("Could not read xl/sharedStrings.xml."));
	}

	QHash<int, QString> custom_formats;
	QList<int> cell_style_formats;
	const QByteArray styles_xml = files.value(QStringLiteral("xl/styles.xml"));
	if (!styles_xml.isEmpty()) {
		QXmlStreamReader xml(styles_xml);
		while (!xml.atEnd()) {
			xml.readNext();
			if (!xml.isStartElement())
				continue;
			if (xml.name() == QLatin1String("numFmt")) {
				bool ok = false;
				const int id = xml.attributes().value(
							QStringLiteral("numFmtId")).toString().toInt(&ok);
				if (ok)
					custom_formats.insert(id, xml.attributes().value(
								QStringLiteral("formatCode")).toString());
			} else if (xml.name() == QLatin1String("xf")
					   && xml.attributes().hasAttribute(QStringLiteral("numFmtId"))) {
				bool ok = false;
				const int id = xml.attributes().value(
							QStringLiteral("numFmtId")).toString().toInt(&ok);
				if (ok)
					cell_style_formats << id;
			}
		}
	}
	const auto is_date_style = [&custom_formats, &cell_style_formats](int style) {
		if (style < 0 || style >= cell_style_formats.size())
			return false;
		const int id = cell_style_formats.at(style);
		return isExcelDateFormat(id, custom_formats.value(id));
	};

	QMap<int, QMap<int, QString>> matrix;
	{
		QXmlStreamReader xml(files.value(sheet_path));
		int current_row = 0;
		int current_col = -1;
		int last_col = -1;
		int cell_style = -1;
		QString cell_type;
		QString cell_value;
		QString inline_value;
		while (!xml.atEnd()) {
			xml.readNext();
			if (xml.isStartElement()) {
				if (xml.name() == QLatin1String("row")) {
					bool ok = false;
					const int row_ref = xml.attributes().value(QStringLiteral("r"))
							.toString().toInt(&ok);
					current_row = ok && row_ref > 0 ? row_ref : current_row + 1;
					last_col = -1;
				} else if (xml.name() == QLatin1String("c")) {
					const QString ref = xml.attributes().value(QStringLiteral("r")).toString();
					int col = 0;
					bool letters = false;
					for (const QChar c : ref) {
						if (c.isLetter()) {
							col = col * 26 + (c.toUpper().unicode() - 'A' + 1);
							letters = true;
						} else {
							break;
						}
					}
					current_col = letters ? qMax(0, col - 1) : last_col + 1;
					last_col = current_col;
					cell_type = xml.attributes().value(QStringLiteral("t")).toString();
					bool style_ok = false;
					cell_style = xml.attributes().value(QStringLiteral("s"))
							.toString().toInt(&style_ok);
					if (!style_ok)
						cell_style = -1;
					cell_value.clear();
					inline_value.clear();
				} else if (xml.name() == QLatin1String("v")) {
					cell_value = xml.readElementText();
				} else if (xml.name() == QLatin1String("t")) {
					inline_value += xml.readElementText();
				}
			} else if (xml.isEndElement() && xml.name() == QLatin1String("c")) {
				QString value;
				if (cell_type == QLatin1String("s")) {
					bool ok = false;
					const int index = cell_value.toInt(&ok);
					if (ok && index >= 0 && index < shared_strings.size())
						value = shared_strings.at(index);
				} else if (cell_type == QLatin1String("inlineStr")
						   || cell_type == QLatin1String("str")) {
					value = cell_type == QLatin1String("inlineStr")
							? inline_value : cell_value;
				} else if (cell_type == QLatin1String("b")) {
					value = cell_value == QLatin1String("1")
							? QStringLiteral("TRUE") : QStringLiteral("FALSE");
				} else if (cell_type.isEmpty() || cell_type == QLatin1String("n")) {
					value = is_date_style(cell_style)
							? excelDateText(cell_value, date_1904) : cell_value;
				} else {
					value = cell_value;
				}
				if (!value.isEmpty() && current_col >= 0)
					matrix[current_row][current_col] = value;
			}
		}
		if (xml.hasError())
			return setError(error, tr("Could not read worksheet '%1'.")
							.arg(chosen));
	}

	int header_row = -1;
	for (auto it = matrix.cbegin() ; it != matrix.cend() ; ++it) {
		bool any = false;
		for (const QString &value : it.value())
			if (!value.trimmed().isEmpty()) {
				any = true;
				break;
			}
		if (any) {
			header_row = it.key();
			break;
		}
	}
	if (header_row < 0)
		return setError(error, tr("The worksheet is empty."));
	const QMap<int, QString> header_cells = matrix.value(header_row);
	int max_col = 0;
	for (auto it = header_cells.cbegin() ; it != header_cells.cend() ; ++it)
		max_col = qMax(max_col, it.key());
	int last_nonempty = -1;
	for (int col = 0 ; col <= max_col ; ++col)
		if (!header_cells.value(col).trimmed().isEmpty())
			last_nonempty = col;
	if (last_nonempty < 0)
		return setError(error, tr("No header row found."));
	for (int col = 0 ; col <= last_nonempty ; ++col)
		data->headers << header_cells.value(col).trimmed();
	const int width = data->headers.size();
	for (auto it = matrix.cbegin() ; it != matrix.cend() ; ++it) {
		if (it.key() <= header_row)
			continue;
		QStringList cells;
		bool any = false;
		for (int col = 0 ; col < width ; ++col) {
			const QString value = it.value().value(col);
			cells << value;
			if (!value.trimmed().isEmpty())
				any = true;
		}
		if (!any)
			continue;
		data->rows << cells;
		data->row_numbers << it.key();
	}
	return true;
}

bool PlcIoImport::xlsxSheetNames(const QString &path, QStringList *names,
								  QString *error)
{
	if (error)
		error->clear();
	if (!names)
		return setError(error, tr("No result list."));
	names->clear();
	QList<QetZip::Entry> entries;
	if (!QetZip::read(path, &entries, error))
		return false;
	QByteArray workbook;
	for (const QetZip::Entry &entry : entries) {
		QString name = entry.name;
		while (name.startsWith(QLatin1Char('/')))
			name.remove(0, 1);
		if (name == QLatin1String("xl/workbook.xml")) {
			workbook = entry.data;
			break;
		}
	}
	if (workbook.isEmpty())
		return setError(error, tr("No xl/workbook.xml found in the workbook."));
	QXmlStreamReader xml(workbook);
	while (!xml.atEnd()) {
		xml.readNext();
		if (xml.isStartElement() && xml.name() == QLatin1String("sheet")) {
			const QString name = xml.attributes().value(
						QStringLiteral("name")).toString();
			if (!name.isEmpty())
				*names << name;
		}
	}
	if (xml.hasError())
		return setError(error, tr("Could not read xl/workbook.xml."));
	if (names->isEmpty())
		return setError(error, tr("The workbook contains no worksheet."));
	return true;
}

QStringList PlcIoImport::profileNames()
{
	QSettings settings;
	QStringList result;
	settings.beginGroup(QStringLiteral("plc_io_import/profiles"));
	const QStringList groups = settings.childGroups();
	for (const QString &group : groups) {
		const QString name = settings.value(
					group + QStringLiteral("/name")).toString();
		if (!name.isEmpty())
			result << name;
	}
	settings.endGroup();
	result.sort(Qt::CaseInsensitive);
	return result;
}

bool PlcIoImport::saveProfile(const QString &name,
							  const PlcIoImportOptions &options,
							  QString *error)
{
	const QString trimmed = name.trimmed();
	if (trimmed.isEmpty())
		return setError(error, tr("Profile name is empty."));
	QSettings settings;
	const QString base = QStringLiteral("plc_io_import/profiles/")
			+ profileKey(trimmed);
	settings.remove(base);
	settings.beginGroup(base);
	settings.setValue(QStringLiteral("name"), trimmed);
	settings.setValue(QStringLiteral("match_key"), int(options.match_key));
	settings.setValue(QStringLiteral("conflict_policy"),
					  int(options.conflict_policy));
	settings.setValue(QStringLiteral("address_scheme"),
					  options.address_scheme);
	settings.setValue(QStringLiteral("create_missing"), options.create_missing);
	settings.setValue(QStringLiteral("default_station"), options.default_station);
	settings.setValue(QStringLiteral("default_device"), options.default_device);
	settings.setValue(QStringLiteral("default_module"), options.default_module);
	settings.beginGroup(QStringLiteral("column_map"));
	for (auto it = options.column_map.cbegin() ;
		 it != options.column_map.cend() ; ++it)
		settings.setValue(it.key(), it.value());
	settings.endGroup();
	settings.endGroup();
	settings.sync();
	if (error)
		error->clear();
	return true;
}

bool PlcIoImport::loadProfile(const QString &name,
							  PlcIoImportOptions *options, QString *error)
{
	if (error)
		error->clear();
	if (!options)
		return setError(error, tr("No profile result."));
	QSettings settings;
	const QString base = QStringLiteral("plc_io_import/profiles/")
			+ profileKey(name);
	if (!settings.contains(base + QStringLiteral("/name")))
		return setError(error, tr("Profile '%1' not found.").arg(name));
	settings.beginGroup(base);
	PlcIoImportOptions result;
	result.match_key = static_cast<PlcIoMatchKey>(
				settings.value(QStringLiteral("match_key"), 0).toInt());
	result.conflict_policy = static_cast<PlcIoConflictPolicy>(
				settings.value(QStringLiteral("conflict_policy"), 0).toInt());
	result.address_scheme = settings.value(QStringLiteral("address_scheme")).toString();
	result.create_missing = settings.value(QStringLiteral("create_missing"), true).toBool();
	result.default_station = settings.value(QStringLiteral("default_station"),
											 QStringLiteral("Station_1")).toString();
	result.default_device = settings.value(QStringLiteral("default_device"),
										   QStringLiteral("Device_1")).toString();
	result.default_module = settings.value(QStringLiteral("default_module"),
										   QStringLiteral("Module")).toString();
	settings.beginGroup(QStringLiteral("column_map"));
	for (const QString &key : settings.childKeys())
		result.column_map.insert(key, settings.value(key).toInt());
	settings.endGroup();
	settings.endGroup();
	*options = result;
	return true;
}

bool PlcIoImport::removeProfile(const QString &name, QString *error)
{
	if (error)
		error->clear();
	QSettings settings;
	const QString base = QStringLiteral("plc_io_import/profiles/")
			+ profileKey(name);
	if (!settings.contains(base + QStringLiteral("/name")))
		return setError(error, tr("Profile '%1' not found.").arg(name));
	settings.remove(base);
	settings.sync();
	return true;
}

QString PlcIoImport::lastDirectory()
{
	return QSettings().value(QStringLiteral("plc_io_import/last_directory"))
			.toString();
}

void PlcIoImport::setLastDirectory(const QString &directory)
{
	QSettings settings;
	settings.setValue(QStringLiteral("plc_io_import/last_directory"), directory);
	settings.sync();
}

QHash<QString, int> PlcIoImport::detectColumnMapping(const QStringList &headers)
{
	struct Alias { const char *alias; const char *target; };
	static const Alias aliases[] = {
		{"station", "station"}, {"anlage", "station"}, {"plc", "station"},
		{"plant", "plant"}, {"werk", "plant"},
		{"location", "location"}, {"ort", "location"},
		{"standort", "location"},
		{"higher plant", "higher_plant"}, {"oberanlage", "higher_plant"},
		{"higher location", "higher_location"},
		{"oberort", "higher_location"},
		{"cpu", "device"}, {"device", "device"}, {"geraet", "device"},
		{"gerät", "device"}, {"gerat", "device"},
		{"device name", "device"}, {"cpu name", "device"},
		{"bmk", "device"}, {"betriebsmittelkennzeichen", "device"},
		{"device tag", "device"}, {"device label", "device"},
		{"slot", "slot"}, {"steckplatz", "slot"}, {"position", "slot"},
		{"rack", "slot"}, {"rack slot", "slot"}, {"einschub", "slot"},
		{"module", "module"}, {"modul", "module"}, {"module name", "module"},
		{"modulname", "module"}, {"card", "module"}, {"karte", "module"},
		{"baugruppe", "module"}, {"module card", "module"},
		{"type", "type"}, {"typ", "type"}, {"modultyp", "type"},
		{"order number", "order_number"}, {"bestellnummer", "order_number"},
		{"ordernumber", "order_number"}, {"part number", "order_number"},
		{"channel", "channel"}, {"kanal", "channel"},
		{"channel number", "channel"}, {"kanalnummer", "channel"},
		{"kanal nr", "channel"}, {"channel nr", "channel"}, {"nr", "channel"},
		{"io type", "io_type"}, {"io", "io_type"}, {"richtung", "io_type"},
		{"direction", "io_type"}, {"kanaltyp", "io_type"},
		{"signal", "signal_kind"}, {"signal kind", "signal_kind"},
		{"signalart", "signal_kind"}, {"signal type", "signal_kind"},
		{"data type", "data_type"}, {"datatype", "data_type"},
		{"datentyp", "data_type"}, {"werttyp", "data_type"},
		{"address", "address"}, {"adresse", "address"}, {"adr", "address"},
		{"plc address", "address"}, {"plc adresse", "address"},
		{"plcadresse", "address"}, {"e/a adresse", "address"},
		{"ea adresse", "address"}, {"plc anschrift", "address"},
		{"tag", "tag"}, {"symbol", "tag"}, {"bezeichnung", "tag"},
		{"tag name", "tag"}, {"variable", "tag"},
		{"symbolname", "tag"}, {"symbol name", "tag"}, {"signalname", "tag"},
		{"function", "function_text"}, {"funktion", "function_text"},
		{"function text", "function_text"}, {"funktionstext", "function_text"},
		{"comment", "comment"}, {"kommentar", "comment"},
		{"bemerkung", "comment"}, {"description", "comment"},
		{"terminal", "terminal"}, {"klemme", "terminal"},
		{"anschluss", "terminal"}, {"pin", "terminal"},
		{"klemmstelle", "terminal"}, {"anschlusspunkt", "terminal"}, {"klemmenbezeichnung", "terminal"},
		{"status", "status"}, {"zustand", "status"},
		{"unit", "unit"}, {"einheit", "unit"}, {"masseinheit", "unit"},
		{"field device", "field_device"}, {"fielddevice", "field_device"},
		{"feldgerät", "field_device"}, {"feldgeraet", "field_device"},
		{"felddevice", "field_device"}, {"instrument", "field_device"}
	};
	QHash<QString, int> mapping;
	const QStringList normalized = normalizedHeaders(headers);
	for (int i = 0 ; i < normalized.size() ; ++i) {
		for (const Alias &entry : aliases) {
			const QString alias = normalizedHeaders(
						{QString::fromUtf8(entry.alias)}).value(0);
			if (normalized.at(i) == alias
					&& !mapping.contains(QString::fromLatin1(entry.target))) {
				mapping.insert(QString::fromLatin1(entry.target), i);
				break;
			}
		}
	}
	return mapping;
}

PlcIoImportPreview PlcIoImport::preview(
		const PlcManager &manager, const PlcTableData &data,
		const PlcIoImportOptions &options)
{
	PlcIoImportPreview preview;
	QHash<QString, QUuid> tag_owners;
	QHash<QString, QUuid> address_owners;
	const auto owner_key_for = [&manager](const PlcDevice &device) {
		return PlcAddressing::addressOwnerUuid(manager, device).toString();
	};
	const auto tag_scope_key = [](const QString &owner_key) {
		return PlcAddressing::tagScope() == PlcTagScope::Project
				? QStringLiteral("project") : owner_key;
	};
	for (const PlcStation &station : manager.stations)
		for (const PlcDevice &device : station.devices) {
			const QString owner_key = owner_key_for(device);
			for (const PlcModule &module : device.modules)
				for (const PlcChannel &channel : module.channels) {
					const QString tag = channel.tag.trimmed();
					const QString address = channel.address.trimmed();
					if (!tag.isEmpty())
						tag_owners.insert(tag_scope_key(owner_key)
										  + QLatin1Char('\n') + tag, channel.uuid);
					if (!address.isEmpty())
						address_owners.insert(owner_key + QLatin1Char('\n')
											  + address, channel.uuid);
				}
		}
	const QString scheme_id = options.address_scheme.trimmed().isEmpty()
			? PlcAddressing::defaultSchemeId() : options.address_scheme.trimmed();
	const bool scheme_ok = PlcAddressing::isSupportedScheme(scheme_id);
	const auto merge_text = [&options](const QString &existing,
									   const QString &imported) {
		if (imported.isEmpty())
			return existing;
		if (options.conflict_policy == PlcIoConflictPolicy::SkipExisting)
			return existing;
		if (options.conflict_policy == PlcIoConflictPolicy::FillEmptyOnly
				&& !existing.trimmed().isEmpty())
			return existing;
		return imported;
	};
	QSet<QString> file_tags;
	QSet<QString> file_addresses;
	QSet<QString> file_channels;

	for (int i = 0 ; i < data.rows.size() ; ++i) {
		const QStringList &cells = data.rows.at(i);
		PlcIoImportRow row;
		row.state = PlcIoImportState::Unchanged;
		row.source_row = data.row_numbers.value(i, i + 2);
		row.station_name = cellFor(cells, options, QStringLiteral("station"));
		if (row.station_name.isEmpty())
			row.station_name = options.default_station;
		row.plant = cellFor(cells, options, QStringLiteral("plant"));
		row.location = cellFor(cells, options, QStringLiteral("location"));
		row.higher_plant = cellFor(cells, options, QStringLiteral("higher_plant"));
		row.higher_location = cellFor(cells, options, QStringLiteral("higher_location"));
		row.device_name = cellFor(cells, options, QStringLiteral("device"));
		if (row.device_name.isEmpty())
			row.device_name = options.default_device;
		row.module_position = cellFor(cells, options, QStringLiteral("slot"));
		row.module_name = cellFor(cells, options, QStringLiteral("module"));
		if (row.module_name.isEmpty())
			row.module_name = options.default_module;
		row.module_type = cellFor(cells, options, QStringLiteral("type"));
		row.module_order_number = cellFor(cells, options,
										 QStringLiteral("order_number"));
		row.terminal_text = cellFor(cells, options, QStringLiteral("terminal"));
		row.field_device = cellFor(cells, options, QStringLiteral("field_device"));
		const QString channel_number_text =
				cellFor(cells, options, QStringLiteral("channel"));
		bool number_ok = false;
		const int channel_number = channel_number_text.toInt(&number_ok);
		if (!number_ok || channel_number < 0) {
			row.state = PlcIoImportState::Error;
			addMessage(&row, tr("Channel number '%1' is invalid.")
					   .arg(channel_number_text));
			++preview.error_count;
			preview.rows << row;
			continue;
		}
		PlcChannel channel;
		channel.number = channel_number;
		QString io_raw = cellFor(cells, options, QStringLiteral("io_type"));
		if (io_raw.trimmed().isEmpty()) {
			QString address = cellFor(cells, options, QStringLiteral("address")).trimmed();
			if (address.startsWith(QLatin1Char('%')))
				address.remove(0, 1);
			const QString upper = address.toUpper();
			if (upper.startsWith(QStringLiteral("PQ"))
					|| upper.startsWith(QLatin1Char('Q'))
					|| upper.startsWith(QLatin1Char('A')))
				io_raw = QStringLiteral("output");
			else if (upper.startsWith(QLatin1Char('M')))
				io_raw = QStringLiteral("memory");
			else if (upper.startsWith(QStringLiteral("PI"))
					 || upper.startsWith(QLatin1Char('I'))
					 || upper.startsWith(QLatin1Char('E'))
					 || upper.startsWith(QStringLiteral("Local:")))
				io_raw = upper.contains(QStringLiteral(":O."))
						? QStringLiteral("output") : QStringLiteral("input");
		}
		const QString signal_raw =
				cellFor(cells, options, QStringLiteral("signal_kind"));
		normalizeIo(&channel.io_type, &channel.signal_kind, io_raw, signal_raw);
		channel.data_type = normalizeDataType(
					cellFor(cells, options, QStringLiteral("data_type")));
		channel.address = cellFor(cells, options, QStringLiteral("address"));
		channel.tag = cellFor(cells, options, QStringLiteral("tag"));
		channel.function_text =
				cellFor(cells, options, QStringLiteral("function_text"));
		channel.comment = cellFor(cells, options, QStringLiteral("comment"));
		channel.status = cellFor(cells, options, QStringLiteral("status"));
		channel.unit = cellFor(cells, options, QStringLiteral("unit"));
		if (channel.io_type.isEmpty()) {
			row.state = PlcIoImportState::Error;
			addMessage(&row, tr("Direction / IO type '%1' is invalid.").arg(io_raw));
		}
		if (!channel.tag.isEmpty()) {
			QString tag_error;
			if (!PlcAddressing::isValidTag(channel.tag, &tag_error)) {
				row.state = PlcIoImportState::Error;
				addMessage(&row, tag_error);
			}
		}
		if (!channel.address.isEmpty()) {
			if (!scheme_ok) {
				row.state = PlcIoImportState::Error;
				addMessage(&row, tr("Unknown address scheme '%1'.").arg(scheme_id));
			} else {
				PlcStructuredAddress parsed;
				QString address_error;
				if (PlcAddressing::parse(channel.address, scheme_id, &parsed,
										 &address_error)) {
					const PlcAddressArea expected =
							PlcAddressing::areaForChannel(channel);
					if (expected != PlcAddressArea::Unknown
							&& parsed.area != expected) {
						addMessage(&row, tr("Address area does not match channel direction."));
					}
					PlcAddressing::applyToChannel(channel, parsed);
				} else {
					addMessage(&row, tr("Address '%1' is not interpreted: %2")
							   .arg(channel.address, address_error));
				}
			}
		}
		row.channel = channel;
		if (row.state == PlcIoImportState::Error) {
			++preview.error_count;
			preview.rows << row;
			continue;
		}

		const FoundDevice found = findExisting(manager, row, options.match_key);
		if (found.channel) {
			row.existing_channel_uuid = found.channel->uuid;
			bool station_changed = false;
			if (found.station) {
				row.existing_station_uuid = found.station->uuid;
				row.plant = merge_text(found.station->plant, row.plant);
				row.location = merge_text(found.station->location, row.location);
				row.higher_plant = merge_text(found.station->higher_plant,
											  row.higher_plant);
				row.higher_location = merge_text(found.station->higher_location,
												 row.higher_location);
				station_changed = row.plant != found.station->plant
						|| row.location != found.station->location
						|| row.higher_plant != found.station->higher_plant
						|| row.higher_location != found.station->higher_location;
			}
			const PlcTargetRef *existing_target = nullptr;
			for (const PlcTargetRef &ref : manager.target_refs)
				if (ref.channel_uuid == found.channel->uuid
						&& ref.role == QLatin1String("field_device")) {
					existing_target = &ref;
					break;
				}
			const QString existing_field_device = existing_target
					? existing_target->comment : QString();
			const QString final_field_device = merge_text(
						existing_field_device, row.field_device);
			const bool target_changed = options.conflict_policy
					!= PlcIoConflictPolicy::SkipExisting
					&& !row.field_device.isEmpty()
					&& final_field_device != existing_field_device;
			row.field_device = final_field_device;
			if (options.conflict_policy == PlcIoConflictPolicy::SkipExisting) {
				row.state = PlcIoImportState::Unchanged;
				row.channel = *found.channel;
				addMessage(&row, tr("Existing channel skipped."));
			} else {
				row.channel = mergeChannel(*found.channel, channel,
										   options.conflict_policy);
				row.channel.uuid = found.channel->uuid;
				const bool channel_changed = row.channel != *found.channel;
				row.state = (channel_changed || station_changed || target_changed)
						? PlcIoImportState::Update
						: PlcIoImportState::Unchanged;
				if (options.conflict_policy == PlcIoConflictPolicy::FillEmptyOnly
						&& row.state == PlcIoImportState::Unchanged)
					addMessage(&row, tr("Existing values kept."));
			}
		} else {
			if (found.station) {
				row.existing_station_uuid = found.station->uuid;
				row.plant = merge_text(found.station->plant, row.plant);
				row.location = merge_text(found.station->location, row.location);
				row.higher_plant = merge_text(found.station->higher_plant,
											  row.higher_plant);
				row.higher_location = merge_text(found.station->higher_location,
												 row.higher_location);
			}
			const bool missing_structure = !found.station
					|| !found.device || !found.module;
			if (missing_structure && !options.create_missing) {
				row.state = PlcIoImportState::Error;
				addMessage(&row, tr("Station, device or module is missing and "
									"creation is disabled."));
			} else {
				row.state = PlcIoImportState::Create;
			}
		}

		if (row.state != PlcIoImportState::Error) {
			QStringList conflicts;
			QString row_owner_key;
			if (found.device) {
				row_owner_key = owner_key_for(*found.device);
			} else {
				for (const PlcStation &station : manager.stations)
					for (const PlcDevice &device : station.devices)
						if (station.name.trimmed() == row.station_name
								&& (device.name.trimmed() == row.device_name
									|| device.effectiveLabel().trimmed()
									   == row.device_name))
							row_owner_key = owner_key_for(device);
				if (row_owner_key.isEmpty())
					row_owner_key = QStringLiteral("new:") + row.station_name
							+ QLatin1Char('/') + row.device_name;
			}
			const QString channel_key = row_owner_key + QLatin1Char('/')
					+ row.module_position + QLatin1Char('/')
					+ QString::number(row.channel.number);
			if (file_channels.contains(channel_key))
				conflicts << tr("Duplicate channel in import file.");
			file_channels.insert(channel_key);
			const QString tag = row.channel.tag.trimmed();
			if (!tag.isEmpty()) {
				const QString tag_key = tag_scope_key(row_owner_key)
						+ QLatin1Char('\n') + tag;
				if (file_tags.contains(tag_key))
					conflicts << tr("Duplicate tag '%1' in import file.").arg(tag);
				file_tags.insert(tag_key);
				const QUuid owner = tag_owners.value(tag_key);
				const bool same = !row.existing_channel_uuid.isNull()
						&& owner == row.existing_channel_uuid;
				if (!owner.isNull() && !same)
					conflicts << tr("Tag '%1' is already used by another channel.").arg(tag);
			}
			const QString address = row.channel.address.trimmed();
			if (!address.isEmpty()) {
				const QString address_key = row_owner_key + QLatin1Char('\n')
						+ address;
				if (file_addresses.contains(address_key))
					conflicts << tr("Duplicate address '%1' in import file.").arg(address);
				file_addresses.insert(address_key);
				const QUuid owner = address_owners.value(address_key);
				const bool same = !row.existing_channel_uuid.isNull()
						&& owner == row.existing_channel_uuid;
				if (!owner.isNull() && !same)
					conflicts << tr("Address '%1' is already used by another channel.").arg(address);
			}
			if (!conflicts.isEmpty()) {
				row.messages << conflicts;
				row.state = PlcIoImportState::Conflict;
			}
		}

		switch (row.state) {
			case PlcIoImportState::Create: ++preview.create_count; break;
			case PlcIoImportState::Update: ++preview.update_count; break;
			case PlcIoImportState::Unchanged: ++preview.unchanged_count; break;
			case PlcIoImportState::Conflict: ++preview.conflict_count; break;
			case PlcIoImportState::Error: ++preview.error_count; break;
		}
		preview.rows << row;
	}
	return preview;
}

bool PlcIoImport::apply(QETProject *project, const PlcIoImportPreview &preview,
						QString *error)
{
	if (error)
		error->clear();
	if (!project)
		return setError(error, tr("No project."));
	PlcManager before = project->plcManager();
	PlcManager after = before;
	bool changed = false;
	const auto mark = [&changed](bool value) {
		if (value)
			changed = true;
	};
	for (const PlcIoImportRow &row : preview.rows) {
		if (row.state == PlcIoImportState::Update) {
			PlcChannel *target = mutableChannel(after, row.existing_channel_uuid);
			if (target) {
				PlcChannel updated = row.channel;
				updated.uuid = target->uuid;
				if (updated != *target) {
					*target = updated;
					mark(true);
				}
			}
			if (!row.existing_station_uuid.isNull())
				if (PlcStation *station = mutableStationByUuid(
							after, row.existing_station_uuid))
					mark(applyStationFields(*station, row));
			mark(applyFieldDevice(after, row.existing_channel_uuid,
								  row.field_device));
			continue;
		}
		if (row.state != PlcIoImportState::Create)
			continue;
		PlcStation *station = mutableStation(after, row.station_name);
		if (!station) {
			PlcStation created;
			created.uuid = QUuid::createUuid();
			created.name = row.station_name;
			after.stations.append(created);
			station = &after.stations.last();
			mark(applyStationFields(*station, row));
		} else if (!row.existing_station_uuid.isNull()) {
			mark(applyStationFields(*station, row));
		}
		PlcDevice *device = mutableDevice(after, station, row.device_name);
		if (!device) {
			PlcDevice created;
			created.uuid = QUuid::createUuid();
			created.name = row.device_name;
			created.kind = QStringLiteral("cpu");
			station->devices.append(created);
			device = &station->devices.last();
		}
		PlcModule *module = mutableModule(device, row);
		if (!module) {
			PlcModule created;
			created.uuid = QUuid::createUuid();
			created.name = row.module_name;
			created.type = row.module_type;
			created.order_number = row.module_order_number;
			created.position = row.module_position.isEmpty()
					? nextModulePosition(*device) : row.module_position;
			device->modules.append(created);
			module = &device->modules.last();
		}
		PlcChannel channel = row.channel;
		channel.uuid = QUuid::createUuid();
		if (!row.terminal_text.isEmpty())
			channel.terminal_uuid = ensureTerminal(*module, row.terminal_text, channel);
		module->channels.append(channel);
		mark(applyFieldDevice(after, channel.uuid, row.field_device));
		changed = true;
	}
	if (!changed)
		return setError(error, tr("No rows to import."));
	project->undoStack()->push(new PlcManagerCommand(
			project, before, after, tr("Import I/O list")));
	return true;
}

QStringList PlcIoImport::catalogTargetFields()
{
	return {QStringLiteral("catalog"), QStringLiteral("manufacturer"),
			QStringLiteral("series"), QStringLiteral("device"),
			QStringLiteral("device_type"), QStringLiteral("device_order_number"),
			QStringLiteral("module"), QStringLiteral("module_type"),
			QStringLiteral("order_number"), QStringLiteral("module_comment"),
			QStringLiteral("channel"), QStringLiteral("io_type"),
			QStringLiteral("signal_kind"), QStringLiteral("data_type"),
			QStringLiteral("address_width"), QStringLiteral("terminal"),
			QStringLiteral("comment")};
}

QString PlcIoImport::catalogTargetFieldLabel(const QString &key)
{
	if (key == QLatin1String("catalog")) return tr("Catalog");
	if (key == QLatin1String("manufacturer")) return tr("Manufacturer");
	if (key == QLatin1String("series")) return tr("Series");
	if (key == QLatin1String("device")) return tr("Device / CPU");
	if (key == QLatin1String("device_type")) return tr("Device type");
	if (key == QLatin1String("device_order_number"))
		return tr("Device order number");
	if (key == QLatin1String("module")) return tr("Module");
	if (key == QLatin1String("module_type")) return tr("Module type");
	if (key == QLatin1String("order_number")) return tr("Module order number");
	if (key == QLatin1String("module_comment")) return tr("Module comment");
	if (key == QLatin1String("channel")) return tr("Channel number");
	if (key == QLatin1String("io_type")) return tr("Direction / IO type");
	if (key == QLatin1String("signal_kind")) return tr("Signal kind");
	if (key == QLatin1String("data_type")) return tr("Data type");
	if (key == QLatin1String("address_width")) return tr("Address width (bits)");
	if (key == QLatin1String("terminal")) return tr("Terminal");
	if (key == QLatin1String("comment")) return tr("Channel comment");
	return key;
}

QHash<QString, int> PlcIoImport::detectCatalogColumnMapping(
		const QStringList &headers)
{
	struct Alias { const char *alias; const char *target; };
	static const Alias aliases[] = {
		{"catalog", "catalog"}, {"katalog", "catalog"},
		{"manufacturer", "manufacturer"}, {"hersteller", "manufacturer"},
		{"series", "series"}, {"serie", "series"}, {"familie", "series"},
		{"device", "device"}, {"device type", "device_type"},
		{"geraetetyp", "device_type"}, {"cpu type", "device_type"},
		{"device order number", "device_order_number"},
		{"cpu bestellnummer", "device_order_number"},
		{"module", "module"}, {"modul", "module"},
		{"module type", "module_type"}, {"modultyp", "module_type"},
		{"type", "module_type"}, {"typ", "module_type"},
		{"order number", "order_number"}, {"bestellnummer", "order_number"},
		{"modul bestellnummer", "order_number"},
		{"module comment", "module_comment"}, {"modulkommentar", "module_comment"},
		{"channel", "channel"}, {"kanal", "channel"},
		{"channel number", "channel"}, {"kanalnummer", "channel"},
		{"io type", "io_type"}, {"io", "io_type"}, {"richtung", "io_type"},
		{"direction", "io_type"},
		{"signal", "signal_kind"}, {"signal kind", "signal_kind"},
		{"signalart", "signal_kind"},
		{"data type", "data_type"}, {"datatype", "data_type"},
		{"datentyp", "data_type"},
		{"address width", "address_width"}, {"addresswidth", "address_width"},
		{"breite", "address_width"}, {"bit width", "address_width"},
		{"terminal", "terminal"}, {"klemme", "terminal"},
		{"anschluss", "terminal"}, {"pin", "terminal"},
		{"comment", "comment"}, {"kommentar", "comment"},
		{"bemerkung", "comment"}
	};
	QHash<QString, int> mapping;
	const QStringList normalized = normalizedHeaders(headers);
	for (int i = 0 ; i < normalized.size() ; ++i) {
		for (const Alias &entry : aliases) {
			const QString alias = normalizedHeaders(
						{QString::fromUtf8(entry.alias)}).value(0);
			const QString target = QString::fromLatin1(entry.target);
			if (normalized.at(i) == alias && !mapping.contains(target)) {
				mapping.insert(target, i);
				break;
			}
		}
	}
	return mapping;
}

PlcCatalog PlcIoImport::buildCatalog(
		const PlcTableData &data, const PlcCatalogImportOptions &options,
		QString *error)
{
	if (error)
		error->clear();
	if (data.rows.isEmpty()) {
		setError(error, tr("No data rows loaded."));
		return PlcCatalog();
	}
	const auto cell = [&options](const QStringList &row, const QString &target) {
		const int column = options.column_map.value(target, -1);
		return column >= 0 && column < row.size()
				? row.at(column).trimmed() : QString();
	};
	PlcCatalog catalog;
	catalog.version = 1;
	catalog.uuid = QUuid::createUuid();
	catalog.name = options.catalog_name.trimmed();
	catalog.manufacturer = options.manufacturer.trimmed();
	catalog.series = options.series.trimmed();
	catalog.comment = options.comment.trimmed();

	QHash<QString, QString> channel_numbers;
	QHash<QString, int> module_indexes;
	for (const QStringList &row : data.rows) {
		if (catalog.name.isEmpty())
			catalog.name = cell(row, QStringLiteral("catalog"));
		if (catalog.manufacturer.isEmpty())
			catalog.manufacturer = cell(row, QStringLiteral("manufacturer"));
		if (catalog.series.isEmpty())
			catalog.series = cell(row, QStringLiteral("series"));
		const QString device_name = cell(row, QStringLiteral("device"));
		const QString device_type = cell(row, QStringLiteral("device_type"));
		const QString device_order = cell(row, QStringLiteral("device_order_number"));
		QString device_key = device_name + QLatin1Char('|') + device_type
				+ QLatin1Char('|') + device_order;
		if (!device_key.isEmpty() && device_key != QLatin1String("||")) {
			bool found = false;
			for (const PlcCatalogDevice &device : catalog.devices)
				if (device.name == device_name && device.type == device_type
						&& device.order_number == device_order)
					found = true;
			if (!found) {
				PlcCatalogDevice device;
				device.uuid = QUuid::createUuid();
				device.kind = QStringLiteral("cpu");
				device.name = device_name;
				device.manufacturer = catalog.manufacturer;
				device.type = device_type;
				device.order_number = device_order;
				catalog.devices.append(device);
			}
		}
		const QString module_name = cell(row, QStringLiteral("module"));
		const QString module_type = cell(row, QStringLiteral("module_type"));
		const QString module_order = cell(row, QStringLiteral("order_number"));
		if (module_name.isEmpty() && module_type.isEmpty()
				&& module_order.isEmpty())
			continue;
		const QString module_key = device_key + QLatin1Char('|') + module_name
				+ QLatin1Char('|') + module_type + QLatin1Char('|') + module_order;
		PlcCatalogModule *module = nullptr;
		if (module_indexes.contains(module_key))
			module = &catalog.modules[module_indexes.value(module_key)];
		if (!module) {
			PlcCatalogModule created;
			created.uuid = QUuid::createUuid();
			created.name = module_name.isEmpty() ? module_type : module_name;
			created.manufacturer = catalog.manufacturer;
			created.type = module_type;
			created.order_number = module_order;
			created.article_ref = module_order;
			created.comment = cell(row, QStringLiteral("module_comment"));
			catalog.modules.append(created);
			module = &catalog.modules.last();
			module_indexes.insert(module_key, catalog.modules.size() - 1);
		}
		const QString channel_text = cell(row, QStringLiteral("channel"));
		bool number_ok = false;
		int channel_number = channel_text.toInt(&number_ok);
		if (!channel_text.isEmpty() && (!number_ok || channel_number < 0)) {
			setError(error, tr("Channel number '%1' is invalid.").arg(channel_text));
			return PlcCatalog();
		}
		if (channel_text.isEmpty())
			channel_number = module->channels.size();
		const QString io_raw = cell(row, QStringLiteral("io_type"));
		QString io_type;
		QString signal_kind;
		normalizeIo(&io_type, &signal_kind,
					io_raw, cell(row, QStringLiteral("signal_kind")));
		QString data_type = normalizeDataType(
					cell(row, QStringLiteral("data_type")));
		PlcCatalogChannelTemplate channel;
		channel.uuid = QUuid::createUuid();
		channel.number = channel_number;
		channel.io_type = io_type;
		channel.signal_kind = signal_kind;
		channel.data_type = data_type;
		const QString width_text = cell(row, QStringLiteral("address_width"));
		if (!width_text.isEmpty()) {
			bool width_ok = false;
			channel.address_width = width_text.toInt(&width_ok);
			if (!width_ok && data_type.isEmpty()) {
				setError(error, tr("Address width '%1' is invalid.").arg(width_text));
				return PlcCatalog();
			}
		}
		if (channel.address_width <= 0) {
			const int type_bits = data_type == QLatin1String("bool") ? 1
					: data_type == QLatin1String("byte") ? 8
					: data_type == QLatin1String("int") ? 16
					: data_type == QLatin1String("real")
					  || data_type == QLatin1String("dword") ? 32 : 0;
			channel.address_width = type_bits;
		}
		channel.terminal = cell(row, QStringLiteral("terminal"));
		channel.comment = cell(row, QStringLiteral("comment"));
		if (!channel.terminal.isEmpty()) {
			for (const PlcTerminal &terminal : module->terminals)
				if (terminal.name == channel.terminal) {
					channel.terminal_uuid = terminal.uuid;
					break;
				}
			if (channel.terminal_uuid.isNull()) {
				PlcTerminal terminal;
				terminal.uuid = QUuid::createUuid();
				terminal.number = QString::number(channel.number);
				terminal.name = channel.terminal;
				terminal.kind = QStringLiteral("io");
				module->terminals.append(terminal);
				channel.terminal_uuid = terminal.uuid;
			}
		}
		const QString unique_key = module_key + QLatin1Char('/')
				+ QString::number(channel.number);
		if (channel_numbers.contains(unique_key)) {
			setError(error, tr("Duplicate channel %1 in import file.")
					 .arg(channel.number));
			return PlcCatalog();
		}
		channel_numbers.insert(unique_key, channel.uuid.toString());
		module->channels.append(channel);
	}
	if (catalog.name.isEmpty())
		catalog.name = QStringLiteral("Imported PLC catalog");
	if (catalog.modules.isEmpty()) {
		setError(error, tr("No catalog modules found."));
		return PlcCatalog();
	}
	return catalog;
}

QString PlcIoImport::stateLabel(PlcIoImportState state)
{
	switch (state) {
		case PlcIoImportState::Create: return tr("New");
		case PlcIoImportState::Update: return tr("Changed");
		case PlcIoImportState::Unchanged: return tr("Unchanged");
		case PlcIoImportState::Conflict: return tr("Conflict");
		case PlcIoImportState::Error: return tr("Error");
	}
	return QString();
}
