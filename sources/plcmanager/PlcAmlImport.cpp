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
#include "PlcAmlImport.h"

#include "container/qetzip.h"

#include <QFile>
#include <functional>
#include <QHash>
#include <QSet>
#include <QXmlStreamReader>

namespace {

const qint64 MaxAmlBytes = qint64(64) * 1024 * 1024;
const int MaxAmlNodes = 200000;

bool setError(QString *error, const QString &message)
{
	if (error)
		*error = message;
	return false;
}

struct AmlNode
{
	QString name;
	QString id;
	QString role_hint;
	QHash<QString, QString> attributes;
	QList<int> children;
	int parent = -1;
};

QString attributeValue(const AmlNode &node, const QStringList &names)
{
	for (auto it = node.attributes.cbegin() ; it != node.attributes.cend() ; ++it) {
		for (const QString &name : names) {
			if (it.key().compare(name, Qt::CaseInsensitive) == 0
					|| it.key().endsWith(QLatin1Char('.') + name, Qt::CaseInsensitive))
				return it.value().trimmed();
		}
	}
	return QString();
}

QString nodeHint(const AmlNode &node)
{
	return (node.name + QLatin1Char(' ') + node.role_hint + QLatin1Char(' ')
			+ QStringList(node.attributes.keys()).join(QLatin1Char(' '))).toLower();
}

enum class AmlKind { Unknown, Channel, Module, Device, Station };

AmlKind hintKind(const AmlNode &node)
{
	const QString hint = nodeHint(node);
	if (hint.contains(QStringLiteral("channel"))
			|| hint.contains(QStringLiteral("kanal"))
			|| hint.contains(QStringLiteral("port")))
		return AmlKind::Channel;
	if (hint.contains(QStringLiteral("module"))
			|| hint.contains(QStringLiteral("modul"))
			|| hint.contains(QStringLiteral("deviceitem"))
			|| hint.contains(QStringLiteral("card")))
		return AmlKind::Module;
	if (hint.contains(QStringLiteral("device"))
			|| hint.contains(QStringLiteral("geraet"))
			|| hint.contains(QStringLiteral("cpu"))
			|| hint.contains(QStringLiteral("controller"))
			|| hint.contains(QStringLiteral("rack")))
		return AmlKind::Device;
	if (hint.contains(QStringLiteral("station"))
			|| hint.contains(QStringLiteral("anlage"))
			|| hint.contains(QStringLiteral("plant"))
			|| hint.contains(QStringLiteral("line")))
		return AmlKind::Station;
	return AmlKind::Unknown;
}

AmlKind classifyNode(const QVector<AmlNode> &nodes, int index,
					 QVector<int> *memo)
{
	if (index < 0 || index >= nodes.size())
		return AmlKind::Unknown;
	if (memo->at(index) >= 0)
		return static_cast<AmlKind>(memo->at(index));
	const AmlNode &node = nodes.at(index);
	AmlKind result = AmlKind::Unknown;
	if (!node.children.isEmpty()) {
		bool has_channel = false;
		bool has_module = false;
		bool has_device = false;
		bool has_station = false;
		for (const int child : node.children) {
			const AmlKind kind = classifyNode(nodes, child, memo);
			has_channel = has_channel || kind == AmlKind::Channel;
			has_module = has_module || kind == AmlKind::Module;
			has_device = has_device || kind == AmlKind::Device;
			has_station = has_station || kind == AmlKind::Station;
		}
		if (has_channel)
			result = AmlKind::Module;
		else if (has_module)
			result = AmlKind::Device;
		else if (has_device || has_station)
			result = AmlKind::Station;
	}
	if (result == AmlKind::Unknown) {
		result = hintKind(node);
		if (result == AmlKind::Unknown && node.children.isEmpty()) {
			const bool has_channel_fields = !attributeValue(node,
					{QStringLiteral("Address"), QStringLiteral("StartAddress"),
					 QStringLiteral("Tag"), QStringLiteral("ChannelNumber"),
					 QStringLiteral("Channel")}).isEmpty();
			if (has_channel_fields)
				result = AmlKind::Channel;
		}
	}
	(*memo)[index] = int(result);
	return result;
}

QString inferIoType(const QString &io_raw, const QString &node_name)
{
	const QString io = io_raw.trimmed().toLower();
	if (io == QLatin1String("di") || io == QLatin1String("digital input")
			|| io == QLatin1String("input") || io == QLatin1String("in")
			|| io == QLatin1String("i") || io == QLatin1String("e"))
		return QStringLiteral("input");
	if (io == QLatin1String("do") || io == QLatin1String("digital output")
			|| io == QLatin1String("output") || io == QLatin1String("out")
			|| io == QLatin1String("q") || io == QLatin1String("a"))
		return QStringLiteral("output");
	if (io == QLatin1String("ai") || io == QLatin1String("analog input"))
		return QStringLiteral("input");
	if (io == QLatin1String("ao") || io == QLatin1String("analog output"))
		return QStringLiteral("output");
	const QString name = node_name.toLower();
	if (name.contains(QStringLiteral("ai"))
			|| name.contains(QStringLiteral("analog input")))
		return QStringLiteral("input");
	if (name.contains(QStringLiteral("ao"))
			|| name.contains(QStringLiteral("analog output")))
		return QStringLiteral("output");
	if (name.contains(QStringLiteral("do"))
			|| name.contains(QStringLiteral("output")))
		return QStringLiteral("output");
	if (name.contains(QStringLiteral("di"))
			|| name.contains(QStringLiteral("input")))
		return QStringLiteral("input");
	return io_raw.trimmed();
}

QString inferSignalKind(const QString &signal_raw, const QString &io_raw,
						const QString &node_name)
{
	const QString signal = signal_raw.trimmed().toLower();
	if (!signal.isEmpty())
		return signal;
	const QString hint = (io_raw + QLatin1Char(' ') + node_name).toLower();
	if (hint.contains(QStringLiteral("analog"))
			|| hint.startsWith(QStringLiteral("ai"))
			|| hint.startsWith(QStringLiteral("ao")))
		return QStringLiteral("analog");
	return QStringLiteral("digital");
}

struct RowContext
{
	QString station;
	QString plant;
	QString location;
	QString device;
	QString device_type;
	QString module;
	QString module_type;
	QString module_order;
	QString slot;
};

} // namespace

