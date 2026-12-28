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
#include "PlcVendorImport.h"

#include "PlcAddressing.h"

#include <QFile>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <QXmlStreamReader>

#include <algorithm>

namespace {

const qint64 MaxVendorBytes = qint64(64) * 1024 * 1024;
const int MaxXmlNodes = 200000;
const int MaxXmlDepth = 128;

bool setError(QString *error, const QString &message)
{
	if (error)
		*error = message;
	return false;
}

QStringList commonHeaders()
{
	return {
		QStringLiteral("Station"), QStringLiteral("Plant"),
		QStringLiteral("Location"), QStringLiteral("Device"),
		QStringLiteral("Slot"), QStringLiteral("Module"),
		QStringLiteral("Type"), QStringLiteral("OrderNumber"),
		QStringLiteral("Channel"), QStringLiteral("IO"),
		QStringLiteral("Signal"), QStringLiteral("DataType"),
		QStringLiteral("Address"), QStringLiteral("Tag"),
		QStringLiteral("Function"), QStringLiteral("Comment"),
		QStringLiteral("Terminal")
	};
}

void resetTable(PlcTableData *data, const QString &source_name)
{
	data->headers = commonHeaders();
	data->rows.clear();
	data->row_numbers.clear();
	data->warnings.clear();
	data->source_path = source_name;
	data->sheet_name.clear();
	data->delimiter.clear();
}

QStringList rowValues(const QString &station, const QString &device,
					  const QString &slot, const QString &module,
					  const QString &type, const QString &order,
					  int channel, const QString &io,
					  const QString &signal, const QString &data_type,
					  const QString &address, const QString &tag,
					  const QString &function, const QString &comment,
					  const QString &terminal = QString())
{
	return {
		station, QString(), QString(), device, slot, module, type, order,
		QString::number(channel), io, signal, data_type, address, tag,
		function, comment, terminal
	};
}

QString normalizedKey(const QString &value)
{
	QString key;
	for (const QChar c : value.trimmed().toLower())
		if (c.isLetterOrNumber())
			key += c;
	return key;
}

bool isBoolType(const QString &type)
{
	const QString key = type.trimmed().toLower();
	return key == QLatin1String("bool") || key == QLatin1String("boolean")
			|| key == QLatin1String("bit") || key == QLatin1String("x");
}

QString signalForType(const QString &type, const QString &address = QString())
{
	if (isBoolType(type))
		return QStringLiteral("digital");
	if (!address.isEmpty()) {
		const QString upper = address.trimmed().toUpper();
		if (upper.contains(QLatin1Char('.')) && !upper.contains(QLatin1Char('W'))
				&& !upper.contains(QLatin1Char('B'))
				&& !upper.contains(QLatin1Char('D'))
				&& !upper.contains(QStringLiteral("DATA")))
			return QStringLiteral("digital");
	}
	const QString key = type.trimmed().toLower();
	if (key == QLatin1String("byte") || key == QLatin1String("sint")
			|| key == QLatin1String("usint") || key == QLatin1String("char"))
		return QStringLiteral("digital");
	return type.trimmed().isEmpty() ? QStringLiteral("digital")
									 : QStringLiteral("analog");
}

QString ioFromAddress(const QString &address, const QString &fallback = QStringLiteral("input"))
{
	QString text = address.trimmed();
	if (text.isEmpty())
		return fallback;
	if (text.startsWith(QStringLiteral("Local:"), Qt::CaseInsensitive)) {
		const QString upper = text.toUpper();
		if (upper.contains(QStringLiteral(":I.")) || upper.contains(QStringLiteral(":I:")))
			return QStringLiteral("input");
		if (upper.contains(QStringLiteral(":O.")) || upper.contains(QStringLiteral(":O:")))
			return QStringLiteral("output");
	}
	if (text.startsWith(QLatin1Char('%')))
		text.remove(0, 1);
	const QString upper = text.toUpper();
	if (upper.startsWith(QStringLiteral("PQ")) || upper.startsWith(QLatin1Char('Q'))
			|| upper.startsWith(QLatin1Char('A')))
		return QStringLiteral("output");
	if (upper.startsWith(QStringLiteral("PI")) || upper.startsWith(QLatin1Char('I'))
			|| upper.startsWith(QLatin1Char('E')))
		return QStringLiteral("input");
	if (upper.startsWith(QLatin1Char('M')))
		return QStringLiteral("memory");
	return fallback;
}

QString safeTag(const QString &raw, const QString &fallback = QStringLiteral("Tag"))
{
	QString result;
	for (const QChar c : raw.trimmed()) {
		if (c.isLetterOrNumber() || c == QLatin1Char('_'))
			result += c;
		else if (!result.endsWith(QLatin1Char('_')) && !result.isEmpty())
			result += QLatin1Char('_');
	}
	while (result.endsWith(QLatin1Char('_')))
		result.chop(1);
	if (result.isEmpty())
		result = fallback;
	if (result.at(0).isDigit())
		result.prepend(QStringLiteral("T_"));
	return result;
}

QString attribute(const QXmlStreamAttributes &attrs, const QString &name)
{
	for (const QXmlStreamAttribute &attr : attrs) {
		if (attr.name().compare(name, Qt::CaseInsensitive) == 0)
			return attr.value().toString();
	}
	return QString();
}

QString attributeAny(const QXmlStreamAttributes &attrs, const QStringList &names)
{
	for (const QString &name : names) {
		const QString value = attribute(attrs, name);
		if (!value.trimmed().isEmpty())
			return value.trimmed();
	}
	return QString();
}

bool formatFromString(const QString &hint, PlcVendorImport::Format *format)
{
	const QString key = hint.trimmed().toLower();
	if (key == QLatin1String("tia")) {
		*format = PlcVendorImport::Format::TiaSymbolTable;
		return true;
	}
	if (key == QLatin1String("l5x")) {
		*format = PlcVendorImport::Format::RockwellL5X;
		return true;
	}
	if (key == QLatin1String("l5k")) {
		*format = PlcVendorImport::Format::RockwellL5K;
		return true;
	}
	if (key == QLatin1String("xti") || key == QLatin1String("twincat")) {
		*format = PlcVendorImport::Format::TwinCatXti;
		return true;
	}
	if (key == QLatin1String("esi") || key == QLatin1String("ethercat")) {
		*format = PlcVendorImport::Format::EtherCatEsi;
		return true;
	}
	return false;
}

bool looksLikeTiaTable(const PlcTableData &source, QHash<QString, int> *columns)
{
	QHash<QString, int> found;
	QStringList keys;
	for (const QString &header : source.headers)
		keys << normalizedKey(header);
	const auto find = [&keys, &found](const QString &key,
									  const QStringList &aliases) {
		for (const QString &alias : aliases) {
			const int index = keys.indexOf(normalizedKey(alias));
			if (index >= 0) {
				found.insert(key, index);
				return true;
			}
		}
		return false;
	};
	const bool name = find(QStringLiteral("name"),
						   {QStringLiteral("name"), QStringLiteral("symbol"),
							QStringLiteral("tag"), QStringLiteral("bezeichnung")});
	const bool path = find(QStringLiteral("path"),
						   {QStringLiteral("path"), QStringLiteral("pfad"),
							QStringLiteral("group"), QStringLiteral("gruppe")});
	const bool type = find(QStringLiteral("data_type"),
						   {QStringLiteral("data type"), QStringLiteral("datatype"),
							QStringLiteral("datentyp")});
	const bool address = find(QStringLiteral("address"),
							  {QStringLiteral("address"), QStringLiteral("adresse"),
							   QStringLiteral("adr")});
	if (!(name && path && type && address))
		return false;
	find(QStringLiteral("comment"), {QStringLiteral("comment"),
									 QStringLiteral("kommentar"),
									 QStringLiteral("description"),
									 QStringLiteral("bemerkung")});
	if (columns)
		*columns = found;
	return true;
}

// Common XML tree for vendor XML formats without a schema-specific parser.
struct XmlNode
{
	QString name;
	QHash<QString, QString> attributes;
	QStringList leaf_texts;
	QHash<QString, QString> leaf_values;
	QString text;
	QList<XmlNode> children;
	int line = 0;
};

bool parseXmlNode(QXmlStreamReader &xml, XmlNode *node, int depth,
				  int *count, QString *error)
{
	if (++(*count) > MaxXmlNodes) {
		return setError(error, PlcVendorImport::tr("XML file has too many elements."));
	}
	if (depth > MaxXmlDepth) {
		return setError(error, PlcVendorImport::tr("XML file is nested too deeply."));
	}
	node->name = xml.name().toString();
	node->line = int(xml.lineNumber());
	const QXmlStreamAttributes attrs = xml.attributes();
	for (const QXmlStreamAttribute &attr : attrs)
		node->attributes.insert(attr.name().toString().toLower(),
								attr.value().toString().trimmed());
	while (!xml.atEnd()) {
		xml.readNext();
		if (xml.isStartElement()) {
			XmlNode child;
			if (!parseXmlNode(xml, &child, depth + 1, count, error))
				return false;
			if (child.children.isEmpty() && !child.name.isEmpty()) {
				const QString key = child.name.toLower();
				const QString text = child.text.trimmed();
				if (!node->leaf_values.contains(key) || node->leaf_values.value(key).isEmpty())
					node->leaf_values.insert(key, text);
				node->leaf_texts << text;
			}
			node->children << child;
		} else if (xml.isCharacters()) {
			node->text += xml.text();
		} else if (xml.isEndElement()) {
			break;
		} else if (xml.isDTD()) {
			return setError(error, PlcVendorImport::tr("DTD is not supported."));
		}
	}
	if (xml.hasError())
		return setError(error, PlcVendorImport::tr("XML error at %1:%2: %3")
						.arg(xml.lineNumber()).arg(xml.columnNumber())
						.arg(xml.errorString()));
	return true;
}

bool parseXmlDocument(const QByteArray &bytes, const QString &source_name,
					  XmlNode *root, QString *error)
{
	QXmlStreamReader xml(bytes);
	while (!xml.atEnd()) {
		xml.readNext();
		if (xml.isDTD())
			return setError(error, PlcVendorImport::tr("DTD is not supported."));
		if (xml.isStartElement()) {
			int count = 0;
			if (!parseXmlNode(xml, root, 0, &count, error))
				return false;
			break;
		}
	}
	if (xml.hasError())
		return setError(error, PlcVendorImport::tr("XML error in %1 at %2:%3: %4")
						.arg(source_name).arg(xml.lineNumber())
						.arg(xml.columnNumber()).arg(xml.errorString()));
	if (root->name.isEmpty())
		return setError(error, PlcVendorImport::tr("No XML root element found."));
	return true;
}

QString fieldOf(const XmlNode &node, const QStringList &names)
{
	for (const QString &name : names) {
		const QString key = name.toLower();
		const auto attr = node.attributes.constFind(key);
		if (attr != node.attributes.cend() && !attr.value().trimmed().isEmpty())
			return attr.value().trimmed();
		const auto leaf = node.leaf_values.constFind(key);
		if (leaf != node.leaf_values.cend() && !leaf.value().trimmed().isEmpty())
			return leaf.value().trimmed();
	}
	return QString();
}

QString nodeHint(const XmlNode &node)
{
	QStringList parts{node.name.toLower()};
	for (auto it = node.attributes.cbegin() ; it != node.attributes.cend() ; ++it)
		if (it.key() == QLatin1String("itemtype") || it.key() == QLatin1String("type")
				|| it.key() == QLatin1String("class"))
			parts << it.value().toLower();
	return parts.join(QLatin1Char(' '));
}

bool hasAddress(const XmlNode &node)
{
	return !fieldOf(node, {QStringLiteral("Address"), QStringLiteral("StartAddress"),
						   QStringLiteral("IoAddress"), QStringLiteral("Adresse"),
						   QStringLiteral("E/A-Adresse"), QStringLiteral("InputAddress"),
						   QStringLiteral("OutputAddress")}).isEmpty();
}

struct TwinCatContext
{
	QString station = QStringLiteral("Station_1");
	QString device;
	QString module;
	QString slot;
	QString module_type;
	QString order_number;
};

void readTwinCatNode(const XmlNode &node, TwinCatContext context,
					 QHash<QString, int> &counters,
					 PlcTableData *data, int *rows)
{
	const QString hint = nodeHint(node);
	const QString name = fieldOf(node, {QStringLiteral("Name"), QStringLiteral("DisplayName")});
	const bool device_node = hint.contains(QStringLiteral("device"))
			|| hint.contains(QStringLiteral("controller"))
			|| hint.contains(QStringLiteral("cpu"))
			|| hint.contains(QStringLiteral("coupler"));
	const bool module_node = hint.contains(QStringLiteral("box"))
			|| hint.contains(QStringLiteral("module"))
			|| hint.contains(QStringLiteral("card"))
			|| hint.contains(QStringLiteral("terminal"))
			|| hint.contains(QStringLiteral("block"))
			|| hint.contains(QStringLiteral("rack"))
			|| hint.contains(QStringLiteral("group"));
	const bool station_node = hint.contains(QStringLiteral("station"))
			|| hint.contains(QStringLiteral("plant"))
			|| hint.contains(QStringLiteral("line"));
	const bool channel_named = hint.contains(QStringLiteral("channel"))
			|| hint.contains(QStringLiteral("variable"))
			|| hint.contains(QStringLiteral("var "))
			|| hint.contains(QStringLiteral("entry"))
			|| hint.contains(QStringLiteral("signal"))
			|| hint.contains(QStringLiteral("input"))
			|| hint.contains(QStringLiteral("output"));
	const QString address = fieldOf(node,
			{QStringLiteral("Address"), QStringLiteral("StartAddress"),
			 QStringLiteral("IoAddress"), QStringLiteral("Adresse"),
			 QStringLiteral("E/A-Adresse"), QStringLiteral("InputAddress"),
			 QStringLiteral("OutputAddress")});
	const bool is_channel = hasAddress(node)
			|| (channel_named && !device_node && !module_node);
	if (station_node && !name.isEmpty())
		context.station = name;
	if (device_node && !name.isEmpty()) {
		context.device = name;
		context.module.clear();
		context.slot.clear();
	}
	if (module_node && !name.isEmpty()) {
		context.module = name;
		context.slot = fieldOf(node, {QStringLiteral("Slot"), QStringLiteral("Position"),
									  QStringLiteral("Index"), QStringLiteral("Rack")});
		context.module_type = fieldOf(node, {QStringLiteral("Type"), QStringLiteral("ModuleType"),
											 QStringLiteral("ArticleNumber")});
		context.order_number = fieldOf(node, {QStringLiteral("OrderNumber"),
											  QStringLiteral("CatalogNumber"),
											  QStringLiteral("Bestellnummer")});
	}
	if (is_channel) {
		const QString tag_raw = fieldOf(node, {QStringLiteral("Tag"), QStringLiteral("Variable"),
											   QStringLiteral("VariableName"),
											   QStringLiteral("Symbol"), QStringLiteral("Name")});
		const QString address_text = address;
		QString io_type = ioFromAddress(address_text);
		const QString type = fieldOf(node, {QStringLiteral("DataType"), QStringLiteral("Type"),
											QStringLiteral("Datentyp")});
		QString channel_text = fieldOf(node, {QStringLiteral("Channel"),
											  QStringLiteral("ChannelNumber"),
											  QStringLiteral("Number")});
		bool number_ok = false;
		int channel = channel_text.toInt(&number_ok);
		const QString key = context.device + QLatin1Char('/') + context.module
				+ QLatin1Char('/') + context.slot;
		if (!number_ok || channel < 0)
			channel = counters.value(key, 0);
		counters[key] = qMax(counters.value(key, 0) + 1, channel + 1);
		const QString tag = safeTag(tag_raw, QStringLiteral("Channel_%1").arg(channel));
		const QString comment = fieldOf(node, {QStringLiteral("Comment"),
											   QStringLiteral("Description"),
											   QStringLiteral("Kommentar")});
		const QString function = fieldOf(node, {QStringLiteral("Function"),
												QStringLiteral("FunctionText"),
												QStringLiteral("Funktionstext")});
		const QString module_name = context.module.isEmpty()
				? QStringLiteral("Module") : context.module;
		data->rows << rowValues(
					context.station,
					context.device.isEmpty() ? QStringLiteral("Device_1") : context.device,
					context.slot, module_name, context.module_type,
					context.order_number, channel, io_type,
					signalForType(type, address_text), type, address_text,
					tag, function, comment);
		data->row_numbers << (++(*rows));
		return;
	}
	for (const XmlNode &child : node.children)
		readTwinCatNode(child, context, counters, data, rows);
}

QString pdoDataType(int bits)
{
	if (bits <= 1)
		return QStringLiteral("bool");
	if (bits <= 8)
		return QStringLiteral("byte");
	if (bits <= 16)
		return QStringLiteral("int");
	return QStringLiteral("dword");
}

void readEsiDevice(const XmlNode &node, PlcTableData *data, int *rows)
{
	const QString device_name = fieldOf(node, {QStringLiteral("Name")});
	const QString device_type = fieldOf(node, {QStringLiteral("Type")});
	const QString order = fieldOf(node, {QStringLiteral("ProductCode"),
										 QStringLiteral("IdentificationNumber")});
	const QString module_name = device_name.isEmpty() ? device_type : device_name;
	if (module_name.isEmpty())
		return;
	int channel_counter = 0;
	const auto add_entry = [&](const XmlNode &entry, const QString &io_type) {
		const QString entry_name = fieldOf(entry, {QStringLiteral("Name"),
												   QStringLiteral("EntryName")});
		const QString index = fieldOf(entry, {QStringLiteral("Index")});
		const QString sub_index = fieldOf(entry, {QStringLiteral("SubIndex")});
		const QString bit_len_text = fieldOf(entry, {QStringLiteral("BitLen"),
													 QStringLiteral("BitLength")});
		const int bit_len = bit_len_text.trimmed().isEmpty()
				? 1 : bit_len_text.toInt();
		QString comment = entry_name;
		if (!index.isEmpty()) {
			const QString position = sub_index.isEmpty()
					? index : index + QLatin1Char(':') + sub_index;
			comment = comment.isEmpty() ? position
										: comment + QStringLiteral(" (") + position + QLatin1Char(')');
		}
		const QString tag = safeTag(entry_name,
									QStringLiteral("PDO_%1").arg(channel_counter));
		const QString device = device_name.isEmpty() ? device_type : device_name;
		data->rows << rowValues(
					QStringLiteral("EtherCAT"), device, QString(),
					module_name, device_type, order,
					channel_counter, io_type, signalForType(pdoDataType(bit_len)),
					pdoDataType(bit_len), QString(), tag, QString(), comment);
		data->row_numbers << (++(*rows));
		++channel_counter;
	};
	for (const XmlNode &child : node.children) {
		const QString name = child.name.toLower();
		const bool rx = name.contains(QStringLiteral("rxpdo"));
		const bool tx = name.contains(QStringLiteral("txpdo"));
		if (rx || tx) {
			const QString io_type = rx ? QStringLiteral("output")
									   : QStringLiteral("input");
			for (const XmlNode &entry : child.children) {
				if (entry.name.compare(QStringLiteral("Entry"), Qt::CaseInsensitive) == 0)
					add_entry(entry, io_type);
			}
		}
	}
}

} // namespace

