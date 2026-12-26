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
#include "PlcDisplayTemplate.h"

#include <QDebug>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QTextStream>

#include <qetapp.h>

namespace {

void setString(QDomElement &element, const QString &name, const QString &value)
{
	if (!value.isEmpty())
		element.setAttribute(name, value);
}

void readUnknownAttributes(const QDomElement &element, const QSet<QString> &known,
						   QMap<QString, QString> &unknown)
{
	const QDomNamedNodeMap attributes = element.attributes();
	for (int i = 0; i < attributes.count(); ++i) {
		const QString name = attributes.item(i).nodeName();
		if (!known.contains(name))
			unknown.insert(name, element.attribute(name));
	}
}

void writeUnknownAttributes(QDomElement &element,
							const QMap<QString, QString> &unknown)
{
	for (auto it = unknown.constBegin(); it != unknown.constEnd(); ++it)
		element.setAttribute(it.key(), it.value());
}

void readUnknownChildren(const QDomElement &element, const QSet<QString> &known,
						 QStringList &unknown)
{
	for (QDomElement child = element.firstChildElement(); !child.isNull();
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

QDomElement bindingToXml(const PlcDisplayTemplateBinding &binding,
						 QDomDocument &document)
{
	QDomElement element = document.createElement(QStringLiteral("binding"));
	setString(element, QStringLiteral("target"), binding.target);
	setString(element, QStringLiteral("source"), binding.source);
	setString(element, QStringLiteral("separator"), binding.separator);
	setString(element, QStringLiteral("prefix"), binding.prefix);
	setString(element, QStringLiteral("suffix"), binding.suffix);
	setString(element, QStringLiteral("format"), binding.format);
	setString(element, QStringLiteral("empty_text"), binding.empty_text);
	setString(element, QStringLiteral("condition"), binding.condition);
	if (!binding.omit_if_empty)
		element.setAttribute(QStringLiteral("omit_if_empty"), QStringLiteral("false"));
	return element;
}

PlcDisplayTemplateBinding bindingFromXml(const QDomElement &element)
{
	PlcDisplayTemplateBinding binding;
	binding.target = element.attribute(QStringLiteral("target"));
	binding.source = element.attribute(QStringLiteral("source"));
	binding.separator = element.attribute(QStringLiteral("separator"));
	binding.prefix = element.attribute(QStringLiteral("prefix"));
	binding.suffix = element.attribute(QStringLiteral("suffix"));
	binding.format = element.attribute(QStringLiteral("format"));
	binding.empty_text = element.attribute(QStringLiteral("empty_text"));
	binding.condition = element.attribute(QStringLiteral("condition"));
	if (element.hasAttribute(QStringLiteral("omit_if_empty"))) {
		const QString value = element.attribute(QStringLiteral("omit_if_empty")).trimmed().toLower();
		binding.omit_if_empty = value != QLatin1String("false")
				&& value != QLatin1String("0") && value != QLatin1String("no");
	}
	return binding;
}

QString sanitizedFileName(const QString &name)
{
	QString base = name.trimmed();
	base.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9._-]+")),
				 QStringLiteral("_"));
	while (base.startsWith(QLatin1Char('.')) || base.startsWith(QLatin1Char('_')))
		base.remove(0, 1);
	if (base.isEmpty())
		base = QStringLiteral("template");
	return base;
}

PlcDisplayTemplateBinding makeBinding(const QString &target,
									  const QString &source,
									  const QString &separator = QString())
{
	PlcDisplayTemplateBinding binding;
	binding.target = target;
	binding.source = source;
	binding.separator = separator;
	return binding;
}

} // namespace

bool PlcDisplayTemplateBinding::operator==(
		const PlcDisplayTemplateBinding &other) const
{
	return target == other.target && source == other.source
			&& separator == other.separator && prefix == other.prefix
			&& suffix == other.suffix && format == other.format
			&& empty_text == other.empty_text && condition == other.condition
			&& omit_if_empty == other.omit_if_empty;
}

