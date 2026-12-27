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
#include "PlcModel.h"

#include <autoNum/assignvariables.h>

#include <QDebug>
#include <QSet>

namespace {

void setString(QDomElement &element, const QString &name, const QString &value)
{
	if (!value.isEmpty())
		element.setAttribute(name, value);
}

void setUuid(QDomElement &element, const QString &name, const QUuid &uuid)
{
	if (!uuid.isNull())
		element.setAttribute(name, uuid.toString());
}

void setOptionalInt(QDomElement &element, const QString &name,
					 const std::optional<int> &value)
{
	if (value)
		element.setAttribute(name, QString::number(*value));
}

void setOptionalDouble(QDomElement &element, const QString &name,
						const std::optional<double> &value)
{
	if (value)
		element.setAttribute(name, QString::number(*value, 'g', 17));
}

std::optional<int> optionalInt(const QDomElement &element, const QString &name)
{
	if (!element.hasAttribute(name))
		return std::nullopt;
	bool ok = false;
	const int value = element.attribute(name).toInt(&ok);
	return ok ? std::optional<int>(value) : std::nullopt;
}

std::optional<double> optionalDouble(const QDomElement &element, const QString &name)
{
	if (!element.hasAttribute(name))
		return std::nullopt;
	bool ok = false;
	const double value = element.attribute(name).toDouble(&ok);
	return ok ? std::optional<double>(value) : std::nullopt;
}

void readUnknownAttributes(const QDomElement &element, const QSet<QString> &known,
						   QMap<QString, QString> &unknown)
{
	const QDomNamedNodeMap attributes = element.attributes();
	for (int i = 0 ; i < attributes.count() ; ++i) {
		const QString name = attributes.item(i).nodeName();
		if (!known.contains(name))
			unknown.insert(name, element.attribute(name));
	}
}

void writeUnknownAttributes(QDomElement &element, const QMap<QString, QString> &unknown)
{
	for (auto it = unknown.constBegin() ; it != unknown.constEnd() ; ++it)
		element.setAttribute(it.key(), it.value());
}

void readUnknownChildren(const QDomElement &element, const QSet<QString> &known,
						 QStringList &unknown)
{
	for (QDomElement child = element.firstChildElement() ; !child.isNull() ;
		 child = child.nextSiblingElement()) {
		if (known.contains(child.tagName()))
			continue;
		QString text;
		QTextStream stream(&text);
		child.save(stream, -1);
		unknown.append(text);
	}
}

void writeUnknownChildren(QDomDocument &document, QDomElement &element,
						  const QStringList &unknown)
{
	for (const QString &text : unknown) {
		QDomDocument part;
		if (!part.setContent(text, QDomDocument::ParseOption::PreserveSpacingOnlyNodes))
			continue;
		const QDomElement node = part.documentElement();
		if (!node.isNull())
			element.appendChild(document.importNode(node, true));
	}
}

QUuid uniqueUuid(const QDomElement &element, QSet<QUuid> &seen, const QString &what)
{
	const QString text = element.attribute(QStringLiteral("uuid"));
	QUuid uuid(text);
	if (uuid.isNull()) {
		uuid = QUuid::createUuid();
		qWarning().noquote() << QStringLiteral("PLC manager: %1 has no uuid, assigning %2")
									.arg(what, uuid.toString());
	} else if (seen.contains(uuid)) {
		uuid = QUuid::createUuid();
		qWarning().noquote() << QStringLiteral("PLC manager: %1 has a duplicate uuid, assigning %2")
									.arg(what, uuid.toString());
	}
	seen.insert(uuid);
	return uuid;
}

QDomElement terminalToXml(const PlcTerminal &terminal, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_terminal"));
	element.setAttribute(QStringLiteral("uuid"), terminal.uuid.toString());
	setString(element, QStringLiteral("connector"), terminal.connector);
	setString(element, QStringLiteral("number"), terminal.number);
	setString(element, QStringLiteral("name"), terminal.name);
	setString(element, QStringLiteral("kind"), terminal.kind);
	setString(element, QStringLiteral("description"), terminal.description);
	setString(element, QStringLiteral("comment"), terminal.comment);
	writeUnknownAttributes(element, terminal.unknown_attributes);
	writeUnknownChildren(document, element, terminal.unknown_children);
	return element;
}

PlcTerminal terminalFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcTerminal terminal;
	terminal.uuid = uniqueUuid(element, seen, QStringLiteral("plc_terminal"));
	terminal.connector = element.attribute(QStringLiteral("connector"));
	terminal.number = element.attribute(QStringLiteral("number"));
	terminal.name = element.attribute(QStringLiteral("name"));
	terminal.kind = element.attribute(QStringLiteral("kind"));
	terminal.description = element.attribute(QStringLiteral("description"));
	terminal.comment = element.attribute(QStringLiteral("comment"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("connector"), QStringLiteral("number"),
		QStringLiteral("name"), QStringLiteral("kind"), QStringLiteral("description"),
		QStringLiteral("comment")};
	readUnknownAttributes(element, known_attributes, terminal.unknown_attributes);
	readUnknownChildren(element, {}, terminal.unknown_children);
	return terminal;
}

QDomElement channelToXml(const PlcChannel &channel, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_channel"));
	element.setAttribute(QStringLiteral("uuid"), channel.uuid.toString());
	element.setAttribute(QStringLiteral("number"), QString::number(channel.number));
	setString(element, QStringLiteral("io_type"), channel.io_type);
	setString(element, QStringLiteral("signal_kind"), channel.signal_kind);
	setString(element, QStringLiteral("data_type"), channel.data_type);
	setString(element, QStringLiteral("address"), channel.address);
	setOptionalInt(element, QStringLiteral("address_offset"), channel.address_offset);
	setOptionalInt(element, QStringLiteral("address_length"), channel.address_length);
	setString(element, QStringLiteral("tag"), channel.tag);
	setString(element, QStringLiteral("function_text"), channel.function_text);
	setString(element, QStringLiteral("comment"), channel.comment);
	setString(element, QStringLiteral("scale_min"), channel.scale_min);
	setString(element, QStringLiteral("scale_max"), channel.scale_max);
	setString(element, QStringLiteral("scale_offset"), channel.scale_offset);
	setString(element, QStringLiteral("scale_factor"), channel.scale_factor);
	setString(element, QStringLiteral("unit"), channel.unit);
	setString(element, QStringLiteral("status"), channel.status);
	setUuid(element, QStringLiteral("terminal_uuid"), channel.terminal_uuid);
	writeUnknownAttributes(element, channel.unknown_attributes);
	writeUnknownChildren(document, element, channel.unknown_children);
	return element;
}

QDomElement moduleToXml(const PlcModule &module, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_module"));
	element.setAttribute(QStringLiteral("uuid"), module.uuid.toString());
	setString(element, QStringLiteral("name"), module.name);
	setString(element, QStringLiteral("position"), module.position);
	setString(element, QStringLiteral("manufacturer"), module.manufacturer);
	setString(element, QStringLiteral("type"), module.type);
	setString(element, QStringLiteral("order_number"), module.order_number);
	setString(element, QStringLiteral("comment"), module.comment);
	setString(element, QStringLiteral("label"), module.label);
	setUuid(element, QStringLiteral("catalog_uuid"), module.catalog_uuid);
	setUuid(element, QStringLiteral("catalog_module_uuid"), module.catalog_module_uuid);
	setOptionalInt(element, QStringLiteral("catalog_version"), module.catalog_version);
	setString(element, QStringLiteral("catalog_name"), module.catalog_name);
	writeUnknownAttributes(element, module.unknown_attributes);
	for (const PlcTerminal &terminal : module.terminals)
		element.appendChild(terminalToXml(terminal, document));
	for (const PlcChannel &channel : module.channels)
		element.appendChild(channelToXml(channel, document));
	writeUnknownChildren(document, element, module.unknown_children);
	return element;
}

QDomElement deviceToXml(const PlcDevice &device, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_device"));
	element.setAttribute(QStringLiteral("uuid"), device.uuid.toString());
	setString(element, QStringLiteral("kind"), device.kind);
	setString(element, QStringLiteral("name"), device.name);
	setString(element, QStringLiteral("manufacturer"), device.manufacturer);
	setString(element, QStringLiteral("type"), device.type);
	setString(element, QStringLiteral("order_number"), device.order_number);
	setUuid(element, QStringLiteral("address_owner_uuid"), device.address_owner_uuid);
	setUuid(element, QStringLiteral("parent_uuid"), device.parent_uuid);
	setString(element, QStringLiteral("comment"), device.comment);
	setString(element, QStringLiteral("label"), device.label);
	writeUnknownAttributes(element, device.unknown_attributes);
	for (const PlcTerminal &terminal : device.terminals)
		element.appendChild(terminalToXml(terminal, document));
	for (const PlcModule &module : device.modules)
		element.appendChild(moduleToXml(module, document));
	writeUnknownChildren(document, element, device.unknown_children);
	return element;
}

QDomElement stationToXml(const PlcStation &station, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_station"));
	element.setAttribute(QStringLiteral("uuid"), station.uuid.toString());
	setString(element, QStringLiteral("name"), station.name);
	setString(element, QStringLiteral("comment"), station.comment);
	setString(element, QStringLiteral("plant"), station.plant);
	setString(element, QStringLiteral("location"), station.location);
	setString(element, QStringLiteral("higher_plant"), station.higher_plant);
	setString(element, QStringLiteral("higher_location"), station.higher_location);
	writeUnknownAttributes(element, station.unknown_attributes);
	for (const PlcDevice &device : station.devices)
		element.appendChild(deviceToXml(device, document));
	writeUnknownChildren(document, element, station.unknown_children);
	return element;
}

QDomElement placementToXml(const PlcPlacement &placement, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_placement"));
	element.setAttribute(QStringLiteral("uuid"), placement.uuid.toString());
	setUuid(element, QStringLiteral("model_uuid"), placement.model_uuid);
	setUuid(element, QStringLiteral("template_uuid"), placement.template_uuid);
	setString(element, QStringLiteral("template_id"), placement.template_id);
	setOptionalInt(element, QStringLiteral("template_version"), placement.template_version);
	setUuid(element, QStringLiteral("folio_uuid"), placement.folio_uuid);
	setOptionalDouble(element, QStringLiteral("x"), placement.x);
	setOptionalDouble(element, QStringLiteral("y"), placement.y);
	setString(element, QStringLiteral("role"), placement.role);
	setUuid(element, QStringLiteral("element_uuid"), placement.element_uuid);
	setString(element, QStringLiteral("visibility"), placement.visibility);
	setString(element, QStringLiteral("filter"), placement.filter);
	writeUnknownAttributes(element, placement.unknown_attributes);
	writeUnknownChildren(document, element, placement.unknown_children);
	return element;
}

QDomElement terminalRefToXml(const PlcTerminalRef &ref, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_terminal_ref"));
	element.setAttribute(QStringLiteral("uuid"), ref.uuid.toString());
	setUuid(element, QStringLiteral("channel_uuid"), ref.channel_uuid);
	setUuid(element, QStringLiteral("strip_uuid"), ref.strip_uuid);
	setUuid(element, QStringLiteral("terminal_uuid"), ref.terminal_uuid);
	setUuid(element, QStringLiteral("element_uuid"), ref.element_uuid);
	setString(element, QStringLiteral("role"), ref.role);
	setString(element, QStringLiteral("comment"), ref.comment);
	writeUnknownAttributes(element, ref.unknown_attributes);
	writeUnknownChildren(document, element, ref.unknown_children);
	return element;
}

QDomElement targetRefToXml(const PlcTargetRef &ref, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_target_ref"));
	element.setAttribute(QStringLiteral("uuid"), ref.uuid.toString());
	setUuid(element, QStringLiteral("channel_uuid"), ref.channel_uuid);
	setUuid(element, QStringLiteral("target_uuid"), ref.target_uuid);
	setString(element, QStringLiteral("role"), ref.role);
	setString(element, QStringLiteral("comment"), ref.comment);
	writeUnknownAttributes(element, ref.unknown_attributes);
	writeUnknownChildren(document, element, ref.unknown_children);
	return element;
}

QDomElement addressSchemeToXml(const PlcAddressSchemeConfig &scheme, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_address_scheme"));
	element.setAttribute(QStringLiteral("uuid"), scheme.uuid.toString());
	setUuid(element, QStringLiteral("device_uuid"), scheme.device_uuid);
	setString(element, QStringLiteral("scheme_id"), scheme.scheme_id);
	setOptionalInt(element, QStringLiteral("scheme_version"), scheme.scheme_version);
	setString(element, QStringLiteral("start_address"), scheme.start_address);
	setString(element, QStringLiteral("end_address"), scheme.end_address);
	setString(element, QStringLiteral("comment"), scheme.comment);
	writeUnknownAttributes(element, scheme.unknown_attributes);
	writeUnknownChildren(document, element, scheme.unknown_children);
	return element;
}

PlcChannel channelFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcChannel channel;
	channel.uuid = uniqueUuid(element, seen, QStringLiteral("plc_channel"));
	channel.number = element.attribute(QStringLiteral("number")).toInt();
	channel.io_type = element.attribute(QStringLiteral("io_type"));
	channel.signal_kind = element.attribute(QStringLiteral("signal_kind"));
	channel.data_type = element.attribute(QStringLiteral("data_type"));
	channel.address = element.attribute(QStringLiteral("address"));
	channel.address_offset = optionalInt(element, QStringLiteral("address_offset"));
	channel.address_length = optionalInt(element, QStringLiteral("address_length"));
	channel.tag = element.attribute(QStringLiteral("tag"));
	channel.function_text = element.attribute(QStringLiteral("function_text"));
	channel.comment = element.attribute(QStringLiteral("comment"));
	channel.scale_min = element.attribute(QStringLiteral("scale_min"));
	channel.scale_max = element.attribute(QStringLiteral("scale_max"));
	channel.scale_offset = element.attribute(QStringLiteral("scale_offset"));
	channel.scale_factor = element.attribute(QStringLiteral("scale_factor"));
	channel.unit = element.attribute(QStringLiteral("unit"));
	channel.status = element.attribute(QStringLiteral("status"));
	channel.terminal_uuid = QUuid(element.attribute(QStringLiteral("terminal_uuid")));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("number"), QStringLiteral("io_type"),
		QStringLiteral("signal_kind"), QStringLiteral("data_type"), QStringLiteral("address"),
		QStringLiteral("address_offset"), QStringLiteral("address_length"), QStringLiteral("tag"),
		QStringLiteral("function_text"), QStringLiteral("comment"), QStringLiteral("scale_min"),
		QStringLiteral("scale_max"), QStringLiteral("scale_offset"), QStringLiteral("scale_factor"),
		QStringLiteral("unit"), QStringLiteral("status"), QStringLiteral("terminal_uuid")};
	readUnknownAttributes(element, known_attributes, channel.unknown_attributes);
	readUnknownChildren(element, {}, channel.unknown_children);
	return channel;
}