QStringList PlcVendorImport::fileSuffixes()
{
	return {QStringLiteral("l5x"), QStringLiteral("l5k"),
			QStringLiteral("xti"), QStringLiteral("xml"),
			QStringLiteral("esi")};
}

bool PlcVendorImport::isVendorPath(const QString &path)
{
	const QString suffix = QFileInfo(path).suffix().toLower();
	return fileSuffixes().contains(suffix);
}

PlcVendorImport::Format PlcVendorImport::detectFormat(const QString &path,
													 const QByteArray &bytes)
{
	const QString suffix = QFileInfo(path).suffix().toLower();
	if (suffix == QLatin1String("l5x"))
		return Format::RockwellL5X;
	if (suffix == QLatin1String("l5k"))
		return Format::RockwellL5K;
	if (suffix == QLatin1String("xti"))
		return Format::TwinCatXti;
	if (suffix == QLatin1String("esi"))
		return Format::EtherCatEsi;
	if (suffix == QLatin1String("xml")) {
		const QByteArray head = bytes.left(8192).toUpper();
		if (head.contains("<ETHERCATINFO"))
			return Format::EtherCatEsi;
		if (head.contains("<RSLOGIX5000CONTENT") || head.contains("<L5X"))
			return Format::RockwellL5X;
		return Format::TwinCatXti;
	}
	return Format::Unknown;
}