PlcDisplayTemplate PlcDisplayTemplate::copied(const QString &new_id) const
{
	PlcDisplayTemplate copy = *this;
	copy.uuid = QUuid::createUuid();
	if (!new_id.isEmpty())
		copy.id = new_id;
	else if (!id.isEmpty())
		copy.id = id + QStringLiteral("_copy");
	if (!name.isEmpty())
		copy.name = name + QStringLiteral(" (copy)");
	return copy;
}

QString PlcDisplayTemplate::parameter(const QString &key,
									  const QString &fallback) const
{
	return parameters.value(key, fallback);
}

int PlcDisplayTemplate::intParameter(const QString &key, int fallback) const
{
	bool ok = false;
	const int value = parameters.value(key).trimmed().toInt(&ok);
	return ok ? value : fallback;
}

bool PlcDisplayTemplate::boolParameter(const QString &key, bool fallback) const
{
	if (!parameters.contains(key))
		return fallback;
	const QString value = parameters.value(key).trimmed().toLower();
	if (value.isEmpty())
		return fallback;
	return value == QLatin1String("true") || value == QLatin1String("1")
			|| value == QLatin1String("yes") || value == QLatin1String("on");
}

QList<PlcDisplayTemplateBinding> PlcDisplayTemplate::bindingsFor(
		const QString &target) const
{
	QList<PlcDisplayTemplateBinding> result;
	for (const PlcDisplayTemplateBinding &binding : bindings)
		if (binding.target == target)
			result.append(binding);
	return result;
}

QDomElement PlcDisplayTemplate::toXml(QDomDocument &document) const
{
	if (isNull())
		return QDomElement();
	QDomElement element = document.createElement(QStringLiteral("plc_display_template"));
	element.setAttribute(QStringLiteral("version"), QString::number(version));
	element.setAttribute(QStringLiteral("uuid"), uuid.toString());
	setString(element, QStringLiteral("id"), id);
	setString(element, QStringLiteral("kind"), kind);
	setString(element, QStringLiteral("name"), name);
	setString(element, QStringLiteral("comment"), comment);
	writeUnknownAttributes(element, unknown_attributes);
	for (auto it = parameters.constBegin(); it != parameters.constEnd(); ++it) {
		QDomElement parameter_element = document.createElement(QStringLiteral("parameter"));
		parameter_element.setAttribute(QStringLiteral("name"), it.key());
		parameter_element.setAttribute(QStringLiteral("value"), it.value());
		element.appendChild(parameter_element);
	}
	for (const PlcDisplayTemplateBinding &binding : bindings)
		element.appendChild(bindingToXml(binding, document));
	writeUnknownChildren(document, element, unknown_children);
	return element;
}

PlcDisplayTemplate PlcDisplayTemplate::fromXml(const QDomElement &element,
											  QString *error)
{
	PlcDisplayTemplate result;
	if (element.isNull()
			|| element.tagName() != QLatin1String("plc_display_template")) {
		if (error)
			*error = QStringLiteral("not a PLC display template");
		return result;
	}
	if (error)
		error->clear();
	bool ok = false;
	const int version = element.attribute(QStringLiteral("version")).toInt(&ok);
	result.version = ok && version > 0 ? version : 1;
	if (result.version > 1) {
		qWarning().noquote()
				<< QStringLiteral("PLC display template: version %1 is newer than 1, "
								  "reading what is known")
					   .arg(result.version);
	}
	result.uuid = QUuid(element.attribute(QStringLiteral("uuid")));
	if (result.uuid.isNull())
		result.uuid = QUuid::createUuid();
	static const QSet<QString> known_attributes{
		QStringLiteral("version"), QStringLiteral("uuid"), QStringLiteral("id"),
		QStringLiteral("kind"), QStringLiteral("name"), QStringLiteral("comment")};
	readUnknownAttributes(element, known_attributes, result.unknown_attributes);
	static const QSet<QString> known_children{
		QStringLiteral("parameter"), QStringLiteral("binding")};
	readUnknownChildren(element, known_children, result.unknown_children);
	result.id = element.attribute(QStringLiteral("id"));
	result.kind = element.attribute(QStringLiteral("kind"));
	result.name = element.attribute(QStringLiteral("name"));
	result.comment = element.attribute(QStringLiteral("comment"));
	for (QDomElement child = element.firstChildElement(QStringLiteral("parameter"));
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("parameter"))) {
		const QString name = child.attribute(QStringLiteral("name"));
		if (!name.isEmpty())
			result.parameters.insert(name, child.attribute(QStringLiteral("value")));
	}
	for (QDomElement child = element.firstChildElement(QStringLiteral("binding"));
		 !child.isNull() ; child = child.nextSiblingElement(QStringLiteral("binding")))
		result.bindings.append(bindingFromXml(child));
	if (result.id.isEmpty())
		result.id = result.kind;
	return result;
}