bool PlcAmlImport::readFile(const QString &path, PlcTableData *data,
							QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, QLatin1String("No import result."));
	QByteArray xml;
	QString source_name = path;
	if (path.endsWith(QStringLiteral(".amlx"), Qt::CaseInsensitive)
			|| path.endsWith(QStringLiteral(".zip"), Qt::CaseInsensitive)) {
		QList<QetZip::Entry> entries;
		if (!QetZip::read(path, &entries, error))
			return false;
		for (const QetZip::Entry &entry : entries) {
			if (entry.name.endsWith(QStringLiteral(".aml"), Qt::CaseInsensitive)
					|| entry.name.endsWith(QStringLiteral(".xml"), Qt::CaseInsensitive)) {
				xml = entry.data;
				source_name = entry.name;
				break;
			}
		}
		if (xml.isEmpty())
			return setError(error, QLatin1String("No .aml file found in the .amlx archive."));
	} else {
		QFile file(path);
		if (!file.open(QIODevice::ReadOnly))
			return setError(error, file.errorString());
		if (file.size() > MaxAmlBytes)
			return setError(error, QLatin1String("AML file is too large."));
		xml = file.readAll();
	}
	return readXml(xml, source_name, data, error);
}

bool PlcAmlImport::readXml(const QByteArray &xml, const QString &source_name,
						   PlcTableData *data, QString *error)
{
	if (error)
		error->clear();
	if (!data)
		return setError(error, QLatin1String("No import result."));
	if (xml.size() > MaxAmlBytes)
		return setError(error, QLatin1String("AML file is too large."));
	data->headers.clear();
	data->rows.clear();
	data->row_numbers.clear();
	data->warnings.clear();
	data->source_path = source_name;
	data->sheet_name.clear();

	QVector<AmlNode> nodes;
	QList<int> element_stack;
	QStringList attribute_stack;
	QList<QString> attribute_values;
	bool in_value = false;
	bool in_instance_hierarchy = false;
	int hierarchy_depth = 0;
	QString instance_name;
	QXmlStreamReader reader(xml);
	auto add_node = [&](const QXmlStreamAttributes &attrs) {
		AmlNode node;
		node.name = attrs.value(QStringLiteral("Name")).toString().trimmed();
		node.id = attrs.value(QStringLiteral("ID")).toString().trimmed();
		node.role_hint = attrs.value(QStringLiteral("RefBaseSystemUnitPath")).toString().trimmed();
		node.parent = element_stack.isEmpty() ? -1 : element_stack.last();
		const int index = nodes.size();
		nodes.append(node);
		if (node.parent >= 0)
			nodes[node.parent].children.append(index);
		element_stack.append(index);
	};
	while (!reader.atEnd()) {
		reader.readNext();
		if (reader.isStartElement()) {
			const QString name = reader.name().toString();
			if (name == QLatin1String("InstanceHierarchy")) {
				in_instance_hierarchy = true;
				++hierarchy_depth;
				instance_name = reader.attributes().value(
							QStringLiteral("Name")).toString().trimmed();
			} else if (in_instance_hierarchy && name == QLatin1String("InternalElement")) {
				add_node(reader.attributes());
				if (nodes.size() > MaxAmlNodes)
					return setError(error, QLatin1String("AML file has too many elements."));
			} else if (in_instance_hierarchy && name == QLatin1String("RoleRequirements")
					   && !element_stack.isEmpty()) {
				const QString role = reader.attributes().value(
							QStringLiteral("RefBaseRoleClassPath")).toString();
				if (!role.isEmpty()) {
					AmlNode &node = nodes[element_stack.last()];
					if (!node.role_hint.isEmpty())
						node.role_hint += QLatin1Char(' ');
					node.role_hint += role;
				}
			} else if (in_instance_hierarchy && name == QLatin1String("Attribute")) {
				attribute_stack.append(reader.attributes().value(
							QStringLiteral("Name")).toString().trimmed());
				attribute_values.append(QString());
			} else if (in_instance_hierarchy && name == QLatin1String("Value")
					   && !attribute_stack.isEmpty()) {
				in_value = true;
			}
		} else if (reader.isCharacters()) {
			if (in_value && !attribute_values.isEmpty())
				attribute_values.last() += reader.text();
		} else if (reader.isEndElement()) {
			const QString name = reader.name().toString();
			if (name == QLatin1String("Value")) {
				in_value = false;
			} else if (name == QLatin1String("Attribute")
					   && !attribute_stack.isEmpty()) {
				const QString attr_name = attribute_stack.takeLast();
				const QString value = attribute_values.takeLast().trimmed();
				if (!element_stack.isEmpty() && !attr_name.isEmpty()
						&& !value.isEmpty())
					nodes[element_stack.last()].attributes.insert(attr_name, value);
			} else if (name == QLatin1String("InternalElement")
					   && in_instance_hierarchy && !element_stack.isEmpty()) {
				element_stack.removeLast();
			} else if (name == QLatin1String("InstanceHierarchy")) {
				if (hierarchy_depth > 0)
					--hierarchy_depth;
				if (hierarchy_depth == 0)
					in_instance_hierarchy = false;
			}
		}
	}
	if (reader.hasError())
		return setError(error, QStringLiteral("AML XML error at %1:%2: %3")
						.arg(reader.lineNumber()).arg(reader.columnNumber())
						.arg(reader.errorString()));
	if (nodes.isEmpty())
		return setError(error, QLatin1String("No InstanceHierarchy elements found in AML file."));

	QVector<int> memo(nodes.size(), -1);
	data->headers = {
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
	QHash<QString, int> channel_counters;
	int row_number = 1;
	const auto emit_row = [&](const AmlNode &node, RowContext context) {
		const QString attr_station = attributeValue(node,
				{QStringLiteral("Station"), QStringLiteral("StationName")});
		if (!attr_station.isEmpty())
			context.station = attr_station;
		const QString attr_plant = attributeValue(node, {QStringLiteral("Plant")});
		if (!attr_plant.isEmpty())
			context.plant = attr_plant;
		const QString attr_location = attributeValue(node, {QStringLiteral("Location")});
		if (!attr_location.isEmpty())
			context.location = attr_location;
		const QString attr_device = attributeValue(node,
				{QStringLiteral("Device"), QStringLiteral("DeviceName"),
				 QStringLiteral("CPU")});
		if (!attr_device.isEmpty())
			context.device = attr_device;
		const QString attr_module = attributeValue(node,
				{QStringLiteral("Module"), QStringLiteral("ModuleName")});
		if (!attr_module.isEmpty())
			context.module = attr_module;
		const QString slot = attributeValue(node,
				{QStringLiteral("Slot"), QStringLiteral("Steckplatz"),
				 QStringLiteral("Position"), QStringLiteral("Rack")});
		if (!slot.isEmpty())
			context.slot = slot;
		if (context.station.isEmpty())
			context.station = instance_name.isEmpty() ? QStringLiteral("Station_1")
													  : instance_name;
		if (context.device.isEmpty())
			context.device = QStringLiteral("Device_1");
		if (context.module.isEmpty())
			context.module = QStringLiteral("Module");
		const QString channel_text = attributeValue(node,
				{QStringLiteral("ChannelNumber"), QStringLiteral("Channel"),
				 QStringLiteral("Number"), QStringLiteral("KanalNummer")});
		bool number_ok = false;
		int channel_number = channel_text.toInt(&number_ok);
		const QString counter_key = context.station + QLatin1Char('/')
				+ context.device + QLatin1Char('/') + context.module;
		if (!number_ok) {
			channel_number = channel_counters.value(counter_key, 0);
		}
		channel_counters.insert(counter_key, qMax(channel_number + 1,
												  channel_counters.value(counter_key, 0)));
		const QString io_raw = attributeValue(node,
				{QStringLiteral("IOType"), QStringLiteral("Direction"),
				 QStringLiteral("Richtung"), QStringLiteral("ChannelType")});
		const QString io_type = inferIoType(io_raw, node.name);
		const QString signal_kind = inferSignalKind(attributeValue(node,
				{QStringLiteral("SignalKind"), QStringLiteral("SignalType"),
				 QStringLiteral("Signalart")}), io_raw, node.name);
		const int original_row = row_number++;
		data->rows << QStringList{
			context.station, context.plant, context.location, context.device,
			context.slot, context.module, context.module_type,
			context.module_order, QString::number(channel_number), io_type,
			signal_kind, attributeValue(node, {QStringLiteral("DataType"),
					QStringLiteral("Datentyp")}),
			attributeValue(node, {QStringLiteral("Address"),
					QStringLiteral("StartAddress"), QStringLiteral("Adresse")}),
			attributeValue(node, {QStringLiteral("Tag"), QStringLiteral("TagName"),
					QStringLiteral("Symbol"), QStringLiteral("Bezeichnung")}),
			attributeValue(node, {QStringLiteral("FunctionText"),
					QStringLiteral("Function"), QStringLiteral("Funktion"),
					QStringLiteral("Funktionstext")}),
			attributeValue(node, {QStringLiteral("Comment"),
					QStringLiteral("Description"), QStringLiteral("Kommentar"),
					QStringLiteral("Bemerkung")}),
			attributeValue(node, {QStringLiteral("Terminal"),
					QStringLiteral("TerminalName"), QStringLiteral("Klemme"),
					QStringLiteral("Port"), QStringLiteral("Connector")})
		};
		data->row_numbers << original_row;
	};

	const std::function<void(int, RowContext)> walk =
			[&](int index, RowContext context) {
		if (index < 0 || index >= nodes.size())
			return;
		const AmlNode &node = nodes.at(index);
		const AmlKind kind = classifyNode(nodes, index, &memo);
		if (kind == AmlKind::Station) {
			bool wrapper = false;
			for (const int child : node.children)
				if (classifyNode(nodes, child, &memo) == AmlKind::Station)
					wrapper = true;
			if (!wrapper) {
				const QString station = attributeValue(node,
						{QStringLiteral("Station"), QStringLiteral("StationName")});
				context.station = station.isEmpty() ? node.name : station;
				const QString plant = attributeValue(node, {QStringLiteral("Plant")});
				if (!plant.isEmpty())
					context.plant = plant;
				const QString location = attributeValue(node,
						{QStringLiteral("Location")});
				if (!location.isEmpty())
					context.location = location;
			}
			for (const int child : node.children)
				walk(child, context);
			return;
		}
		if (kind == AmlKind::Device) {
			const QString device = attributeValue(node,
					{QStringLiteral("Device"), QStringLiteral("DeviceName"),
					 QStringLiteral("CPU")});
			context.device = device.isEmpty() ? node.name : device;
			const QString type = attributeValue(node,
					{QStringLiteral("DeviceType"), QStringLiteral("CPUType"),
					 QStringLiteral("Type")});
			if (!type.isEmpty())
				context.device_type = type;
			for (const int child : node.children)
				walk(child, context);
			return;
		}
		if (kind == AmlKind::Module) {
			const QString module = attributeValue(node,
					{QStringLiteral("Module"), QStringLiteral("ModuleName")});
			context.module = module.isEmpty() ? node.name : module;
			context.module_type = attributeValue(node,
					{QStringLiteral("ModuleType"), QStringLiteral("Type")});
			context.module_order = attributeValue(node,
					{QStringLiteral("OrderNumber"), QStringLiteral("Bestellnummer"),
					 QStringLiteral("ArticleNumber")});
			const QString slot = attributeValue(node,
					{QStringLiteral("Slot"), QStringLiteral("Steckplatz"),
					 QStringLiteral("Position"), QStringLiteral("Rack")});
			if (!slot.isEmpty())
				context.slot = slot;
			for (const int child : node.children) {
				if (classifyNode(nodes, child, &memo) == AmlKind::Channel)
					emit_row(nodes.at(child), context);
				else
					walk(child, context);
			}
			return;
		}
		if (kind == AmlKind::Channel) {
			emit_row(node, context);
			return;
		}
		for (const int child : node.children)
			walk(child, context);
	};

	RowContext initial;
	initial.station = instance_name;
	for (int i = 0 ; i < nodes.size() ; ++i)
		if (nodes.at(i).parent < 0)
			walk(i, initial);
	if (data->rows.isEmpty())
		return setError(error, QLatin1String("No PLC channels found in the AML file."));
	return true;
}