QString PlcVendorImport::formatName(Format format)
{
	switch (format) {
		case Format::TiaSymbolTable: return tr("TIA Portal symbol table");
		case Format::RockwellL5X: return tr("Rockwell L5X");
		case Format::RockwellL5K: return tr("Rockwell L5K");
		case Format::TwinCatXti: return tr("TwinCAT XTI/XML");
		case Format::EtherCatEsi: return tr("EtherCAT ESI");
		case Format::Unknown: break;
	}
	return QString();
}

bool PlcVendorImport::readFile(const QString &path, const QString &sheet_name,
							   const QString &csv_delimiter,
							   PlcTableData *data, QString *error)
{
	Q_UNUSED(sheet_name)
	Q_UNUSED(csv_delimiter)
	if (error)
		error->clear();
	if (!data)
		return setError(error, tr("No import result."));
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return setError(error, file.errorString());
	if (file.size() > MaxVendorBytes)
		return setError(error, tr("File is too large."));
	const QByteArray bytes = file.readAll();
	const Format format = detectFormat(path, bytes);
	if (format == Format::Unknown)
		return setError(error, tr("Unknown vendor import format."));
	return readBytes(bytes, path, formatName(format), data, error);
}

bool PlcVendorImport::readBytes(const QByteArray &bytes,
								const QString &source_name,
								const QString &format_hint,
								PlcTableData *data, QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, tr("No import result."));
	if (bytes.size() > MaxVendorBytes)
		return setError(error, tr("File is too large."));
	Format format = Format::Unknown;
	if (!formatFromString(format_hint, &format)) {
		const QString suffix = QFileInfo(source_name).suffix().toLower();
		if (!formatFromString(suffix, &format))
			format = detectFormat(source_name, bytes);
	}
	switch (format) {
		case Format::RockwellL5X:
			return readL5xBytes(bytes, source_name, data, error);
		case Format::RockwellL5K:
			return readL5kBytes(bytes, source_name, data, error);
		case Format::TwinCatXti:
			return readTwinCatBytes(bytes, source_name, data, error);
		case Format::EtherCatEsi:
			return readEsiBytes(bytes, source_name, data, error);
		case Format::TiaSymbolTable:
			return setError(error, tr("TIA symbol tables are imported from CSV or XLSX."));
		case Format::Unknown:
			break;
	}
	return setError(error, tr("Unknown vendor import format."));
}