bool PlcDisplayTemplate::writeToFile(const QString &path, QString *error) const
{
	if (isNull()) {
		if (error)
			*error = QStringLiteral("empty PLC display template");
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

PlcDisplayTemplate PlcDisplayTemplate::readFromFile(const QString &path,
													QString *error)
{
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly)) {
		if (error)
			*error = QStringLiteral("cannot read %1: %2").arg(path, file.errorString());
		return PlcDisplayTemplate();
	}
	QDomDocument document;
	const auto parse = document.setContent(
				&file, QDomDocument::ParseOption::PreserveSpacingOnlyNodes);
	if (!parse) {
		if (error)
			*error = QStringLiteral("cannot parse %1: %2 (line %3, column %4)")
						   .arg(path, parse.errorMessage)
						   .arg(parse.errorLine).arg(parse.errorColumn);
		return PlcDisplayTemplate();
	}
	PlcDisplayTemplate item = fromXml(document.documentElement(), error);
	if (item.isNull() && error && error->isEmpty())
		*error = QStringLiteral("not a PLC display template");
	return item;
}

bool PlcDisplayTemplate::operator==(const PlcDisplayTemplate &other) const
{
	return uuid == other.uuid && id == other.id && version == other.version
			&& kind == other.kind && name == other.name && comment == other.comment
			&& parameters == other.parameters && bindings == other.bindings
			&& unknown_attributes == other.unknown_attributes
			&& unknown_children == other.unknown_children;
}

QStringList PlcDisplayTemplate::kinds()
{
	return {QStringLiteral("table"), QStringLiteral("module_card"),
			QStringLiteral("rack_overview"), QStringLiteral("channel_exploded"),
			QStringLiteral("summary")};
}