PlcModule moduleFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcModule module;
	module.uuid = uniqueUuid(element, seen, QStringLiteral("plc_module"));
	module.name = element.attribute(QStringLiteral("name"));
	module.position = element.attribute(QStringLiteral("position"));
	module.manufacturer = element.attribute(QStringLiteral("manufacturer"));
	module.type = element.attribute(QStringLiteral("type"));
	module.order_number = element.attribute(QStringLiteral("order_number"));
	module.comment = element.attribute(QStringLiteral("comment"));
	module.label = element.attribute(QStringLiteral("label"));
	module.catalog_uuid = QUuid(element.attribute(QStringLiteral("catalog_uuid")));
	module.catalog_module_uuid = QUuid(element.attribute(QStringLiteral("catalog_module_uuid")));
	module.catalog_version = optionalInt(element, QStringLiteral("catalog_version"));
	module.catalog_name = element.attribute(QStringLiteral("catalog_name"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("name"), QStringLiteral("position"),
		QStringLiteral("manufacturer"), QStringLiteral("type"), QStringLiteral("order_number"),
		QStringLiteral("comment"), QStringLiteral("label"),
		QStringLiteral("catalog_uuid"), QStringLiteral("catalog_module_uuid"),
		QStringLiteral("catalog_version"), QStringLiteral("catalog_name")};
	readUnknownAttributes(element, known_attributes, module.unknown_attributes);
	static const QSet<QString> known_children{
		QStringLiteral("plc_terminal"), QStringLiteral("plc_channel")};
	readUnknownChildren(element, known_children, module.unknown_children);
	for (QDomElement child = element.firstChildElement(QStringLiteral("plc_terminal")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_terminal")))
		module.terminals.append(terminalFromXml(child, seen));
	for (QDomElement child = element.firstChildElement(QStringLiteral("plc_channel")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_channel")))
		module.channels.append(channelFromXml(child, seen));
	return module;
}

PlcDevice deviceFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcDevice device;
	device.uuid = uniqueUuid(element, seen, QStringLiteral("plc_device"));
	device.kind = element.attribute(QStringLiteral("kind"));
	device.name = element.attribute(QStringLiteral("name"));
	device.manufacturer = element.attribute(QStringLiteral("manufacturer"));
	device.type = element.attribute(QStringLiteral("type"));
	device.order_number = element.attribute(QStringLiteral("order_number"));
	device.address_owner_uuid = QUuid(element.attribute(QStringLiteral("address_owner_uuid")));
	device.parent_uuid = QUuid(element.attribute(QStringLiteral("parent_uuid")));
	device.comment = element.attribute(QStringLiteral("comment"));
	device.label = element.attribute(QStringLiteral("label"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("kind"), QStringLiteral("name"),
		QStringLiteral("manufacturer"), QStringLiteral("type"), QStringLiteral("order_number"),
		QStringLiteral("address_owner_uuid"), QStringLiteral("parent_uuid"),
		QStringLiteral("comment"), QStringLiteral("label")};
	readUnknownAttributes(element, known_attributes, device.unknown_attributes);
	static const QSet<QString> known_children{
		QStringLiteral("plc_terminal"), QStringLiteral("plc_module")};
	readUnknownChildren(element, known_children, device.unknown_children);
	for (QDomElement child = element.firstChildElement(QStringLiteral("plc_terminal")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_terminal")))
		device.terminals.append(terminalFromXml(child, seen));
	for (QDomElement child = element.firstChildElement(QStringLiteral("plc_module")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_module")))
		device.modules.append(moduleFromXml(child, seen));
	return device;
}

PlcStation stationFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcStation station;
	station.uuid = uniqueUuid(element, seen, QStringLiteral("plc_station"));
	station.name = element.attribute(QStringLiteral("name"));
	station.comment = element.attribute(QStringLiteral("comment"));
	station.plant = element.attribute(QStringLiteral("plant"));
	if (station.plant.isEmpty())
		station.plant = element.attribute(QStringLiteral("designation"));
	station.location = element.attribute(QStringLiteral("location"));
	station.higher_plant = element.attribute(QStringLiteral("higher_plant"));
	station.higher_location = element.attribute(QStringLiteral("higher_location"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("name"), QStringLiteral("comment"),
		QStringLiteral("plant"), QStringLiteral("location"), QStringLiteral("designation"),
		QStringLiteral("higher_plant"), QStringLiteral("higher_location")};
	readUnknownAttributes(element, known_attributes, station.unknown_attributes);
	static const QSet<QString> known_children{QStringLiteral("plc_device")};
	readUnknownChildren(element, known_children, station.unknown_children);
	for (QDomElement child = element.firstChildElement(QStringLiteral("plc_device")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_device")))
		station.devices.append(deviceFromXml(child, seen));
	return station;
}

PlcPlacement placementFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcPlacement placement;
	placement.uuid = uniqueUuid(element, seen, QStringLiteral("plc_placement"));
	placement.model_uuid = QUuid(element.attribute(QStringLiteral("model_uuid")));
	placement.template_uuid = QUuid(element.attribute(QStringLiteral("template_uuid")));
	placement.template_id = element.attribute(QStringLiteral("template_id"));
	placement.template_version = optionalInt(element, QStringLiteral("template_version"));
	placement.folio_uuid = QUuid(element.attribute(QStringLiteral("folio_uuid")));
	placement.x = optionalDouble(element, QStringLiteral("x"));
	placement.y = optionalDouble(element, QStringLiteral("y"));
	placement.role = element.attribute(QStringLiteral("role"));
	placement.element_uuid = QUuid(element.attribute(QStringLiteral("element_uuid")));
	placement.visibility = element.attribute(QStringLiteral("visibility"));
	placement.filter = element.attribute(QStringLiteral("filter"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("model_uuid"), QStringLiteral("template_uuid"),
		QStringLiteral("template_id"), QStringLiteral("template_version"),
		QStringLiteral("folio_uuid"), QStringLiteral("x"),
		QStringLiteral("y"), QStringLiteral("role"), QStringLiteral("element_uuid"),
		QStringLiteral("visibility"), QStringLiteral("filter")};
	readUnknownAttributes(element, known_attributes, placement.unknown_attributes);
	readUnknownChildren(element, {}, placement.unknown_children);
	return placement;
}

PlcTerminalRef terminalRefFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcTerminalRef ref;
	ref.uuid = uniqueUuid(element, seen, QStringLiteral("plc_terminal_ref"));
	ref.channel_uuid = QUuid(element.attribute(QStringLiteral("channel_uuid")));
	ref.strip_uuid = QUuid(element.attribute(QStringLiteral("strip_uuid")));
	ref.terminal_uuid = QUuid(element.attribute(QStringLiteral("terminal_uuid")));
	ref.element_uuid = QUuid(element.attribute(QStringLiteral("element_uuid")));
	ref.role = element.attribute(QStringLiteral("role"));
	ref.comment = element.attribute(QStringLiteral("comment"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("channel_uuid"), QStringLiteral("strip_uuid"),
		QStringLiteral("terminal_uuid"), QStringLiteral("element_uuid"),
		QStringLiteral("role"), QStringLiteral("comment")};
	readUnknownAttributes(element, known_attributes, ref.unknown_attributes);
	readUnknownChildren(element, {}, ref.unknown_children);
	return ref;
}

PlcTargetRef targetRefFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcTargetRef ref;
	ref.uuid = uniqueUuid(element, seen, QStringLiteral("plc_target_ref"));
	ref.channel_uuid = QUuid(element.attribute(QStringLiteral("channel_uuid")));
	ref.target_uuid = QUuid(element.attribute(QStringLiteral("target_uuid")));
	ref.role = element.attribute(QStringLiteral("role"));
	ref.comment = element.attribute(QStringLiteral("comment"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("channel_uuid"), QStringLiteral("target_uuid"),
		QStringLiteral("role"), QStringLiteral("comment")};
	readUnknownAttributes(element, known_attributes, ref.unknown_attributes);
	readUnknownChildren(element, {}, ref.unknown_children);
	return ref;
}

PlcAddressSchemeConfig addressSchemeFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcAddressSchemeConfig scheme;
	scheme.uuid = uniqueUuid(element, seen, QStringLiteral("plc_address_scheme"));
	scheme.device_uuid = QUuid(element.attribute(QStringLiteral("device_uuid")));
	scheme.scheme_id = element.attribute(QStringLiteral("scheme_id"));
	scheme.scheme_version = optionalInt(element, QStringLiteral("scheme_version"));
	scheme.start_address = element.attribute(QStringLiteral("start_address"));
	scheme.end_address = element.attribute(QStringLiteral("end_address"));
	scheme.comment = element.attribute(QStringLiteral("comment"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("device_uuid"), QStringLiteral("scheme_id"),
		QStringLiteral("scheme_version"), QStringLiteral("start_address"),
		QStringLiteral("end_address"), QStringLiteral("comment")};
	readUnknownAttributes(element, known_attributes, scheme.unknown_attributes);
	readUnknownChildren(element, {}, scheme.unknown_children);
	return scheme;
}

} // namespace

PlcTerminal PlcTerminal::copied() const
{
	PlcTerminal copy = *this;
	copy.uuid = QUuid::createUuid();
	return copy;
}

QString PlcTerminal::designation() const
{
	if (!connector.isEmpty() && !number.isEmpty())
		return connector + QLatin1Char('.') + number;
	if (!connector.isEmpty())
		return connector;
	if (!number.isEmpty())
		return number;
	return name;
}

QString PlcTerminal::displayText() const
{
	const QString id = designation();
	if (!name.isEmpty() && name != id)
		return id.isEmpty() ? name : QStringLiteral("%1 (%2)").arg(id, name);
	return id;
}

bool PlcTerminal::operator==(const PlcTerminal &other) const
{
	return uuid == other.uuid && connector == other.connector
			&& number == other.number && name == other.name
			&& kind == other.kind && description == other.description
			&& comment == other.comment
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

PlcChannel PlcChannel::copied() const
{
	PlcChannel copy = *this;
	copy.uuid = QUuid::createUuid();
	return copy;
}

PlcPlacement PlcPlacement::copied() const
{
	PlcPlacement copy = *this;
	copy.uuid = QUuid::createUuid();
	return copy;
}

PlcTerminalRef PlcTerminalRef::copied() const
{
	PlcTerminalRef copy = *this;
	copy.uuid = QUuid::createUuid();
	return copy;
}

PlcTargetRef PlcTargetRef::copied() const
{
	PlcTargetRef copy = *this;
	copy.uuid = QUuid::createUuid();
	return copy;
}

PlcAddressSchemeConfig PlcAddressSchemeConfig::copied() const
{
	PlcAddressSchemeConfig copy = *this;
	copy.uuid = QUuid::createUuid();
	return copy;
}

bool PlcChannel::operator==(const PlcChannel &other) const
{
	return uuid == other.uuid && number == other.number && io_type == other.io_type
			&& signal_kind == other.signal_kind && data_type == other.data_type
			&& address == other.address && address_offset == other.address_offset
			&& address_length == other.address_length && tag == other.tag
			&& function_text == other.function_text && comment == other.comment
			&& scale_min == other.scale_min && scale_max == other.scale_max
			&& scale_offset == other.scale_offset && scale_factor == other.scale_factor
			&& unit == other.unit && status == other.status
			&& terminal_uuid == other.terminal_uuid
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcModule::operator==(const PlcModule &other) const
{
	return uuid == other.uuid && name == other.name && position == other.position
			&& manufacturer == other.manufacturer && type == other.type
			&& order_number == other.order_number && comment == other.comment
			&& label == other.label
			&& catalog_uuid == other.catalog_uuid
			&& catalog_module_uuid == other.catalog_module_uuid
			&& catalog_version == other.catalog_version
			&& catalog_name == other.catalog_name && terminals == other.terminals
			&& channels == other.channels
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcDevice::operator==(const PlcDevice &other) const
{
	return uuid == other.uuid && kind == other.kind && name == other.name
			&& manufacturer == other.manufacturer && type == other.type
			&& order_number == other.order_number
			&& address_owner_uuid == other.address_owner_uuid
			&& parent_uuid == other.parent_uuid && comment == other.comment
			&& label == other.label && terminals == other.terminals
			&& modules == other.modules
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcStation::operator==(const PlcStation &other) const
{
	return uuid == other.uuid && name == other.name && comment == other.comment
			&& plant == other.plant && location == other.location
			&& higher_plant == other.higher_plant
			&& higher_location == other.higher_location
			&& devices == other.devices
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcPlacement::operator==(const PlcPlacement &other) const
{
	return uuid == other.uuid && model_uuid == other.model_uuid
			&& template_uuid == other.template_uuid
			&& template_id == other.template_id
			&& template_version == other.template_version
			&& folio_uuid == other.folio_uuid && x == other.x && y == other.y
			&& role == other.role && element_uuid == other.element_uuid
			&& visibility == other.visibility && filter == other.filter
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcTerminalRef::operator==(const PlcTerminalRef &other) const
{
	return uuid == other.uuid && channel_uuid == other.channel_uuid
			&& strip_uuid == other.strip_uuid && terminal_uuid == other.terminal_uuid
			&& element_uuid == other.element_uuid && role == other.role
			&& comment == other.comment
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcTargetRef::operator==(const PlcTargetRef &other) const
{
	return uuid == other.uuid && channel_uuid == other.channel_uuid
			&& target_uuid == other.target_uuid && role == other.role
			&& comment == other.comment
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcAddressSchemeConfig::operator==(const PlcAddressSchemeConfig &other) const
{
	return uuid == other.uuid && device_uuid == other.device_uuid
			&& scheme_id == other.scheme_id && scheme_version == other.scheme_version
			&& start_address == other.start_address && end_address == other.end_address
			&& comment == other.comment
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcManager::isEmpty() const
{
	return version == 1 && stations.isEmpty() && placements.isEmpty()
			&& terminal_refs.isEmpty() && target_refs.isEmpty()
			&& address_schemes.isEmpty() && unknown_attributes.isEmpty()
			&& unknown_children.isEmpty();
}

bool PlcManager::operator==(const PlcManager &other) const
{
	return version == other.version && stations == other.stations
			&& placements == other.placements && terminal_refs == other.terminal_refs
			&& target_refs == other.target_refs
			&& address_schemes == other.address_schemes
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

QDomElement PlcManager::toXml(QDomDocument &document) const
{
	if (isEmpty())
		return QDomElement();
	QDomElement element = document.createElement(QStringLiteral("plc_manager"));
	element.setAttribute(QStringLiteral("version"), QString::number(version));
	writeUnknownAttributes(element, unknown_attributes);
	for (const PlcStation &station : stations)
		element.appendChild(stationToXml(station, document));
	for (const PlcPlacement &placement : placements)
		element.appendChild(placementToXml(placement, document));
	for (const PlcTerminalRef &ref : terminal_refs)
		element.appendChild(terminalRefToXml(ref, document));
	for (const PlcTargetRef &ref : target_refs)
		element.appendChild(targetRefToXml(ref, document));
	for (const PlcAddressSchemeConfig &scheme : address_schemes)
		element.appendChild(addressSchemeToXml(scheme, document));
	writeUnknownChildren(document, element, unknown_children);
	return element;
}

PlcManager PlcManager::fromXml(const QDomElement &manager)
{
	PlcManager result;
	if (manager.isNull() || manager.tagName() != QLatin1String("plc_manager"))
		return result;
	bool ok = false;
	const int version = manager.attribute(QStringLiteral("version")).toInt(&ok);
	result.version = ok && version > 0 ? version : 1;
	if (result.version > 1) {
		qWarning().noquote()
				<< QStringLiteral("PLC manager: version %1 is newer than 1, "
								  "reading what is known")
					   .arg(result.version);
	}
	static const QSet<QString> known_attributes{QStringLiteral("version")};
	readUnknownAttributes(manager, known_attributes, result.unknown_attributes);
	static const QSet<QString> known_children{
		QStringLiteral("plc_station"), QStringLiteral("plc_placement"),
		QStringLiteral("plc_terminal_ref"), QStringLiteral("plc_target_ref"),
		QStringLiteral("plc_address_scheme")};
	readUnknownChildren(manager, known_children, result.unknown_children);
	QSet<QUuid> seen;
	for (QDomElement child = manager.firstChildElement(QStringLiteral("plc_station")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_station")))
		result.stations.append(stationFromXml(child, seen));
	for (QDomElement child = manager.firstChildElement(QStringLiteral("plc_placement")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_placement")))
		result.placements.append(placementFromXml(child, seen));
	for (QDomElement child = manager.firstChildElement(QStringLiteral("plc_terminal_ref")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_terminal_ref")))
		result.terminal_refs.append(terminalRefFromXml(child, seen));
	for (QDomElement child = manager.firstChildElement(QStringLiteral("plc_target_ref")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_target_ref")))
		result.target_refs.append(targetRefFromXml(child, seen));
	for (QDomElement child = manager.firstChildElement(QStringLiteral("plc_address_scheme")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_address_scheme")))
		result.address_schemes.append(addressSchemeFromXml(child, seen));
	return result;
}

PlcManager PlcManager::copied() const
{
	PlcManager copy;
	copy.version = version;
	copy.unknown_attributes = unknown_attributes;
	copy.unknown_children = unknown_children;

	QHash<QUuid, QUuid> remap;
	const auto renew = [&remap](const QUuid &uuid) {
		if (!uuid.isNull())
			remap.insert(uuid, QUuid::createUuid());
	};
	for (const PlcStation &station : stations) {
		renew(station.uuid);
		for (const PlcDevice &device : station.devices) {
			renew(device.uuid);
			for (const PlcTerminal &terminal : device.terminals)
				renew(terminal.uuid);
			for (const PlcModule &module : device.modules) {
				renew(module.uuid);
				for (const PlcTerminal &terminal : module.terminals)
					renew(terminal.uuid);
				for (const PlcChannel &channel : module.channels)
					renew(channel.uuid);
			}
		}
	}
	for (const PlcPlacement &placement : placements) renew(placement.uuid);
	for (const PlcTerminalRef &ref : terminal_refs) renew(ref.uuid);
	for (const PlcTargetRef &ref : target_refs) renew(ref.uuid);
	for (const PlcAddressSchemeConfig &scheme : address_schemes) renew(scheme.uuid);
	const auto mapped = [&remap](const QUuid &uuid) {
		return remap.value(uuid, uuid);
	};

	for (const PlcStation &source_station : stations) {
		PlcStation station = source_station;
		station.uuid = mapped(source_station.uuid);
		station.devices.clear();
		for (const PlcDevice &source_device : source_station.devices) {
			PlcDevice device = source_device;
			device.uuid = mapped(source_device.uuid);
			device.address_owner_uuid = mapped(source_device.address_owner_uuid);
			device.parent_uuid = mapped(source_device.parent_uuid);
			device.terminals.clear();
			for (const PlcTerminal &source_terminal : source_device.terminals) {
				PlcTerminal terminal = source_terminal;
				terminal.uuid = mapped(source_terminal.uuid);
				device.terminals.append(terminal);
			}
			device.modules.clear();
			for (const PlcModule &source_module : source_device.modules) {
				PlcModule module = source_module;
				module.uuid = mapped(source_module.uuid);
				module.terminals.clear();
				for (const PlcTerminal &source_terminal : source_module.terminals) {
					PlcTerminal terminal = source_terminal;
					terminal.uuid = mapped(source_terminal.uuid);
					module.terminals.append(terminal);
				}
				module.channels.clear();
				for (const PlcChannel &source_channel : source_module.channels) {
					PlcChannel channel = source_channel;
					channel.uuid = mapped(source_channel.uuid);
					channel.terminal_uuid = mapped(source_channel.terminal_uuid);
					module.channels.append(channel);
				}
				device.modules.append(module);
			}
			station.devices.append(device);
		}
		copy.stations.append(station);
	}
	for (const PlcPlacement &source : placements) {
		PlcPlacement placement = source;
		placement.uuid = mapped(source.uuid);
		placement.model_uuid = mapped(source.model_uuid);
		placement.folio_uuid = mapped(source.folio_uuid);
		placement.element_uuid = mapped(source.element_uuid);
		copy.placements.append(placement);
	}
	for (const PlcTerminalRef &source : terminal_refs) {
		PlcTerminalRef ref = source;
		ref.uuid = mapped(source.uuid);
		ref.channel_uuid = mapped(source.channel_uuid);
		ref.strip_uuid = mapped(source.strip_uuid);
		ref.terminal_uuid = mapped(source.terminal_uuid);
		ref.element_uuid = mapped(source.element_uuid);
		copy.terminal_refs.append(ref);
	}
	for (const PlcTargetRef &source : target_refs) {
		PlcTargetRef ref = source;
		ref.uuid = mapped(source.uuid);
		ref.channel_uuid = mapped(source.channel_uuid);
		ref.target_uuid = mapped(source.target_uuid);
		copy.target_refs.append(ref);
	}
	for (const PlcAddressSchemeConfig &source : address_schemes) {
		PlcAddressSchemeConfig scheme = source;
		scheme.uuid = mapped(source.uuid);
		scheme.device_uuid = mapped(source.device_uuid);
		copy.address_schemes.append(scheme);
	}
	return copy;
}

PlcModule PlcModule::copied() const
{
	PlcManager manager;
	PlcStation station;
	station.devices.append(PlcDevice{});
	station.devices.first().modules.append(*this);
	manager.stations.append(station);
	const PlcManager copy = manager.copied();
	return copy.stations.first().devices.first().modules.first();
}

PlcDevice PlcDevice::copied() const
{
	PlcManager manager;
	PlcStation station;
	station.devices.append(*this);
	manager.stations.append(station);
	const PlcManager copy = manager.copied();
	return copy.stations.first().devices.first();
}

PlcStation PlcStation::copied() const
{
	PlcManager manager;
	manager.stations.append(*this);
	const PlcManager copy = manager.copied();
	return copy.stations.first();
}

QString PlcStation::plantPart() const
{
	return autonum::AssignVariables::withHigherLevel(QLatin1Char('='),
													 higher_plant, plant);
}

QString PlcStation::locationPart() const
{
	return autonum::AssignVariables::withHigherLevel(QLatin1Char('+'),
													 higher_location, location);
}

QString PlcStation::referenceDesignation(const QString &label) const
{
	return autonum::AssignVariables::buildStructureId(
				plantPart(), locationPart(), label);
}

QString PlcDevice::effectiveLabel() const
{
	return label.trimmed().isEmpty() ? name : label;
}

QString PlcDevice::referenceDesignation(const PlcStation &station) const
{
	return station.referenceDesignation(effectiveLabel());
}

QString PlcModule::referenceDesignation(const PlcStation &station) const
{
	if (label.trimmed().isEmpty())
		return QString();
	return station.referenceDesignation(label);
}

const PlcStation *PlcManager::station(const QUuid &uuid) const
{
	for (const PlcStation &station : stations)
		if (station.uuid == uuid) return &station;
	return nullptr;
}

const PlcDevice *PlcManager::device(const QUuid &uuid) const
{
	for (const PlcStation &station : stations)
		for (const PlcDevice &device : station.devices)
			if (device.uuid == uuid) return &device;
	return nullptr;
}

const PlcModule *PlcManager::module(const QUuid &uuid) const
{
	for (const PlcStation &station : stations)
		for (const PlcDevice &device : station.devices)
			for (const PlcModule &module : device.modules)
				if (module.uuid == uuid) return &module;
	return nullptr;
}

const PlcChannel *PlcManager::channel(const QUuid &uuid) const
{
	for (const PlcStation &station : stations)
		for (const PlcDevice &device : station.devices)
			for (const PlcModule &module : device.modules)
				for (const PlcChannel &channel : module.channels)
					if (channel.uuid == uuid) return &channel;
	return nullptr;
}

const PlcPlacement *PlcManager::placement(const QUuid &uuid) const
{
	for (const PlcPlacement &placement : placements)
		if (placement.uuid == uuid) return &placement;
	return nullptr;
}

const PlcTerminalRef *PlcManager::terminalRef(const QUuid &uuid) const
{
	for (const PlcTerminalRef &ref : terminal_refs)
		if (ref.uuid == uuid) return &ref;
	return nullptr;
}

const PlcTargetRef *PlcManager::targetRef(const QUuid &uuid) const
{
	for (const PlcTargetRef &ref : target_refs)
		if (ref.uuid == uuid) return &ref;
	return nullptr;
}

const PlcAddressSchemeConfig *PlcManager::addressScheme(const QUuid &uuid) const
{
	for (const PlcAddressSchemeConfig &scheme : address_schemes)
		if (scheme.uuid == uuid) return &scheme;
	return nullptr;
}