bool PlcVendorImport::convertTiaTable(const PlcTableData &source,
									  PlcTableData *data,
									  bool *recognized,
									  QString *error)
{
	if (error)
		error->clear();
	if (recognized)
		*recognized = false;
	if (!data)
		return setError(error, tr("No import result."));
	QHash<QString, int> columns;
	if (!looksLikeTiaTable(source, &columns)) {
		if (recognized)
			*recognized = false;
		return false;
	}
	if (recognized)
		*recognized = true;
	resetTable(data, source.source_path);
	data->sheet_name = source.sheet_name;
	data->delimiter = source.delimiter;
	data->warnings = source.warnings;
	const auto cell = [&columns](const QStringList &row, const QString &key) {
		const int index = columns.value(key, -1);
		return index >= 0 && index < row.size() ? row.at(index).trimmed()
												: QString();
	};
	static const QRegularExpression path_sep(QStringLiteral("[\\\\/]+"));
	QHash<QString, int> counters;
	for (int row_index = 0 ; row_index < source.rows.size() ; ++row_index) {
		const QStringList &row = source.rows.at(row_index);
		const QString name = cell(row, QStringLiteral("name"));
		const QString address = cell(row, QStringLiteral("address"));
		if (name.isEmpty() && address.isEmpty())
			continue;
		const QString path = cell(row, QStringLiteral("path"));
		QStringList parts = path.split(path_sep, Qt::SkipEmptyParts);
		for (QString &part : parts)
			part = part.trimmed();
		QString station, device, module;
		if (parts.size() == 1)
			device = parts.at(0);
		else if (parts.size() == 2) {
			station = parts.at(0);
			device = parts.at(1);
		} else if (parts.size() >= 3) {
			station = parts.at(0);
			device = parts.at(1);
			module = parts.mid(2).join(QStringLiteral(" / "));
		}
		const QString io_type = ioFromAddress(address);
		const QString type = cell(row, QStringLiteral("data_type"));
		const QString key = station + QLatin1Char('/') + device + QLatin1Char('/') + module;
		const int channel = counters.value(key, 0);
		counters[key] = channel + 1;
		data->rows << rowValues(
					station, device, QString(), module, QString(), QString(),
					channel, io_type, signalForType(type, address), type, address,
					safeTag(name, QStringLiteral("Tag_%1").arg(channel)),
					QString(), cell(row, QStringLiteral("comment")));
		data->row_numbers << source.row_numbers.value(row_index, row_index + 2);
	}
	if (data->rows.isEmpty())
		return setError(error, tr("No TIA symbol table rows found."));
	return true;
}