QList<PlcDisplayTemplate> PlcDisplayTemplate::builtInTemplates()
{
	const QUuid ns(QStringLiteral("{8f0f2d3c-4a51-4c53-9c69-6b8c8b4e5a71}"));
	const auto uuid_for = [&ns](const QString &key) {
		return QUuid::createUuidV5(ns, key.toUtf8());
	};
	const auto make = [&uuid_for](const QString &kind, const QString &name,
								  const QString &comment) {
		PlcDisplayTemplate item;
		item.uuid = uuid_for(QStringLiteral("builtin/") + kind);
		item.id = QStringLiteral("builtin_") + kind;
		item.version = 1;
		item.kind = kind;
		item.name = name;
		item.comment = comment;
		return item;
	};

	PlcDisplayTemplate card = make(
				QStringLiteral("module_card"), QStringLiteral("Module card"),
				QStringLiteral("Compact module card with real terminals"));
	card.parameters.insert(QStringLiteral("width"), QStringLiteral("300"));
	card.parameters.insert(QStringLiteral("row_height"), QStringLiteral("22"));
	card.parameters.insert(QStringLiteral("header_height"), QStringLiteral("56"));
	card.parameters.insert(QStringLiteral("bottom_margin"), QStringLiteral("12"));
	card.parameters.insert(QStringLiteral("show_unused"), QStringLiteral("true"));
	card.parameters.insert(QStringLiteral("show_power"), QStringLiteral("true"));
	card.parameters.insert(QStringLiteral("show_communication"), QStringLiteral("true"));
	card.bindings = {
		makeBinding(QStringLiteral("title"), QStringLiteral("%{module.name}")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{module.type}"),
					QStringLiteral(" · ")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{module.order_number}")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("Slot %{module.position}")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{module.manufacturer}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{terminal.label}"),
					QStringLiteral("  ")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.address}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.tag}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.function_text}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.comment}"))};

	PlcDisplayTemplate table = make(
				QStringLiteral("table"), QStringLiteral("Channel table"),
				QStringLiteral("Channel list as a compact table"));
	table.parameters.insert(QStringLiteral("width"), QStringLiteral("420"));
	table.parameters.insert(QStringLiteral("row_height"), QStringLiteral("18"));
	table.parameters.insert(QStringLiteral("header_height"), QStringLiteral("34"));
	table.parameters.insert(QStringLiteral("bottom_margin"), QStringLiteral("10"));
	table.bindings = {
		makeBinding(QStringLiteral("title"), QStringLiteral("%{module.name}")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{device.name}"),
					QStringLiteral(" · ")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{module.position}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.address}"),
					QStringLiteral("  ")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.tag}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.io_type}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.signal_kind}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.data_type}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.function_text}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{channel.comment}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{terminal.label}"))};

	PlcDisplayTemplate rack = make(
				QStringLiteral("rack_overview"), QStringLiteral("Rack overview"),
				QStringLiteral("Device rack with its modules"));
	rack.parameters.insert(QStringLiteral("width"), QStringLiteral("360"));
	rack.parameters.insert(QStringLiteral("row_height"), QStringLiteral("20"));
	rack.parameters.insert(QStringLiteral("header_height"), QStringLiteral("44"));
	rack.parameters.insert(QStringLiteral("bottom_margin"), QStringLiteral("10"));
	rack.bindings = {
		makeBinding(QStringLiteral("title"), QStringLiteral("%{station.name}")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{device.name}"),
					QStringLiteral(" · ")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{device.type}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{module.position}"),
					QStringLiteral("  ")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{module.name}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{module.type}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{module.order_number}")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{module.channel_count} ch")),
		makeBinding(QStringLiteral("row"), QStringLiteral("%{module.terminal_count} terminals"))};

	PlcDisplayTemplate exploded = make(
				QStringLiteral("channel_exploded"), QStringLiteral("Channel symbol"),
				QStringLiteral("Single channel with its terminal"));
	exploded.parameters.insert(QStringLiteral("width"), QStringLiteral("180"));
	exploded.parameters.insert(QStringLiteral("height"), QStringLiteral("80"));
	exploded.bindings = {
		makeBinding(QStringLiteral("title"), QStringLiteral("%{channel.tag}")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{channel.address}"),
					QStringLiteral(" · ")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{channel.function_text}")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{channel.data_type}")),
		makeBinding(QStringLiteral("line"), QStringLiteral("%{terminal.label}"))};

	PlcDisplayTemplate summary = make(
				QStringLiteral("summary"), QStringLiteral("Summary"),
				QStringLiteral("Module, channel and terminal counts"));
	summary.parameters.insert(QStringLiteral("width"), QStringLiteral("300"));
	summary.parameters.insert(QStringLiteral("row_height"), QStringLiteral("18"));
	summary.parameters.insert(QStringLiteral("header_height"), QStringLiteral("44"));
	summary.parameters.insert(QStringLiteral("bottom_margin"), QStringLiteral("10"));
	summary.bindings = {
		makeBinding(QStringLiteral("title"), QStringLiteral("%{station.name}")),
		makeBinding(QStringLiteral("subtitle"), QStringLiteral("%{device.name}"),
					QStringLiteral(" · ")),
		makeBinding(QStringLiteral("line"), QStringLiteral("Stations: %{station.count}")),
		makeBinding(QStringLiteral("line"), QStringLiteral("Devices: %{device.count}")),
		makeBinding(QStringLiteral("line"), QStringLiteral("Modules: %{module.count}")),
		makeBinding(QStringLiteral("line"), QStringLiteral("Channels: %{channel.count}")),
		makeBinding(QStringLiteral("line"), QStringLiteral("Terminals: %{terminal.count}"))};

	return {card, table, rack, exploded, summary};
}

