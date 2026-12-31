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
#include "PlcCatalog.h"
#include "PlcSettings.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>

#include <tuple>

#include <qetapp.h>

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

std::optional<int> optionalInt(const QDomElement &element, const QString &name)
{
	if (!element.hasAttribute(name))
		return std::nullopt;
	bool ok = false;
	const int value = element.attribute(name).toInt(&ok);
	return ok ? std::optional<int>(value) : std::nullopt;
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
	const QUuid uuid(element.attribute(QStringLiteral("uuid")));
	if (uuid.isNull()) {
		const QUuid fresh = QUuid::createUuid();
		qWarning().noquote()
				<< QStringLiteral("PLC catalog: %1 has no uuid, assigning %2")
					   .arg(what, fresh.toString());
		seen.insert(fresh);
		return fresh;
	}
	if (seen.contains(uuid)) {
		const QUuid fresh = QUuid::createUuid();
		qWarning().noquote()
				<< QStringLiteral("PLC catalog: %1 has a duplicate uuid, assigning %2")
					   .arg(what, fresh.toString());
		seen.insert(fresh);
		return fresh;
	}
	seen.insert(uuid);
	return uuid;
}

QDomElement channelTemplateToXml(const PlcCatalogChannelTemplate &item,
								 QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_channel_template"));
	element.setAttribute(QStringLiteral("uuid"), item.uuid.toString());
	element.setAttribute(QStringLiteral("number"), QString::number(item.number));
	setString(element, QStringLiteral("io_type"), item.io_type);
	setString(element, QStringLiteral("signal_kind"), item.signal_kind);
	setString(element, QStringLiteral("data_type"), item.data_type);
	if (item.address_width > 0)
		element.setAttribute(QStringLiteral("address_width"),
							 QString::number(item.address_width));
	setString(element, QStringLiteral("terminal"), item.terminal);
	setUuid(element, QStringLiteral("terminal_uuid"), item.terminal_uuid);
	setString(element, QStringLiteral("comment"), item.comment);
	writeUnknownAttributes(element, item.unknown_attributes);
	writeUnknownChildren(document, element, item.unknown_children);
	return element;
}

QDomElement catalogTerminalToXml(const PlcTerminal &terminal,
								 QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_terminal_template"));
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

PlcTerminal catalogTerminalFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcTerminal terminal;
	terminal.uuid = uniqueUuid(element, seen, QStringLiteral("plc_terminal_template"));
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

QDomElement catalogDeviceToXml(const PlcCatalogDevice &device,
							  QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_device_template"));
	element.setAttribute(QStringLiteral("uuid"), device.uuid.toString());
	setString(element, QStringLiteral("kind"), device.kind);
	setString(element, QStringLiteral("name"), device.name);
	setString(element, QStringLiteral("manufacturer"), device.manufacturer);
	setString(element, QStringLiteral("type"), device.type);
	setString(element, QStringLiteral("order_number"), device.order_number);
	setString(element, QStringLiteral("comment"), device.comment);
	writeUnknownAttributes(element, device.unknown_attributes);
	for (const PlcTerminal &terminal : device.terminals)
		element.appendChild(catalogTerminalToXml(terminal, document));
	writeUnknownChildren(document, element, device.unknown_children);
	return element;
}

PlcCatalogDevice catalogDeviceFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcCatalogDevice device;
	device.uuid = uniqueUuid(element, seen, QStringLiteral("plc_device_template"));
	device.kind = element.attribute(QStringLiteral("kind"));
	device.name = element.attribute(QStringLiteral("name"));
	device.manufacturer = element.attribute(QStringLiteral("manufacturer"));
	device.type = element.attribute(QStringLiteral("type"));
	device.order_number = element.attribute(QStringLiteral("order_number"));
	device.comment = element.attribute(QStringLiteral("comment"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("kind"), QStringLiteral("name"),
		QStringLiteral("manufacturer"), QStringLiteral("type"),
		QStringLiteral("order_number"), QStringLiteral("comment")};
	readUnknownAttributes(element, known_attributes, device.unknown_attributes);
	static const QSet<QString> known_children{QStringLiteral("plc_terminal_template")};
	readUnknownChildren(element, known_children, device.unknown_children);
	for (QDomElement child = element.firstChildElement(
				 QStringLiteral("plc_terminal_template")) ;
		 !child.isNull() ;
		 child = child.nextSiblingElement(QStringLiteral("plc_terminal_template")))
		device.terminals.append(catalogTerminalFromXml(child, seen));
	return device;
}

QDomElement connectionToXml(const PlcCatalogConnection &item, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_connection"));
	element.setAttribute(QStringLiteral("uuid"), item.uuid.toString());
	setString(element, QStringLiteral("id"), item.id);
	setString(element, QStringLiteral("kind"), item.kind);
	setString(element, QStringLiteral("name"), item.name);
	setString(element, QStringLiteral("description"), item.description);
	writeUnknownAttributes(element, item.unknown_attributes);
	writeUnknownChildren(document, element, item.unknown_children);
	return element;
}

QDomElement recommendationToXml(const PlcCatalogTemplateRecommendation &item,
								QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_template_recommendation"));
	element.setAttribute(QStringLiteral("uuid"), item.uuid.toString());
	setString(element, QStringLiteral("display_kind"), item.display_kind);
	setString(element, QStringLiteral("template_id"), item.template_id);
	setOptionalInt(element, QStringLiteral("template_version"), item.template_version);
	setString(element, QStringLiteral("comment"), item.comment);
	writeUnknownAttributes(element, item.unknown_attributes);
	writeUnknownChildren(document, element, item.unknown_children);
	return element;
}

QDomElement catalogModuleToXml(const PlcCatalogModule &module, QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("plc_module"));
	element.setAttribute(QStringLiteral("uuid"), module.uuid.toString());
	setString(element, QStringLiteral("name"), module.name);
	setString(element, QStringLiteral("manufacturer"), module.manufacturer);
	setString(element, QStringLiteral("type"), module.type);
	setString(element, QStringLiteral("order_number"), module.order_number);
	setString(element, QStringLiteral("comment"), module.comment);
	setString(element, QStringLiteral("device_type_ref"), module.device_type_ref);
	setString(element, QStringLiteral("article_ref"), module.article_ref);
	writeUnknownAttributes(element, module.unknown_attributes);
	for (const PlcTerminal &terminal : module.terminals)
		element.appendChild(catalogTerminalToXml(terminal, document));
	for (const PlcCatalogChannelTemplate &channel : module.channels)
		element.appendChild(channelTemplateToXml(channel, document));
	for (const PlcCatalogConnection &connection : module.connections)
		element.appendChild(connectionToXml(connection, document));
	for (const PlcCatalogTemplateRecommendation &recommendation : module.templates)
		element.appendChild(recommendationToXml(recommendation, document));
	writeUnknownChildren(document, element, module.unknown_children);
	return element;
}