bool PlcVendorImport::readL5xBytes(const QByteArray &bytes,
								   const QString &source_name,
								   PlcTableData *data, QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, tr("No import result."));
	struct RawTag
	{
		QString name;
		QString data_type;
		QString usage;
		QString alias_for;
		QString comment;
		int line = 0;
	};
	struct RawModule
	{
		QString name;
		QString catalog;
		QString vendor;
		QString slot;
		int line = 0;
	};
	QString controller_name;
	QList<RawTag> tags;
	QList<RawModule> modules;
	QStringList element_stack;
	QXmlStreamReader xml(bytes);
	int current_tag = -1;
	bool in_comment = false;
	while (!xml.atEnd()) {
		xml.readNext();
		if (xml.isDTD())
			return setError(error, tr("DTD is not supported."));
		if (xml.isStartElement()) {
			const QString name = xml.name().toString();
			const QString lower = name.toLower();
			const QXmlStreamAttributes attrs = xml.attributes();
			const bool in_programs = element_stack.contains(
						QStringLiteral("Programs"), Qt::CaseSensitive)
					|| element_stack.contains(QStringLiteral("AddOnInstructionDefinitions"),
											  Qt::CaseSensitive);
			if (name == QLatin1String("Controller") && controller_name.isEmpty())
				controller_name = attribute(attrs, QStringLiteral("Name"));
			if (name == QLatin1String("Module") && !in_programs) {
				RawModule module;
				module.name = attribute(attrs, QStringLiteral("Name"));
				module.catalog = attributeAny(attrs, {QStringLiteral("CatalogNumber"),
													 QStringLiteral("Catalog"),
													 QStringLiteral("OrderNumber")});
				module.vendor = attributeAny(attrs, {QStringLiteral("Vendor"),
													 QStringLiteral("Manufacturer")});
				module.slot = attributeAny(attrs, {QStringLiteral("Slot"),
												   QStringLiteral("SlotNumber"),
												   QStringLiteral("PhysicalSlot")});
				if (module.slot.isEmpty()) {
					static const QRegularExpression local_slot(
								QStringLiteral("^Local:(\\d+)$"),
								QRegularExpression::CaseInsensitiveOption);
					const auto match = local_slot.match(module.name);
					if (match.hasMatch())
						module.slot = match.captured(1);
				}
				module.line = int(xml.lineNumber());
				modules << module;
			}
			if (name == QLatin1String("Tag") && current_tag < 0 && !in_programs) {
				RawTag tag;
				tag.name = attribute(attrs, QStringLiteral("Name"));
				tag.data_type = attributeAny(attrs, {QStringLiteral("DataType"),
													 QStringLiteral("Type")});
				tag.usage = attribute(attrs, QStringLiteral("Usage"));
				tag.alias_for = attributeAny(attrs, {QStringLiteral("AliasFor"),
													 QStringLiteral("AliasForRaw")});
				tag.line = int(xml.lineNumber());
				tags << tag;
				current_tag = tags.size() - 1;
			}
			if (current_tag >= 0
					&& (lower == QLatin1String("description")
						|| lower == QLatin1String("comment")))
				in_comment = true;
			element_stack << name;
		} else if (xml.isCharacters()) {
			if (current_tag >= 0 && in_comment) {
				QString text = xml.text().toString().trimmed();
				if (!text.isEmpty()) {
					QString &comment = tags[current_tag].comment;
					if (!comment.isEmpty())
						comment += QLatin1Char(' ');
					comment += text;
				}
			}
		} else if (xml.isEndElement()) {
			const QString name = xml.name().toString();
			const QString lower = name.toLower();
			if (lower == QLatin1String("description") || lower == QLatin1String("comment"))
				in_comment = false;
			if (name == QLatin1String("Tag"))
				current_tag = -1;
			if (!element_stack.isEmpty())
				element_stack.removeLast();
		}
	}
	if (xml.hasError())
		return setError(error, tr("L5X XML error in %1 at %2:%3: %4")
						.arg(source_name).arg(xml.lineNumber())
						.arg(xml.columnNumber()).arg(xml.errorString()));
	if (tags.isEmpty() && modules.isEmpty())
		return setError(error, tr("No tags or modules found in the L5X file."));
	resetTable(data, source_name);
	QHash<QString, RawModule> modules_by_slot;
	for (const RawModule &module : modules)
		if (!module.slot.isEmpty())
			modules_by_slot.insert(module.slot, module);
	static const QRegularExpression logix_address(
				QStringLiteral("^Local:(\\d+):([IO])\\.Data(?:\\.(\\d+))?$"),
				QRegularExpression::CaseInsensitiveOption);
	QHash<QString, int> counters;
	QSet<QString> seen_addresses;
	for (const RawTag &tag : tags) {
		const QString alias = tag.alias_for.trimmed();
		const QString raw_name = tag.name.trimmed();
		QString address;
		QRegularExpressionMatch match;
		if (!alias.isEmpty() && (match = logix_address.match(alias)).hasMatch())
			address = alias;
		else if ((match = logix_address.match(raw_name)).hasMatch())
			address = raw_name;
		if (address.isEmpty())
			continue;
		if (seen_addresses.contains(address.toLower())) {
			data->warnings << tr("Duplicate L5X address %1 skipped.").arg(address);
			continue;
		}
		seen_addresses.insert(address.toLower());
		match = logix_address.match(address);
		const QString slot = match.captured(1);
		const QString area = match.captured(2).toUpper();
		const bool has_bit = !match.captured(3).isEmpty();
		const QString io_type = area == QLatin1String("I") ? QStringLiteral("input")
														   : QStringLiteral("output");
		const RawModule module = modules_by_slot.value(slot);
		const QString module_name = module.name.isEmpty()
				? QStringLiteral("Local I/O") : module.name;
		const QString key = slot;
		int channel = counters.value(key, 0);
		Q_UNUSED(has_bit)
		counters[key] = channel + 1;
		QString tag_name = logix_address.match(raw_name).hasMatch()
				? safeTag(tag.comment.isEmpty() ? raw_name : tag.comment,
						  QStringLiteral("Tag_%1").arg(channel))
				: safeTag(raw_name, QStringLiteral("Tag_%1").arg(channel));
		const QString signal = signalForType(tag.data_type, address);
		data->rows << rowValues(
					QStringLiteral("Station_1"),
					controller_name.isEmpty() ? QStringLiteral("Device_1")
											  : safeTag(controller_name,
														QStringLiteral("Device_1")),
					slot, module_name, module.catalog, module.catalog,
					channel, io_type, signal, tag.data_type, address, tag_name,
					QString(), tag.comment);
		data->row_numbers << tag.line;
	}
	if (data->rows.isEmpty())
		return setError(error, tr("No Rockwell I/O tags found in the L5X file."));
	return true;
}