PlcDisplayTemplate PlcDisplayTemplate::builtInTemplate(const QString &kind)
{
	for (const PlcDisplayTemplate &item : builtInTemplates())
		if (item.kind == kind)
			return item;
	return PlcDisplayTemplate();
}

PlcDisplayTemplateLibrary::PlcDisplayTemplateLibrary(const QString &directory) :
	m_directory(directory.isEmpty() ? defaultDirectory()
									: QDir(directory).absolutePath())
{
}

QString PlcDisplayTemplateLibrary::defaultDirectory()
{
	return QDir(QETApp::configDir()).filePath(QStringLiteral("plcdisplays"));
}

void PlcDisplayTemplateLibrary::setDirectory(const QString &directory)
{
	m_directory = directory.isEmpty() ? defaultDirectory()
									  : QDir(directory).absolutePath();
}

bool PlcDisplayTemplateLibrary::reload(QStringList *errors)
{
	m_templates.clear();
	m_paths.clear();
	m_errors.clear();
	QDir directory(m_directory);
	if (!directory.exists()) {
		if (errors)
			errors->clear();
		return true;
	}
	const QFileInfoList files = directory.entryInfoList(
				{QStringLiteral("*.qetplcdisp")}, QDir::Files, QDir::Name);
	for (const QFileInfo &info : files) {
		QString error;
		const PlcDisplayTemplate item = PlcDisplayTemplate::readFromFile(
					info.absoluteFilePath(), &error);
		if (item.isNull()) {
			m_errors << QStringLiteral("%1: %2").arg(info.absoluteFilePath(), error);
			continue;
		}
		if (m_paths.contains(item.uuid)) {
			m_errors << QStringLiteral("%1: duplicate template uuid %2")
								.arg(info.absoluteFilePath(), item.uuid.toString());
			continue;
		}
		m_templates.append(item);
		m_paths.insert(item.uuid, info.absoluteFilePath());
	}
	if (errors)
		*errors = m_errors;
	return true;
}

QList<PlcDisplayTemplate> PlcDisplayTemplateLibrary::allTemplates() const
{
	QList<PlcDisplayTemplate> result = PlcDisplayTemplate::builtInTemplates();
	result.append(m_templates);
	return result;
}

PlcDisplayTemplate PlcDisplayTemplateLibrary::find(const QUuid &template_uuid) const
{
	for (const PlcDisplayTemplate &item : m_templates)
		if (item.uuid == template_uuid)
			return item;
	for (const PlcDisplayTemplate &item : PlcDisplayTemplate::builtInTemplates())
		if (item.uuid == template_uuid)
			return item;
	return PlcDisplayTemplate();
}

PlcDisplayTemplate PlcDisplayTemplateLibrary::templateForKind(
		const QString &kind) const
{
	for (const PlcDisplayTemplate &item : m_templates)
		if (item.kind == kind)
			return item;
	return PlcDisplayTemplate::builtInTemplate(kind);
}

QString PlcDisplayTemplateLibrary::pathOf(const QUuid &template_uuid) const
{
	return m_paths.value(template_uuid);
}