PlcCatalogChannelTemplate channelTemplateFromXml(const QDomElement &element,
												 QSet<QUuid> &seen)
{
	PlcCatalogChannelTemplate item;
	item.uuid = uniqueUuid(element, seen, QStringLiteral("plc_channel_template"));
	item.number = element.attribute(QStringLiteral("number")).toInt();
	item.io_type = element.attribute(QStringLiteral("io_type"));
	item.signal_kind = element.attribute(QStringLiteral("signal_kind"));
	item.data_type = element.attribute(QStringLiteral("data_type"));
	item.address_width = element.attribute(QStringLiteral("address_width")).toInt();
	item.terminal = element.attribute(QStringLiteral("terminal"));
	item.terminal_uuid = QUuid(element.attribute(QStringLiteral("terminal_uuid")));
	item.comment = element.attribute(QStringLiteral("comment"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("number"), QStringLiteral("io_type"),
		QStringLiteral("signal_kind"), QStringLiteral("data_type"),
		QStringLiteral("address_width"), QStringLiteral("terminal"),
		QStringLiteral("terminal_uuid"), QStringLiteral("comment")};
	readUnknownAttributes(element, known_attributes, item.unknown_attributes);
	readUnknownChildren(element, {}, item.unknown_children);
	return item;
}

PlcCatalogConnection connectionFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcCatalogConnection item;
	item.uuid = uniqueUuid(element, seen, QStringLiteral("plc_connection"));
	item.id = element.attribute(QStringLiteral("id"));
	item.kind = element.attribute(QStringLiteral("kind"));
	item.name = element.attribute(QStringLiteral("name"));
	item.description = element.attribute(QStringLiteral("description"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("id"), QStringLiteral("kind"),
		QStringLiteral("name"), QStringLiteral("description")};
	readUnknownAttributes(element, known_attributes, item.unknown_attributes);
	readUnknownChildren(element, {}, item.unknown_children);
	return item;
}

PlcCatalogTemplateRecommendation recommendationFromXml(const QDomElement &element,
													   QSet<QUuid> &seen)
{
	PlcCatalogTemplateRecommendation item;
	item.uuid = uniqueUuid(element, seen, QStringLiteral("plc_template_recommendation"));
	item.display_kind = element.attribute(QStringLiteral("display_kind"));
	item.template_id = element.attribute(QStringLiteral("template_id"));
	item.template_version = optionalInt(element, QStringLiteral("template_version"));
	item.comment = element.attribute(QStringLiteral("comment"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("display_kind"),
		QStringLiteral("template_id"), QStringLiteral("template_version"),
		QStringLiteral("comment")};
	readUnknownAttributes(element, known_attributes, item.unknown_attributes);
	readUnknownChildren(element, {}, item.unknown_children);
	return item;
}

PlcCatalogModule catalogModuleFromXml(const QDomElement &element, QSet<QUuid> &seen)
{
	PlcCatalogModule module;
	module.uuid = uniqueUuid(element, seen, QStringLiteral("plc_module"));
	module.name = element.attribute(QStringLiteral("name"));
	module.manufacturer = element.attribute(QStringLiteral("manufacturer"));
	module.type = element.attribute(QStringLiteral("type"));
	module.order_number = element.attribute(QStringLiteral("order_number"));
	module.comment = element.attribute(QStringLiteral("comment"));
	module.device_type_ref = element.attribute(QStringLiteral("device_type_ref"));
	module.article_ref = element.attribute(QStringLiteral("article_ref"));
	static const QSet<QString> known_attributes{
		QStringLiteral("uuid"), QStringLiteral("name"), QStringLiteral("manufacturer"),
		QStringLiteral("type"), QStringLiteral("order_number"), QStringLiteral("comment"),
		QStringLiteral("device_type_ref"), QStringLiteral("article_ref")};
	readUnknownAttributes(element, known_attributes, module.unknown_attributes);
	static const QSet<QString> known_children{
		QStringLiteral("plc_terminal_template"),
		QStringLiteral("plc_channel_template"), QStringLiteral("plc_connection"),
		QStringLiteral("plc_template_recommendation")};
	readUnknownChildren(element, known_children, module.unknown_children);
	for (QDomElement child = element.firstChildElement(
				 QStringLiteral("plc_terminal_template")) ;
		 !child.isNull() ;
		 child = child.nextSiblingElement(QStringLiteral("plc_terminal_template")))
		module.terminals.append(catalogTerminalFromXml(child, seen));
	for (QDomElement child = element.firstChildElement(QStringLiteral("plc_channel_template")) ;
		 !child.isNull() ;
		 child = child.nextSiblingElement(QStringLiteral("plc_channel_template")))
		module.channels.append(channelTemplateFromXml(child, seen));
	for (QDomElement child = element.firstChildElement(QStringLiteral("plc_connection")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_connection")))
		module.connections.append(connectionFromXml(child, seen));
	for (QDomElement child = element.firstChildElement(
				 QStringLiteral("plc_template_recommendation")) ;
		 !child.isNull() ;
		 child = child.nextSiblingElement(QStringLiteral("plc_template_recommendation")))
		module.templates.append(recommendationFromXml(child, seen));
	return module;
}

QString sanitizedFileName(const QString &name)
{
	QString base = name.trimmed();
	base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	while (base.startsWith(QLatin1Char('.')) || base.startsWith(QLatin1Char('_')))
		base.remove(0, 1);
	if (base.isEmpty())
		base = QStringLiteral("catalog");
	return base;
}

} // namespace

PlcCatalogChannelTemplate PlcCatalogChannelTemplate::copied() const
{
	PlcCatalogChannelTemplate copy = *this;
	copy.uuid = QUuid::createUuid();
	return copy;
}

PlcCatalogConnection PlcCatalogConnection::copied() const
{
	PlcCatalogConnection copy = *this;
	copy.uuid = QUuid::createUuid();
	return copy;
}

PlcCatalogTemplateRecommendation PlcCatalogTemplateRecommendation::copied() const
{
	PlcCatalogTemplateRecommendation copy = *this;
	copy.uuid = QUuid::createUuid();
	return copy;
}

PlcCatalogDevice PlcCatalogDevice::copied() const
{
	PlcCatalogDevice copy = *this;
	copy.uuid = QUuid::createUuid();
	copy.terminals.clear();
	for (const PlcTerminal &terminal : terminals)
		copy.terminals.append(terminal.copied());
	return copy;
}

PlcDevice PlcCatalogDevice::instantiate(const PlcCatalog &catalog,
										const QUuid &new_uuid) const
{
	Q_UNUSED(catalog);
	PlcDevice device;
	device.uuid = new_uuid.isNull() ? QUuid::createUuid() : new_uuid;
	device.kind = kind;
	device.name = name;
	device.manufacturer = manufacturer;
	device.type = type;
	device.order_number = order_number;
	device.comment = comment;
	for (const PlcTerminal &terminal : terminals)
		device.terminals.append(terminal.copied());
	return device;
}

bool PlcCatalogDevice::operator==(const PlcCatalogDevice &other) const
{
	return uuid == other.uuid && kind == other.kind && name == other.name
			&& manufacturer == other.manufacturer && type == other.type
			&& order_number == other.order_number && comment == other.comment
			&& terminals == other.terminals
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

PlcCatalogModule PlcCatalogModule::copied() const
{
	PlcCatalogModule copy = *this;
	copy.uuid = QUuid::createUuid();
	QHash<QUuid, QUuid> terminal_map;
	copy.terminals.clear();
	for (const PlcTerminal &terminal : terminals) {
		PlcTerminal copied_terminal = terminal.copied();
		terminal_map.insert(terminal.uuid, copied_terminal.uuid);
		copy.terminals.append(copied_terminal);
	}
	copy.channels.clear();
	for (const PlcCatalogChannelTemplate &channel : channels) {
		PlcCatalogChannelTemplate copied_channel = channel.copied();
		if (!copied_channel.terminal_uuid.isNull())
			copied_channel.terminal_uuid =
					terminal_map.value(copied_channel.terminal_uuid, QUuid());
		copy.channels.append(copied_channel);
	}
	copy.connections.clear();
	for (const PlcCatalogConnection &connection : connections)
		copy.connections.append(connection.copied());
	copy.templates.clear();
	for (const PlcCatalogTemplateRecommendation &recommendation : templates)
		copy.templates.append(recommendation.copied());
	return copy;
}

bool PlcCatalogChannelTemplate::operator==(const PlcCatalogChannelTemplate &other) const
{
	return uuid == other.uuid && number == other.number && io_type == other.io_type
			&& signal_kind == other.signal_kind && data_type == other.data_type
			&& address_width == other.address_width && terminal == other.terminal
			&& terminal_uuid == other.terminal_uuid
			&& comment == other.comment
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcCatalogConnection::operator==(const PlcCatalogConnection &other) const
{
	return uuid == other.uuid && id == other.id && kind == other.kind
			&& name == other.name && description == other.description
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcCatalogTemplateRecommendation::operator==(
		const PlcCatalogTemplateRecommendation &other) const
{
	return uuid == other.uuid && display_kind == other.display_kind
			&& template_id == other.template_id
			&& template_version == other.template_version
			&& comment == other.comment
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

bool PlcCatalogModule::operator==(const PlcCatalogModule &other) const
{
	return uuid == other.uuid && name == other.name
			&& manufacturer == other.manufacturer && type == other.type
			&& order_number == other.order_number && comment == other.comment
			&& device_type_ref == other.device_type_ref
			&& article_ref == other.article_ref && terminals == other.terminals
			&& channels == other.channels
			&& connections == other.connections && templates == other.templates
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

const PlcCatalogTemplateRecommendation *PlcCatalogModule::recommendedTemplate(
		const QString &display_kind) const
{
	for (const PlcCatalogTemplateRecommendation &recommendation : templates)
		if (recommendation.display_kind == display_kind)
			return &recommendation;
	return nullptr;
}

PlcModule PlcCatalogModule::instantiate(const PlcCatalog &catalog,
										const QUuid &new_uuid) const
{
	PlcModule module;
	module.uuid = new_uuid.isNull() ? QUuid::createUuid() : new_uuid;
	module.name = name;
	module.manufacturer = manufacturer;
	module.type = type;
	module.order_number = order_number;
	module.comment = comment;
	module.catalog_uuid = catalog.uuid;
	module.catalog_module_uuid = uuid;
	module.catalog_version = catalog.version;
	module.catalog_name = catalog.name;
	QHash<QUuid, QUuid> terminal_map;
	for (const PlcTerminal &source : terminals) {
		PlcTerminal terminal = source.copied();
		if (!source.uuid.isNull())
			terminal_map.insert(source.uuid, terminal.uuid);
		module.terminals.append(terminal);
	}
	for (const PlcCatalogChannelTemplate &source : channels) {
		PlcChannel channel;
		channel.uuid = QUuid::createUuid();
		channel.number = source.number;
		channel.io_type = source.io_type;
		channel.signal_kind = source.signal_kind;
		channel.data_type = source.data_type;
		if (source.address_width > 0)
			channel.address_length = source.address_width;
		if (!source.terminal_uuid.isNull())
			channel.terminal_uuid = terminal_map.value(source.terminal_uuid, QUuid());
		channel.comment = source.comment;
		module.channels.append(channel);
	}
	return module;
}

QStringList PlcCatalogModule::differences(const PlcModule &module) const
{
	QStringList differences;
	const auto compare = [&differences](const QString &field,
										const QString &catalog_value,
										const QString &module_value) {
		if (catalog_value != module_value)
			differences << QStringLiteral("%1: catalog=\"%2\", project=\"%3\"")
							   .arg(field, catalog_value, module_value);
	};
	compare(QStringLiteral("name"), name, module.name);
	compare(QStringLiteral("manufacturer"), manufacturer, module.manufacturer);
	compare(QStringLiteral("type"), type, module.type);
	compare(QStringLiteral("order_number"), order_number, module.order_number);
	compare(QStringLiteral("comment"), comment, module.comment);
	if (terminals.size() != module.terminals.size()) {
		differences << QStringLiteral("terminals: catalog=%1, project=%2")
						   .arg(terminals.size()).arg(module.terminals.size());
	}
	const int terminal_count = qMin(terminals.size(), module.terminals.size());
	for (int i = 0 ; i < terminal_count ; ++i) {
		const PlcTerminal &catalog_terminal = terminals.at(i);
		const PlcTerminal &module_terminal = module.terminals.at(i);
		const QString prefix = QStringLiteral("terminal[%1].").arg(i);
		compare(prefix + QStringLiteral("connector"),
				catalog_terminal.connector, module_terminal.connector);
		compare(prefix + QStringLiteral("number"),
				catalog_terminal.number, module_terminal.number);
		compare(prefix + QStringLiteral("name"),
				catalog_terminal.name, module_terminal.name);
		compare(prefix + QStringLiteral("kind"),
				catalog_terminal.kind, module_terminal.kind);
		compare(prefix + QStringLiteral("description"),
				catalog_terminal.description, module_terminal.description);
		compare(prefix + QStringLiteral("comment"),
				catalog_terminal.comment, module_terminal.comment);
	}
	if (channels.size() != module.channels.size()) {
		differences << QStringLiteral("channels: catalog=%1, project=%2")
						   .arg(channels.size()).arg(module.channels.size());
	}
	const int count = qMin(channels.size(), module.channels.size());
	for (int i = 0 ; i < count ; ++i) {
		const PlcCatalogChannelTemplate &catalog_channel = channels.at(i);
		const PlcChannel &module_channel = module.channels.at(i);
		const QString prefix = QStringLiteral("channel[%1].").arg(i);
		compare(prefix + QStringLiteral("number"),
				QString::number(catalog_channel.number),
				QString::number(module_channel.number));
		compare(prefix + QStringLiteral("io_type"),
				catalog_channel.io_type, module_channel.io_type);
		compare(prefix + QStringLiteral("signal_kind"),
				catalog_channel.signal_kind, module_channel.signal_kind);
		compare(prefix + QStringLiteral("data_type"),
				catalog_channel.data_type, module_channel.data_type);
		compare(prefix + QStringLiteral("comment"),
				catalog_channel.comment, module_channel.comment);
		const auto find_terminal = [](const QList<PlcTerminal> &list,
									 const QUuid &uuid) -> const PlcTerminal * {
			for (const PlcTerminal &terminal : list)
				if (terminal.uuid == uuid)
					return &terminal;
			return nullptr;
		};
		const PlcTerminal *catalog_terminal =
				find_terminal(terminals, catalog_channel.terminal_uuid);
		const PlcTerminal *module_terminal =
				find_terminal(module.terminals, module_channel.terminal_uuid);
		compare(prefix + QStringLiteral("terminal.number"),
				catalog_terminal ? catalog_terminal->number : QString(),
				module_terminal ? module_terminal->number : QString());
		compare(prefix + QStringLiteral("terminal.name"),
				catalog_terminal ? catalog_terminal->name : QString(),
				module_terminal ? module_terminal->name : QString());
	}
	return differences;
}

bool PlcCatalog::operator==(const PlcCatalog &other) const
{
	return version == other.version && uuid == other.uuid && name == other.name
			&& manufacturer == other.manufacturer && series == other.series
			&& comment == other.comment && devices == other.devices
			&& modules == other.modules
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

const PlcCatalogDevice *PlcCatalog::device(const QUuid &device_uuid) const
{
	for (const PlcCatalogDevice &item : devices)
		if (item.uuid == device_uuid)
			return &item;
	return nullptr;
}

const PlcCatalogDevice *PlcCatalog::deviceByOrderNumber(
		const QString &order_number) const
{
	for (const PlcCatalogDevice &item : devices)
		if (!order_number.isEmpty() && item.order_number == order_number)
			return &item;
	return nullptr;
}

PlcDevice PlcCatalog::instantiateDevice(const QUuid &device_uuid,
										const QUuid &new_uuid) const
{
	const PlcCatalogDevice *item = device(device_uuid);
	if (!item)
		return PlcDevice();
	return item->instantiate(*this, new_uuid);
}

const PlcCatalogModule *PlcCatalog::module(const QUuid &module_uuid) const
{
	for (const PlcCatalogModule &item : modules)
		if (item.uuid == module_uuid)
			return &item;
	return nullptr;
}

const PlcCatalogModule *PlcCatalog::moduleByOrderNumber(
		const QString &order_number) const
{
	for (const PlcCatalogModule &item : modules)
		if (!order_number.isEmpty() && item.order_number == order_number)
			return &item;
	return nullptr;
}

PlcModule PlcCatalog::instantiateModule(const QUuid &module_uuid,
										const QUuid &new_uuid) const
{
	const PlcCatalogModule *item = module(module_uuid);
	if (!item)
		return PlcModule();
	return item->instantiate(*this, new_uuid);
}

QDomElement PlcCatalog::toXml(QDomDocument &document) const
{
	if (isNull())
		return QDomElement();
	QDomElement element = document.createElement(QStringLiteral("plc_catalog"));
	element.setAttribute(QStringLiteral("version"), QString::number(version));
	element.setAttribute(QStringLiteral("uuid"), uuid.toString());
	setString(element, QStringLiteral("name"), name);
	setString(element, QStringLiteral("manufacturer"), manufacturer);
	setString(element, QStringLiteral("series"), series);
	setString(element, QStringLiteral("comment"), comment);
	writeUnknownAttributes(element, unknown_attributes);
	for (const PlcCatalogDevice &device : devices)
		element.appendChild(catalogDeviceToXml(device, document));
	for (const PlcCatalogModule &module : modules)
		element.appendChild(catalogModuleToXml(module, document));
	writeUnknownChildren(document, element, unknown_children);
	return element;
}

PlcCatalog PlcCatalog::fromXml(const QDomElement &element, QString *error)
{
	PlcCatalog result;
	if (element.isNull() || element.tagName() != QLatin1String("plc_catalog")) {
		if (error)
			*error = QStringLiteral("not a PLC catalog");
		return result;
	}
	if (error)
		error->clear();
	bool ok = false;
	const int version = element.attribute(QStringLiteral("version")).toInt(&ok);
	result.version = ok && version > 0 ? version : 1;
	if (result.version > 1) {
		qWarning().noquote()
				<< QStringLiteral("PLC catalog: version %1 is newer than 1, "
								  "reading what is known")
					   .arg(result.version);
	}
	static const QSet<QString> known_attributes{
		QStringLiteral("version"), QStringLiteral("uuid"), QStringLiteral("name"),
		QStringLiteral("manufacturer"), QStringLiteral("series"),
		QStringLiteral("comment")};
	readUnknownAttributes(element, known_attributes, result.unknown_attributes);
	static const QSet<QString> known_children{
		QStringLiteral("plc_device_template"), QStringLiteral("plc_module")};
	readUnknownChildren(element, known_children, result.unknown_children);
	QSet<QUuid> seen;
	result.uuid = uniqueUuid(element, seen, QStringLiteral("plc_catalog"));
	result.name = element.attribute(QStringLiteral("name"));
	result.manufacturer = element.attribute(QStringLiteral("manufacturer"));
	result.series = element.attribute(QStringLiteral("series"));
	result.comment = element.attribute(QStringLiteral("comment"));
	for (QDomElement child = element.firstChildElement(
				 QStringLiteral("plc_device_template")) ;
		 !child.isNull() ;
		 child = child.nextSiblingElement(QStringLiteral("plc_device_template")))
		result.devices.append(catalogDeviceFromXml(child, seen));
	for (QDomElement child = element.firstChildElement(QStringLiteral("plc_module")) ;
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("plc_module")))
		result.modules.append(catalogModuleFromXml(child, seen));
	return result;
}

bool PlcCatalog::writeToFile(const QString &path, QString *error) const
{
	if (isNull()) {
		if (error)
			*error = QStringLiteral("empty PLC catalog");
		return false;
	}
	QDomDocument document;
	document.appendChild(toXml(document));
	QSaveFile file(path);
	if (!file.open(QIODevice::WriteOnly)) {
		if (error)
			*error = QStringLiteral("cannot write %1: %2").arg(path, file.errorString());
		return false;
	}
	const QByteArray bytes = document.toByteArray(4);
	if (file.write(bytes) != bytes.size() || !file.commit()) {
		if (error)
			*error = QStringLiteral("cannot write %1: %2").arg(path, file.errorString());
		return false;
	}
	return true;
}

PlcCatalog PlcCatalog::readFromFile(const QString &path, QString *error)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly)) {
		if (error)
			*error = QStringLiteral("cannot read %1: %2").arg(path, file.errorString());
		return PlcCatalog();
	}
	QDomDocument document;
	const auto parse = document.setContent(
				&file, QDomDocument::ParseOption::PreserveSpacingOnlyNodes);
	if (!parse) {
		if (error)
			*error = QStringLiteral("cannot parse %1: %2 (line %3, column %4)")
						   .arg(path, parse.errorMessage)
						   .arg(parse.errorLine).arg(parse.errorColumn);
		return PlcCatalog();
	}
	PlcCatalog catalog = fromXml(document.documentElement(), error);
	if (catalog.isNull() && error && error->isEmpty())
		*error = QStringLiteral("not a PLC catalog");
	return catalog;
}

PlcCatalog PlcCatalog::copied() const
{
	PlcCatalog copy = *this;
	copy.uuid = QUuid::createUuid();
	copy.devices.clear();
	for (const PlcCatalogDevice &device : devices)
		copy.devices.append(device.copied());
	copy.modules.clear();
	for (const PlcCatalogModule &module : modules)
		copy.modules.append(module.copied());
	return copy;
}

PlcCatalog PlcCatalog::siemensS7Example()
{
	const QUuid ns(QStringLiteral("{6b1a9f12-3c57-4d36-9a1e-2d8f7c4b5a60}"));
	const auto uuid_for = [&ns](const QString &key) {
		return QUuid::createUuidV5(ns, key.toUtf8());
	};
	const auto make_module = [&](const QString &key, const QString &name,
								 const QString &type, const QString &order_number,
								 const QString &comment, int channel_count,
								 const QString &io_type, const QString &signal_kind,
								 const QString &data_type, int width,
								 bool sm521_pins) {
		PlcCatalogModule module;
		module.uuid = uuid_for(QStringLiteral("module/") + key);
		module.name = name;
		module.manufacturer = QStringLiteral("Siemens");
		module.type = type;
		module.order_number = order_number;
		module.article_ref = order_number;
		module.comment = comment;
		if (sm521_pins) {
			for (int pin = 1 ; pin <= 20 ; ++pin) {
				PlcTerminal terminal;
				terminal.uuid = uuid_for(key + QStringLiteral("/terminal/%1").arg(pin));
				terminal.number = QString::number(pin);
				const bool input = (pin >= 1 && pin <= 8)
						|| (pin >= 11 && pin <= 18);
				if (input) {
					terminal.kind = QStringLiteral("io");
					terminal.name = QStringLiteral("DI");
					terminal.description = QStringLiteral("Digital input");
				} else if (pin == 9 || pin == 10) {
					terminal.kind = QStringLiteral("reserve");
					terminal.name = QStringLiteral("Not used");
					terminal.description = QStringLiteral("Unassigned terminal");
				} else if (pin == 19) {
					terminal.kind = QStringLiteral("power");
					terminal.name = QStringLiteral("L+");
					terminal.description = QStringLiteral("24 V DC supply");
				} else {
					terminal.kind = QStringLiteral("power");
					terminal.name = QStringLiteral("L- (Masse)");
					terminal.description = QStringLiteral("0 V reference");
				}
				module.terminals.append(terminal);
			}
		}
		for (int i = 0 ; i < channel_count ; ++i) {
			PlcCatalogChannelTemplate channel;
			channel.uuid = uuid_for(key + QStringLiteral("/channel/%1").arg(i));
			channel.number = i;
			channel.io_type = io_type;
			channel.signal_kind = signal_kind;
			channel.data_type = data_type;
			channel.address_width = width;
			if (sm521_pins) {
				const int pin = i < 8 ? i + 1 : i + 3;
				channel.terminal_uuid = uuid_for(
							key + QStringLiteral("/terminal/%1").arg(pin));
			}
			channel.comment = signal_kind == QLatin1String("analog")
					? QStringLiteral("Analog channel") : QStringLiteral("Digital channel");
			module.channels.append(channel);
		}
		const QList<std::tuple<QString, QString, QString, QString>> connections{
			{QStringLiteral("L+"), QStringLiteral("power"),
			 QStringLiteral("24 V DC"), QStringLiteral("Supply L+")},
			{QStringLiteral("M"), QStringLiteral("power"),
			 QStringLiteral("0 V"), QStringLiteral("Supply M")},
			{QStringLiteral("backplane"), QStringLiteral("bus"),
			 QStringLiteral("Backplane bus"), QStringLiteral("System bus")}};
		for (const auto &[id, kind, name, description] : connections) {
			PlcCatalogConnection connection;
			connection.uuid = uuid_for(key + QStringLiteral("/connection/") + id);
			connection.id = id;
			connection.kind = kind;
			connection.name = name;
			connection.description = description;
			module.connections.append(connection);
		}
		const QList<std::tuple<QString, QString, int, QString>> templates{
			{QStringLiteral("module_card"), QStringLiteral("module_card"), 1,
			 QStringLiteral("Compact module card")},
			{QStringLiteral("table"), QStringLiteral("table"), 1,
			 QStringLiteral("Channel table")}};
		for (const auto &[display_kind, id, version, comment] : templates) {
			PlcCatalogTemplateRecommendation recommendation;
			recommendation.uuid = uuid_for(key + QStringLiteral("/template/") + display_kind);
			recommendation.display_kind = display_kind;
			recommendation.template_id = id;
			recommendation.template_version = version;
			recommendation.comment = comment;
			module.templates.append(recommendation);
		}
		return module;
	};

	PlcCatalog catalog;
	catalog.version = 1;
	catalog.uuid = uuid_for(QStringLiteral("siemens-s7-1500-et200"));
	catalog.name = QStringLiteral("Siemens S7-1500 / ET 200SP");
	catalog.manufacturer = QStringLiteral("Siemens");
	catalog.series = QStringLiteral("SIMATIC S7-1500 / ET 200SP");
	catalog.comment = QStringLiteral("Self-created example catalog for PLC-Navigator");

	PlcCatalogDevice cpu;
	cpu.uuid = uuid_for(QStringLiteral("device/cpu1516-3-pn-dp"));
	cpu.kind = QStringLiteral("cpu");
	cpu.name = QStringLiteral("CPU 1516-3 PN/DP");
	cpu.manufacturer = QStringLiteral("Siemens");
	cpu.type = QStringLiteral("SIMATIC S7-1500 CPU 1516-3 PN/DP");
	cpu.order_number = QStringLiteral("6ES7 516-3AN00-0AB0");
	cpu.comment = QStringLiteral("CPU with power supply, 2 PROFINET ports and 1 PROFIBUS port");
	const auto add_cpu_terminal = [&](const QString &connector,
									  const QString &number, const QString &name,
									  const QString &kind, const QString &description) {
		PlcTerminal terminal;
		terminal.uuid = uuid_for(QStringLiteral("device/cpu1516-3-pn-dp/terminal/")
								 + connector + QLatin1Char('/') + number);
		terminal.connector = connector;
		terminal.number = number;
		terminal.name = name;
		terminal.kind = kind;
		terminal.description = description;
		cpu.terminals.append(terminal);
	};
	for (int i = 1 ; i <= 4 ; ++i) {
		const bool plus = i <= 2;
		add_cpu_terminal(QStringLiteral("X80"), QString::number(i),
						 plus ? QStringLiteral("L+") : QStringLiteral("L-"),
						 QStringLiteral("power"),
						 plus ? QStringLiteral("24 V DC supply")
							  : QStringLiteral("0 V / Masse"));
	}
	for (int i = 1 ; i <= 2 ; ++i)
		add_cpu_terminal(QStringLiteral("X1"), QString::number(i),
						 QStringLiteral("Ethernet"),
						 QStringLiteral("communication"),
						 QStringLiteral("PROFINET port %1").arg(i));
	add_cpu_terminal(QStringLiteral("X3"), QString(),
					 QStringLiteral("PROFIBUS"), QStringLiteral("communication"),
					 QStringLiteral("PROFIBUS port"));
	catalog.devices = {cpu};

	catalog.modules = {
		make_module(QStringLiteral("di16"), QStringLiteral("DI 16x24VDC"),
					QStringLiteral("SM 521"), QStringLiteral("6ES7 521-1BH00-0AB0"),
					QStringLiteral("16 digital inputs 24 V DC"), 16,
					QStringLiteral("input"), QStringLiteral("digital"),
					QStringLiteral("bool"), 1, true),
		make_module(QStringLiteral("dq16"), QStringLiteral("DQ 16x24VDC"),
					QStringLiteral("SM 522"), QStringLiteral("6ES7 522-1BH00-0AB0"),
					QStringLiteral("16 digital outputs 24 V DC"), 16,
					QStringLiteral("output"), QStringLiteral("digital"),
					QStringLiteral("bool"), 1, false),
		make_module(QStringLiteral("ai8"), QStringLiteral("AI 8xU/I/RTD"),
					QStringLiteral("SM 531"), QStringLiteral("6ES7 531-7KF00-0AB0"),
					QStringLiteral("8 analog inputs U/I/RTD"), 8,
					QStringLiteral("input"), QStringLiteral("analog"),
					QStringLiteral("int"), 16, false),
		make_module(QStringLiteral("et200-di8"), QStringLiteral("DI 8x24VDC"),
					QStringLiteral("SM 131"), QStringLiteral("6ES7 131-6BF01-0BA0"),
					QStringLiteral("8 digital inputs 24 V DC, ET 200SP"), 8,
					QStringLiteral("input"), QStringLiteral("digital"),
					QStringLiteral("bool"), 1, false),
		make_module(QStringLiteral("et200-dq8"), QStringLiteral("DQ 8x24VDC"),
					QStringLiteral("SM 132"), QStringLiteral("6ES7 132-6BF01-0BA0"),
					QStringLiteral("8 digital outputs 24 V DC, ET 200SP"), 8,
					QStringLiteral("output"), QStringLiteral("digital"),
					QStringLiteral("bool"), 1, false)};
	return catalog;
}

PlcCatalogLibrary::PlcCatalogLibrary(const QString &directory) :
	m_directory(directory.isEmpty() ? defaultDirectory()
									: QDir(directory).absolutePath())
{
}

QString PlcCatalogLibrary::defaultDirectory()
{
	return PlcSettings::catalogDirectory();
}

void PlcCatalogLibrary::setDirectory(const QString &directory)
{
	m_directory = directory.isEmpty() ? defaultDirectory()
									  : QDir(directory).absolutePath();
}

bool PlcCatalogLibrary::reload(QStringList *errors)
{
	m_catalogs.clear();
	m_paths.clear();
	m_errors.clear();
	QDir directory(m_directory);
	if (!directory.exists()) {
		if (errors)
			errors->clear();
		return true;
	}
	const QFileInfoList files = directory.entryInfoList(
				{QStringLiteral("*.qetplc")}, QDir::Files, QDir::Name);
	for (const QFileInfo &info : files) {
		QString error;
		const PlcCatalog catalog = PlcCatalog::readFromFile(info.absoluteFilePath(), &error);
		if (catalog.isNull()) {
			m_errors << QStringLiteral("%1: %2").arg(info.absoluteFilePath(), error);
			continue;
		}
		if (m_paths.contains(catalog.uuid)) {
			m_errors << QStringLiteral("%1: duplicate catalog uuid %2")
								.arg(info.absoluteFilePath(), catalog.uuid.toString());
			continue;
		}
		m_catalogs.append(catalog);
		m_paths.insert(catalog.uuid, info.absoluteFilePath());
	}
	if (errors)
		*errors = m_errors;
	return true;
}

const PlcCatalog *PlcCatalogLibrary::catalog(const QUuid &catalog_uuid) const
{
	const auto known_path = m_paths.constFind(catalog_uuid);
	if (known_path == m_paths.constEnd())
		return nullptr;
	for (const PlcCatalog &catalog : m_catalogs)
		if (catalog.uuid == catalog_uuid)
			return &catalog;
	return nullptr;
}

const PlcCatalogModule *PlcCatalogLibrary::module(const QUuid &catalog_uuid,
												  const QUuid &module_uuid) const
{
	const PlcCatalog *found = catalog(catalog_uuid);
	return found ? found->module(module_uuid) : nullptr;
}

QString PlcCatalogLibrary::pathOf(const QUuid &catalog_uuid) const
{
	return m_paths.value(catalog_uuid);
}

QList<PlcCatalogEntry> PlcCatalogLibrary::search(const QString &text) const
{
	const QString needle = text.trimmed();
	QList<PlcCatalogEntry> result;
	for (const PlcCatalog &catalog : m_catalogs) {
		for (const PlcCatalogModule &module : catalog.modules) {
			if (!needle.isEmpty()) {
				QStringList fields{
					catalog.name, catalog.manufacturer, catalog.series,
					module.name, module.manufacturer, module.type,
					module.order_number, module.comment,
					module.device_type_ref, module.article_ref};
				for (const PlcCatalogChannelTemplate &channel : module.channels)
					fields << channel.io_type << channel.signal_kind
						   << channel.data_type << channel.terminal << channel.comment;
				if (!fields.join(QLatin1Char('\n')).contains(
							needle, Qt::CaseInsensitive))
					continue;
			}
			result.append({catalog.uuid, catalog.name, catalog.manufacturer,
						   catalog.series, catalog.version, module});
		}
	}
	return result;
}

bool PlcCatalogLibrary::saveCatalog(const PlcCatalog &catalog, QString *error)
{
	if (catalog.isNull()) {
		if (error)
			*error = QStringLiteral("empty PLC catalog");
		return false;
	}
	QDir directory(m_directory);
	if (!directory.exists() && !directory.mkpath(QStringLiteral("."))) {
		if (error)
			*error = QStringLiteral("cannot create %1").arg(m_directory);
		return false;
	}
	QString path = m_paths.value(catalog.uuid);
	if (path.isEmpty()) {
		const QString base = sanitizedFileName(catalog.name);
		path = directory.filePath(base + QStringLiteral(".qetplc"));
		if (QFileInfo::exists(path)) {
			const PlcCatalog existing = PlcCatalog::readFromFile(path);
			if (existing.uuid != catalog.uuid) {
				const QString suffix =
						catalog.uuid.toString(QUuid::WithoutBraces).left(8);
				path = directory.filePath(
							QStringLiteral("%1-%2.qetplc").arg(base, suffix));
				int number = 2;
				while (QFileInfo::exists(path))
					path = directory.filePath(
								QStringLiteral("%1-%2-%3.qetplc")
										.arg(base, suffix).arg(number++));
			}
		}
	}
	if (!catalog.writeToFile(path, error))
		return false;
	bool replaced = false;
	for (PlcCatalog &known : m_catalogs) {
		if (known.uuid == catalog.uuid) {
			known = catalog;
			replaced = true;
			break;
		}
	}
	if (!replaced)
		m_catalogs.append(catalog);
	m_paths.insert(catalog.uuid, path);
	return true;
}

bool PlcCatalogLibrary::importCatalog(const QString &path, QString *error)
{
	QString read_error;
	const PlcCatalog incoming = PlcCatalog::readFromFile(path, &read_error);
	if (incoming.isNull()) {
		if (error)
			*error = read_error.isEmpty() ? QStringLiteral("not a PLC catalog")
										  : read_error;
		return false;
	}
	if (m_paths.contains(incoming.uuid) || catalog(incoming.uuid)) {
		if (error)
			*error = QStringLiteral("catalog %1 already exists")
							 .arg(incoming.uuid.toString());
		return false;
	}
	return saveCatalog(incoming, error);
}

bool PlcCatalogLibrary::removeCatalog(const QUuid &catalog_uuid, QString *error)
{
	const auto path_it = m_paths.constFind(catalog_uuid);
	if (path_it == m_paths.constEnd()) {
		if (error)
			*error = QStringLiteral("unknown PLC catalog %1")
					.arg(catalog_uuid.toString());
		return false;
	}
	const QString path = path_it.value();
	if (!path.isEmpty() && QFileInfo::exists(path) && !QFile::remove(path)) {
		if (error)
			*error = QStringLiteral("cannot remove %1").arg(path);
		return false;
	}
	m_paths.remove(catalog_uuid);
	for (int i = 0 ; i < m_catalogs.size() ; ++i)
		if (m_catalogs.at(i).uuid == catalog_uuid) {
			m_catalogs.removeAt(i);
			break;
		}
	return true;
}

bool PlcCatalogLibrary::exportCatalog(const QUuid &catalog_uuid, const QString &path,
									  QString *error) const
{
	const PlcCatalog *found = catalog(catalog_uuid);
	if (!found) {
		if (error)
			*error = QStringLiteral("unknown PLC catalog %1")
							 .arg(catalog_uuid.toString());
		return false;
	}
	return found->writeToFile(path, error);
}