bool PlcVendorImport::readL5kBytes(const QByteArray &bytes,
								   const QString &source_name,
								   PlcTableData *data, QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, tr("No import result."));
	QString text = QString::fromUtf8(bytes);
	if (text.startsWith(QChar(0xFEFF)))
		text.remove(0, 1);
	text.replace(QStringLiteral("\r\n"), QStringLiteral("\n"));
	text.replace(QLatin1Char('\r'), QLatin1Char('\n'));
	resetTable(data, source_name);
	static const QRegularExpression address_pattern(
				QStringLiteral("Local:\\d+:[IO]\\.Data(?:\\.\\d+)?"),
				QRegularExpression::CaseInsensitiveOption);
	static const QRegularExpression tag_line(
				QStringLiteral("^\\s*([A-Za-z_][A-Za-z0-9_:.]*)\\s*:\\s*"
							   "([A-Za-z_][A-Za-z0-9_]*)\\s*(.*)$"));
	bool in_tag_block = false;
	int channel_counter = 0;
	int line_number = 0;
	for (QString line : text.split(QLatin1Char('\n'))) {
		++line_number;
		QString comment;
		const int line_comment = line.indexOf(QStringLiteral("//"));
		if (line_comment >= 0) {
			comment = line.mid(line_comment + 2).trimmed();
			line.truncate(line_comment);
		}
		const QString trimmed = line.trimmed();
		if (trimmed.compare(QStringLiteral("TAG"), Qt::CaseInsensitive) == 0
				|| trimmed.compare(QStringLiteral("ALIAS_TAG"), Qt::CaseInsensitive) == 0) {
			in_tag_block = true;
			continue;
		}
		if (trimmed.compare(QStringLiteral("END_TAG"), Qt::CaseInsensitive) == 0
				|| trimmed.compare(QStringLiteral("END_ALIAS_TAG"), Qt::CaseInsensitive) == 0) {
			in_tag_block = false;
			continue;
		}
		if (!in_tag_block)
			continue;
		const auto match = tag_line.match(line);
		if (!match.hasMatch())
			continue;
		const QString raw_name = match.captured(1).trimmed();
		const QString data_type = match.captured(2).trimmed();
		const QString rest = match.captured(3).trimmed();
		QString address;
		const auto address_match = address_pattern.match(raw_name);
		if (address_match.hasMatch())
			address = raw_name;
		else {
			const auto rest_match = address_pattern.match(rest);
			if (rest_match.hasMatch())
				address = rest_match.captured(0);
		}
		const QString tag = address_pattern.match(raw_name).hasMatch()
				? safeTag(comment.isEmpty() ? raw_name : comment,
						  QStringLiteral("Tag_%1").arg(channel_counter))
				: safeTag(raw_name, QStringLiteral("Tag_%1").arg(channel_counter));
		const QString io_type = ioFromAddress(address);
		data->rows << rowValues(
					QStringLiteral("Station_1"), QStringLiteral("Device_1"),
					QString(), QStringLiteral("Module"), QString(), QString(),
					channel_counter, io_type, signalForType(data_type, address),
					data_type, address, tag, QString(), comment);
		data->row_numbers << line_number;
		if (comment.isEmpty() && address.isEmpty()) {
			// Tags without an address are still imported as free channels.
		}
		++channel_counter;
	}
	if (data->rows.isEmpty())
		return setError(error, tr("No TAG blocks found in the L5K file."));
	return true;
}