bool PlcDisplayTemplateLibrary::saveTemplate(const PlcDisplayTemplate &item,
											 QString *error)
{
	if (item.isNull()) {
		if (error)
			*error = QStringLiteral("empty PLC display template");
		return false;
	}
	for (const PlcDisplayTemplate &built_in : PlcDisplayTemplate::builtInTemplates()) {
		if (built_in.uuid == item.uuid) {
			if (error)
				*error = QStringLiteral("built-in display templates are read-only");
			return false;
		}
	}
	QDir directory(m_directory);
	if (!directory.exists() && !directory.mkpath(QStringLiteral("."))) {
		if (error)
			*error = QStringLiteral("cannot create %1").arg(m_directory);
		return false;
	}
	QString path = m_paths.value(item.uuid);
	if (path.isEmpty()) {
		const QString base = sanitizedFileName(item.id.isEmpty() ? item.name : item.id);
		path = directory.filePath(base + QStringLiteral(".qetplcdisp"));
		if (QFileInfo::exists(path)) {
			const PlcDisplayTemplate existing = PlcDisplayTemplate::readFromFile(path);
			if (existing.uuid != item.uuid) {
				const QString suffix =
						item.uuid.toString(QUuid::WithoutBraces).left(8);
				path = directory.filePath(
							QStringLiteral("%1-%2.qetplcdisp").arg(base, suffix));
				int number = 2;
				while (QFileInfo::exists(path))
					path = directory.filePath(
								QStringLiteral("%1-%2-%3.qetplcdisp")
										.arg(base, suffix).arg(number++));
			}
		}
	}
	if (!item.writeToFile(path, error))
		return false;
	bool replaced = false;
	for (PlcDisplayTemplate &known : m_templates) {
		if (known.uuid == item.uuid) {
			known = item;
			replaced = true;
			break;
		}
	}
	if (!replaced)
		m_templates.append(item);
	m_paths.insert(item.uuid, path);
	return true;
}

bool PlcDisplayTemplateLibrary::removeTemplate(const QUuid &template_uuid,
												QString *error)
{
	for (const PlcDisplayTemplate &built_in : PlcDisplayTemplate::builtInTemplates()) {
		if (built_in.uuid == template_uuid) {
			if (error)
				*error = QStringLiteral("built-in display templates are read-only");
			return false;
		}
	}
	const QString path = m_paths.value(template_uuid);
	if (path.isEmpty()) {
		if (error)
			*error = QStringLiteral("unknown user display template %1")
							 .arg(template_uuid.toString());
		return false;
	}
	if (QFileInfo::exists(path) && !QFile::remove(path)) {
		if (error)
			*error = QStringLiteral("cannot remove %1").arg(path);
		return false;
	}
	m_paths.remove(template_uuid);
	for (int i = 0 ; i < m_templates.size() ; ++i) {
		if (m_templates.at(i).uuid == template_uuid) {
			m_templates.removeAt(i);
			break;
		}
	}
	return true;
}

bool PlcDisplayTemplateLibrary::importTemplate(const QString &path, QString *error)
{
	QString read_error;
	const PlcDisplayTemplate incoming =
			PlcDisplayTemplate::readFromFile(path, &read_error);
	if (incoming.isNull()) {
		if (error)
			*error = read_error.isEmpty() ? QStringLiteral("not a PLC display template")
										  : read_error;
		return false;
	}
	if (m_paths.contains(incoming.uuid) || !find(incoming.uuid).isNull()) {
		if (error)
			*error = QStringLiteral("template %1 already exists")
							 .arg(incoming.uuid.toString());
		return false;
	}
	return saveTemplate(incoming, error);
}

bool PlcDisplayTemplateLibrary::exportTemplate(const QUuid &template_uuid,
												const QString &path,
												QString *error) const
{
	const PlcDisplayTemplate item = find(template_uuid);
	if (item.isNull()) {
		if (error)
			*error = QStringLiteral("unknown PLC display template %1")
							 .arg(template_uuid.toString());
		return false;
	}
	return item.writeToFile(path, error);
}