bool PlcVendorImport::readTwinCatBytes(const QByteArray &bytes,
									   const QString &source_name,
									   PlcTableData *data, QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, tr("No import result."));
	XmlNode root;
	if (!parseXmlDocument(bytes, source_name, &root, error))
		return false;
	resetTable(data, source_name);
	TwinCatContext context;
	QHash<QString, int> counters;
	int rows = 0;
	readTwinCatNode(root, context, counters, data, &rows);
	if (data->rows.isEmpty())
		return setError(error, tr("No TwinCAT I/O channels found in the file."));
	return true;
}

bool PlcVendorImport::readEsiBytes(const QByteArray &bytes,
								   const QString &source_name,
								   PlcTableData *data, QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, tr("No import result."));
	XmlNode root;
	if (!parseXmlDocument(bytes, source_name, &root, error))
		return false;
	resetTable(data, source_name);
	int rows = 0;
	const auto walk = [&](const XmlNode &node, auto &&self) -> void {
		if (node.name.compare(QStringLiteral("Device"), Qt::CaseInsensitive) == 0) {
			readEsiDevice(node, data, &rows);
			return;
		}
		for (const XmlNode &child : node.children)
			self(child, self);
	};
	walk(root, walk);
	if (data->rows.isEmpty())
		return setError(error, tr("No EtherCAT PDO entries found in the ESI file."));
	return true;
}
