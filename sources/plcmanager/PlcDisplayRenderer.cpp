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
#include "PlcDisplayRenderer.h"

#include "PlcBoundElement.h"
#include "ElementsCollection/elementslocation.h"
#include "ElementsCollection/xmlelementcollection.h"
#include "NameList/nameslist.h"
#include "qetproject.h"

#include <QCoreApplication>
#include <QDomElement>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSet>
#include <QStringList>

namespace {

using Context = QMap<QString, QString>;

QString directionValue(PlcDisplayDirection direction)
{
	switch (direction) {
		case PlcDisplayDirection::Input: return QStringLiteral("input");
		case PlcDisplayDirection::Output: return QStringLiteral("output");
		case PlcDisplayDirection::Bidirectional: return QStringLiteral("bidirectional");
	}
	return QStringLiteral("input");
}

PlcDisplayDirection directionFromText(const QString &text)
{
	const QString value = text.trimmed().toLower();
	if (value == QLatin1String("output"))
		return PlcDisplayDirection::Output;
	if (value == QLatin1String("bidirectional") || value == QLatin1String("bidir"))
		return PlcDisplayDirection::Bidirectional;
	return PlcDisplayDirection::Input;
}

QString definitionKey(const PlcDisplayModule &module)
{
	QStringList fields;
	fields << module.title << module.type << module.manufacturer
		   << module.orderNumber << module.position;
	for (const PlcDisplayChannel &channel : module.channels) {
		fields << QString::number(channel.number)
			   << QString::number(static_cast<int>(channel.direction))
			   << QString::number(static_cast<int>(channel.signalKind))
			   << channel.dataType << channel.address << channel.tag
			   << channel.functionText << channel.comment;
	}
	for (const PlcTerminal &terminal : module.terminals)
		fields << terminal.uuid.toString() << terminal.connector
			   << terminal.number << terminal.name << terminal.kind;
	return fields.join(QChar(0x1f));
}

PlcDisplaySignalKind signalFromText(const QString &text)
{
	return text.trimmed().compare(QStringLiteral("analog"), Qt::CaseInsensitive) == 0
			? PlcDisplaySignalKind::Analog : PlcDisplaySignalKind::Digital;
}

QString signalValue(PlcDisplaySignalKind kind)
{
	return kind == PlcDisplaySignalKind::Analog
			? QStringLiteral("analog") : QStringLiteral("digital");
}

void put(Context &context, const QString &key, const QString &value)
{
	if (!value.isEmpty())
		context.insert(key, value);
}

void putModuleContext(Context &context, const PlcDisplayModule &module)
{
	put(context, QStringLiteral("module.uuid"), module.module_uuid.toString());
	put(context, QStringLiteral("module.name"), module.title);
	put(context, QStringLiteral("module.type"), module.type);
	put(context, QStringLiteral("module.manufacturer"), module.manufacturer);
	put(context, QStringLiteral("module.order_number"), module.orderNumber);
	put(context, QStringLiteral("module.position"), module.position);
	put(context, QStringLiteral("module.channel_count"), QString::number(module.channels.size()));
	put(context, QStringLiteral("module.terminal_count"), QString::number(module.terminals.size()));
	put(context, QStringLiteral("station.name"), module.stationName);
	put(context, QStringLiteral("station.plant"), module.stationPlant);
	put(context, QStringLiteral("station.location"), module.stationLocation);
	put(context, QStringLiteral("device.kind"), module.deviceKind);
	put(context, QStringLiteral("device.name"), module.deviceName);
	put(context, QStringLiteral("device.label"), module.deviceLabel);
	put(context, QStringLiteral("device.type"), module.deviceType);
	put(context, QStringLiteral("device.order_number"), module.deviceOrderNumber);
}

void putChannelContext(Context &context, const PlcDisplayChannel &channel,
					   int index, int count)
{
	put(context, QStringLiteral("channel.uuid"), channel.channel_uuid.toString());
	put(context, QStringLiteral("channel.number"), QString::number(channel.number));
	put(context, QStringLiteral("channel.address"), channel.address);
	put(context, QStringLiteral("channel.tag"), channel.tag);
	put(context, QStringLiteral("channel.io_type"), directionValue(channel.direction));
	put(context, QStringLiteral("channel.signal_kind"), signalValue(channel.signalKind));
	put(context, QStringLiteral("channel.data_type"), channel.dataType);
	put(context, QStringLiteral("channel.function_text"), channel.functionText);
	put(context, QStringLiteral("channel.comment"), channel.comment);
	put(context, QStringLiteral("channel.index"), QString::number(index + 1));
	put(context, QStringLiteral("channel.count"), QString::number(count));
}

void putTerminalContext(Context &context, const PlcTerminal &terminal)
{
	put(context, QStringLiteral("terminal.uuid"), terminal.uuid.toString());
	put(context, QStringLiteral("terminal.connector"), terminal.connector);
	put(context, QStringLiteral("terminal.number"), terminal.number);
	put(context, QStringLiteral("terminal.name"), terminal.name);
	put(context, QStringLiteral("terminal.kind"), terminal.kind);
	put(context, QStringLiteral("terminal.description"), terminal.description);
	put(context, QStringLiteral("terminal.comment"), terminal.comment);
	put(context, QStringLiteral("terminal.designation"), terminal.designation());
	put(context, QStringLiteral("terminal.label"), terminal.displayText());
}

QString applyFormat(QString value, const QString &format)
{
	const QString normalized = format.trimmed().toLower();
	if (normalized.isEmpty() || normalized == QLatin1String("none"))
		return value;
	if (normalized == QLatin1String("upper"))
		return value.toUpper();
	if (normalized == QLatin1String("lower"))
		return value.toLower();
	if (normalized == QLatin1String("trim"))
		return value.trimmed();
	if (normalized == QLatin1String("number")) {
		bool ok = false;
		const int number = value.trimmed().toInt(&ok);
		return ok ? QString::number(number) : value;
	}
	return value;
}

QString evaluatePattern(const QString &pattern, const Context &context)
{
	static const QRegularExpression placeholder(
				QStringLiteral("%\\{([^}]+)\\}"));
	QString result;
	int last = 0;
	for (const QRegularExpressionMatch &match : placeholder.globalMatch(pattern)) {
		result += pattern.mid(last, match.capturedStart() - last);
		result += context.value(match.captured(1));
		last = match.capturedEnd();
	}
	result += pattern.mid(last);
	return result;
}

bool conditionPasses(const QString &condition, const Context &context)
{
	if (condition.trimmed().isEmpty())
		return true;
	const QString value = evaluatePattern(condition, context).trimmed().toLower();
	return !(value.isEmpty() || value == QLatin1String("0")
			 || value == QLatin1String("false") || value == QLatin1String("no")
			 || value == QLatin1String("off"));
}

bool bindingValue(const PlcDisplayTemplateBinding &binding, const Context &context,
				  QString *value)
{
	if (!conditionPasses(binding.condition, context))
		return false;
	QString text = evaluatePattern(binding.source, context);
	text = applyFormat(text, binding.format);
	if (text.isEmpty()) {
		if (binding.omit_if_empty)
			return false;
		text = binding.empty_text;
	}
	if (text.isEmpty() && binding.omit_if_empty)
		return false;
	*value = binding.prefix + text + binding.suffix;
	return true;
}

QString renderJoined(const PlcDisplayTemplate &display_template,
					 const QString &target, const Context &context,
					 const QString &default_separator = QString())
{
	QStringList values;
	QString separator;
	for (const PlcDisplayTemplateBinding &binding : display_template.bindings) {
		if (binding.target != target)
			continue;
		if (separator.isEmpty() && !binding.separator.isEmpty())
			separator = binding.separator;
		QString value;
		if (bindingValue(binding, context, &value))
			values << value;
	}
	if (separator.isEmpty())
		separator = default_separator;
	return values.join(separator);
}

QStringList renderLines(const PlcDisplayTemplate &display_template,
						const QString &target, const Context &context)
{
	QStringList result;
	for (const PlcDisplayTemplateBinding &binding : display_template.bindings) {
		if (binding.target != target)
			continue;
		QString value;
		if (bindingValue(binding, context, &value))
			result << value;
	}
	return result;
}

QDomDocument startDefinition(const QUuid &uuid, int width, int height,
							 const QString &kind, const QString &name)
{
	QDomDocument document;
	QDomElement definition = document.createElement(QStringLiteral("definition"));
	definition.setAttribute(QStringLiteral("version"), QStringLiteral("0.100.0"));
	definition.setAttribute(QStringLiteral("type"), QStringLiteral("element"));
	definition.setAttribute(QStringLiteral("link_type"), QStringLiteral("simple"));
	definition.setAttribute(QStringLiteral("width"), width);
	definition.setAttribute(QStringLiteral("height"), height);
	definition.setAttribute(QStringLiteral("hotspot_x"), width / 2);
	definition.setAttribute(QStringLiteral("hotspot_y"), height / 2);
	document.appendChild(definition);

	QDomElement uuidElement = document.createElement(QStringLiteral("uuid"));
	uuidElement.setAttribute(QStringLiteral("uuid"), uuid.toString());
	definition.appendChild(uuidElement);

	QDomElement names = document.createElement(QStringLiteral("names"));
	QDomElement name_element = document.createElement(QStringLiteral("name"));
	name_element.setAttribute(QStringLiteral("lang"), QStringLiteral("en"));
	name_element.appendChild(document.createTextNode(
			name.isEmpty()
			? QCoreApplication::translate("PlcDisplayRenderer", "PLC display")
			: name));
	names.appendChild(name_element);
	definition.appendChild(names);

	QDomElement kindInformations = document.createElement(QStringLiteral("kindInformations"));
	QDomElement kind_element = document.createElement(QStringLiteral("kindInformation"));
	kind_element.setAttribute(QStringLiteral("name"), QStringLiteral("plc_display"));
	kind_element.appendChild(document.createTextNode(kind));
	kindInformations.appendChild(kind_element);
	definition.appendChild(kindInformations);

	QDomElement description = document.createElement(QStringLiteral("description"));
	definition.appendChild(description);
	return document;
}

void appendText(QDomElement &description, const QString &text,
				int x, int y, bool bold)
{
	QDomElement element = description.ownerDocument().createElement(QStringLiteral("text"));
	element.setAttribute(QStringLiteral("text"), text);
	element.setAttribute(QStringLiteral("x"), x);
	element.setAttribute(QStringLiteral("y"), y);
	element.setAttribute(QStringLiteral("rotation"), QStringLiteral("0"));
	element.setAttribute(QStringLiteral("font"), bold
			? QStringLiteral("Liberation Sans,10,-1,5,62,0,0,0,0,0,Bold")
			: QStringLiteral("Liberation Sans,8,-1,5,50,0,0,0,0,0,Regular"));
	element.setAttribute(QStringLiteral("color"), QStringLiteral("#000000"));
	description.appendChild(element);
}

void appendFrame(QDomElement &description, int left, int top, int width, int height,
				 int headerHeight)
{
	QDomDocument document = description.ownerDocument();
	QDomElement frame = document.createElement(QStringLiteral("rect"));
	frame.setAttribute(QStringLiteral("x"), left);
	frame.setAttribute(QStringLiteral("y"), top);
	frame.setAttribute(QStringLiteral("width"), width);
	frame.setAttribute(QStringLiteral("height"), height);
	frame.setAttribute(QStringLiteral("rx"), QStringLiteral("0"));
	frame.setAttribute(QStringLiteral("ry"), QStringLiteral("0"));
	frame.setAttribute(QStringLiteral("style"),
			QStringLiteral("line-style:normal;line-weight:normal;filling:none;color:black"));
	frame.setAttribute(QStringLiteral("antialias"), QStringLiteral("false"));
	description.appendChild(frame);

	QDomElement headerLine = document.createElement(QStringLiteral("line"));
	headerLine.setAttribute(QStringLiteral("x1"), left);
	headerLine.setAttribute(QStringLiteral("y1"), top + headerHeight);
	headerLine.setAttribute(QStringLiteral("x2"), left + width);
	headerLine.setAttribute(QStringLiteral("y2"), top + headerHeight);
	headerLine.setAttribute(QStringLiteral("end1"), QStringLiteral("none"));
	headerLine.setAttribute(QStringLiteral("end2"), QStringLiteral("none"));
	headerLine.setAttribute(QStringLiteral("length1"), QStringLiteral("1.5"));
	headerLine.setAttribute(QStringLiteral("length2"), QStringLiteral("1.5"));
	headerLine.setAttribute(QStringLiteral("style"),
			QStringLiteral("line-style:normal;line-weight:normal;filling:none;color:black"));
	headerLine.setAttribute(QStringLiteral("antialias"), QStringLiteral("false"));
	description.appendChild(headerLine);
}

int roundedHeight(int height)
{
	return height % 10 ? height + 10 - (height % 10) : height;
}

QString fallbackModuleTitle(const PlcDisplayModule &module)
{
	return module.title.isEmpty()
			? QCoreApplication::translate("PlcDisplayRenderer", "PLC module")
			: module.title;
}

QString fallbackModuleSubtitle(const PlcDisplayModule &module)
{
	QStringList parts;
	if (!module.type.isEmpty()) parts << module.type;
	if (!module.orderNumber.isEmpty()) parts << module.orderNumber;
	if (!module.position.isEmpty()) {
		parts << QCoreApplication::translate(
				"PlcDisplayRenderer", "Slot %1").arg(module.position);
	}
	if (!module.manufacturer.isEmpty()) parts << module.manufacturer;
	return parts.join(QStringLiteral(" · "));
}

struct ModuleRow
{
	const PlcDisplayChannel *channel = nullptr;
	PlcTerminal terminal;
	bool real_terminal = false;
};

QList<ModuleRow> moduleRows(const PlcDisplayModule &module,
							const PlcDisplayTemplate &display_template)
{
	const bool show_unused = display_template.boolParameter(
				QStringLiteral("show_unused"), true);
	const bool show_power = display_template.boolParameter(
				QStringLiteral("show_power"), true);
	const bool show_communication = display_template.boolParameter(
				QStringLiteral("show_communication"), true);
	QSet<QUuid> linked_terminals;
	QList<ModuleRow> rows;
	if (!module.terminals.isEmpty()) {
		for (const PlcTerminal &terminal : module.terminals) {
			const QString kind = terminal.kind.trimmed().toLower();
			if (kind == QLatin1String("reserve") || kind == QLatin1String("unused")) {
				if (!show_unused) continue;
			} else if (kind == QLatin1String("power") || kind == QLatin1String("ground")) {
				if (!show_power) continue;
			} else if (kind == QLatin1String("communication")
					   || kind == QLatin1String("bus")) {
				if (!show_communication) continue;
			}
			ModuleRow row;
			row.terminal = terminal;
			row.real_terminal = true;
			for (const PlcDisplayChannel &channel : module.channels) {
				if (!channel.terminal_uuid.isNull()
						&& channel.terminal_uuid == terminal.uuid) {
					row.channel = &channel;
					linked_terminals.insert(terminal.uuid);
					break;
				}
			}
			rows.append(row);
		}
		for (const PlcDisplayChannel &channel : module.channels) {
			if (!channel.terminal_uuid.isNull()
					&& linked_terminals.contains(channel.terminal_uuid))
				continue;
			ModuleRow row;
			row.channel = &channel;
			rows.append(row);
		}
		return rows;
	}
	for (const PlcDisplayChannel &channel : module.channels) {
		ModuleRow row;
		row.channel = &channel;
		rows.append(row);
	}
	return rows;
}

QString terminalNameForRow(const ModuleRow &row)
{
	if (row.real_terminal) {
		const QString designation = row.terminal.designation();
		if (!designation.isEmpty())
			return designation;
	}
	if (row.channel) {
		if (!row.channel->address.trimmed().isEmpty())
			return row.channel->address;
		return QString::number(row.channel->number);
	}
	if (!row.terminal.name.isEmpty())
		return row.terminal.name;
	return row.terminal.number;
}

Context rowContext(const PlcDisplayModule &module, const ModuleRow &row,
				   int row_index, int row_count)
{
	Context context;
	putModuleContext(context, module);
	if (row.channel)
		putChannelContext(context, *row.channel,
						  row_index, module.channels.size());
	if (row.real_terminal)
		putTerminalContext(context, row.terminal);
	put(context, QStringLiteral("row.index"), QString::number(row_index + 1));
	put(context, QStringLiteral("row.count"), QString::number(row_count));
	return context;
}

QString terminalUuidString(const QString &definition_uuid, const ModuleRow &row,
						   int index)
{
	if (row.real_terminal && !row.terminal.uuid.isNull()) {
		return QUuid::createUuidV5(
					QUuid(definition_uuid),
					QByteArrayLiteral("terminal/")
					+ row.terminal.uuid.toByteArray()).toString();
	}
	return QUuid::createUuidV5(
				QUuid(definition_uuid),
				QByteArrayLiteral("terminal/") + QByteArray::number(index)).toString();
}

QString fallbackTerminalRowText(const PlcDisplayChannel &channel)
{
	QStringList cells;
	cells << (channel.address.isEmpty()
			  ? QString::number(channel.number) : channel.address);
	if (!channel.tag.isEmpty()) cells << channel.tag;
	if (!channel.functionText.isEmpty()) cells << channel.functionText;
	if (!channel.comment.isEmpty()) cells << channel.comment;
	return cells.join(QStringLiteral("  "));
}


QDomElement writeDefinitionFile(const QDomDocument &definition,
								const QString &filePath,
								QString *errorMessage)
{
	if (definition.documentElement().isNull()) {
		if (errorMessage)
			*errorMessage = QCoreApplication::translate(
						"PlcDisplayRenderer", "empty PLC display definition");
		return QDomElement();
	}
	QByteArray xml = definition.toByteArray(2);
	if (!xml.startsWith("<?xml"))
		xml.prepend("<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n");
	if (!xml.endsWith('\n'))
		xml.append('\n');

	QSaveFile file(filePath);
	if (!file.open(QIODevice::WriteOnly)) {
		if (errorMessage)
			*errorMessage = file.errorString();
		return QDomElement();
	}
	if (file.write(xml) != xml.size()) {
		if (errorMessage)
			*errorMessage = file.errorString();
		file.cancelWriting();
		return QDomElement();
	}
	if (!file.commit()) {
		if (errorMessage)
			*errorMessage = file.errorString();
		return QDomElement();
	}
	return definition.documentElement();
}

} // namespace

PlcDisplayModule PlcDisplayRenderer::fromModel(const PlcStation &station,
												const PlcDevice &device,
												const PlcModule &module)
{
	PlcDisplayModule result;
	result.module_uuid = module.uuid;
	result.title = module.name;
	result.type = module.type;
	result.manufacturer = module.manufacturer;
	result.orderNumber = module.order_number;
	result.position = module.position;
	result.stationName = station.name;
	result.stationPlant = station.plant;
	result.stationLocation = station.location;
	result.deviceKind = device.kind;
	result.deviceName = device.name;
	result.deviceLabel = device.effectiveLabel();
	result.deviceType = device.type;
	result.deviceOrderNumber = device.order_number;
	result.terminals = module.terminals;
	for (const PlcChannel &channel : module.channels) {
		PlcDisplayChannel display;
		display.channel_uuid = channel.uuid;
		display.terminal_uuid = channel.terminal_uuid;
		display.number = channel.number;
		display.direction = directionFromText(channel.io_type);
		display.signalKind = signalFromText(channel.signal_kind);
		display.dataType = channel.data_type;
		display.address = channel.address;
		display.tag = channel.tag;
		display.functionText = channel.function_text;
		display.comment = channel.comment;
		result.channels.append(display);
	}
	return result;
}

PlcDisplayRack PlcDisplayRenderer::rackFromModel(const PlcStation &station,
												 const PlcDevice &device)
{
	PlcDisplayRack rack;
	rack.stationName = station.name;
	rack.stationPlant = station.plant;
	rack.stationLocation = station.location;
	rack.deviceKind = device.kind;
	rack.deviceName = device.name;
	rack.deviceLabel = device.effectiveLabel();
	rack.deviceType = device.type;
	rack.deviceOrderNumber = device.order_number;
	rack.deviceTerminals = device.terminals;
	for (const PlcModule &module : device.modules)
		rack.modules.append(fromModel(station, device, module));
	return rack;
}

QDomDocument PlcDisplayRenderer::moduleCardDefinition(
		const PlcDisplayModule &module, const QUuid &definitionUuid)
{
	return moduleCardDefinition(module,
								PlcDisplayTemplate::builtInTemplate(
									QStringLiteral("module_card")),
								definitionUuid);
}

QDomDocument PlcDisplayRenderer::moduleCardDefinition(
		const PlcDisplayModule &module,
		const PlcDisplayTemplate &display_template,
		const QUuid &definitionUuid)
{
	const QUuid uuid = definitionUuid.isNull()
			? QUuid::createUuid() : definitionUuid;
	const int width = display_template.intParameter(QStringLiteral("width"), 300);
	const int rowHeight = display_template.intParameter(QStringLiteral("row_height"), 22);
	const int headerHeight = display_template.intParameter(QStringLiteral("header_height"), 56);
	const int bottomMargin = display_template.intParameter(QStringLiteral("bottom_margin"), 12);
	const QList<ModuleRow> rows = moduleRows(module, display_template);
	const int height = roundedHeight(
				headerHeight + rows.size() * rowHeight + bottomMargin);
	const int halfWidth = width / 2;
	const int halfHeight = height / 2;
	const int left = -halfWidth;
	const int top = -halfHeight;

	Context base;
	putModuleContext(base, module);
	QString title = renderJoined(display_template, QStringLiteral("title"), base);
	if (title.isEmpty())
		title = fallbackModuleTitle(module);
	QString subtitle = renderJoined(display_template, QStringLiteral("subtitle"),
									base, QStringLiteral(" · "));
	if (subtitle.isEmpty())
		subtitle = fallbackModuleSubtitle(module);

	QDomDocument document = startDefinition(uuid, width, height,
											QStringLiteral("module_card"), title);
	QDomElement definition = document.documentElement();
	QDomElement description = definition.firstChildElement(QStringLiteral("description"));
	appendFrame(description, left, top, width, height, headerHeight);
	appendText(description, title, left + 10,
			   top + qMin(16, qMax(8, headerHeight / 3)), true);
	if (!subtitle.isEmpty())
		appendText(description, subtitle, left + 10,
				   top + qMin(36, qMax(16, headerHeight - 20)), false);

	for (int i = 0 ; i < rows.size() ; ++i) {
		const ModuleRow &row = rows.at(i);
		const int rowTop = top + headerHeight + i * rowHeight;
		const int rowMiddle = rowTop + rowHeight / 2;
		Context context = rowContext(module, row, i, rows.size());
		QString text = renderJoined(display_template, QStringLiteral("row"),
									context, QStringLiteral("  "));
		if (text.isEmpty() && row.channel && !row.real_terminal)
			text = fallbackTerminalRowText(*row.channel);
		if (!text.isEmpty())
			appendText(description, text, left + 10, rowMiddle + 3, false);

		bool outputSide = false;
		if (row.channel)
			outputSide = row.channel->direction != PlcDisplayDirection::Input;
		else {
			const QString kind = row.terminal.kind.trimmed().toLower();
			outputSide = kind == QLatin1String("communication")
					|| kind == QLatin1String("bus");
		}
		const QString terminalName = terminalNameForRow(row);
		QDomElement terminal = document.createElement(QStringLiteral("terminal"));
		terminal.setAttribute(QStringLiteral("uuid"),
							  terminalUuidString(uuid.toString(), row, i));
		terminal.setAttribute(QStringLiteral("name"), terminalName);
		terminal.setAttribute(QStringLiteral("x"), outputSide ? halfWidth : left);
		terminal.setAttribute(QStringLiteral("y"), rowMiddle);
		terminal.setAttribute(QStringLiteral("orientation"),
							  outputSide ? QStringLiteral("e") : QStringLiteral("w"));
		terminal.setAttribute(QStringLiteral("type"), QStringLiteral("Generic"));
		terminal.setAttribute(QStringLiteral("direction"),
							  row.channel ? directionValue(row.channel->direction)
										  : QStringLiteral("bidirectional"));
		terminal.setAttribute(QStringLiteral("signal"),
							  row.channel ? signalValue(row.channel->signalKind)
										  : QStringLiteral("digital"));
		description.appendChild(terminal);
	}
	return document;
}

QDomDocument PlcDisplayRenderer::definition(
		const PlcDisplayTemplate &display_template,
		const PlcDisplayModule &module,
		const QUuid &definitionUuid)
{
	const QString kind = display_template.kind;
	if (kind == QLatin1String("module_card"))
		return moduleCardDefinition(module, display_template, definitionUuid);
	if (kind == QLatin1String("table")) {
		const QUuid uuid = definitionUuid.isNull()
				? QUuid::createUuid() : definitionUuid;
		const int width = display_template.intParameter(QStringLiteral("width"), 420);
		const int rowHeight = display_template.intParameter(QStringLiteral("row_height"), 18);
		const int headerHeight = display_template.intParameter(QStringLiteral("header_height"), 34);
		const int bottomMargin = display_template.intParameter(QStringLiteral("bottom_margin"), 10);
		const int rows = module.channels.size();
		const int height = roundedHeight(headerHeight + rows * rowHeight + bottomMargin);
		const int left = -width / 2;
		const int top = -height / 2;
		Context base;
		putModuleContext(base, module);
		QString title = renderJoined(display_template, QStringLiteral("title"), base);
		if (title.isEmpty())
			title = fallbackModuleTitle(module);
		QDomDocument document = startDefinition(uuid, width, height,
												QStringLiteral("table"), title);
		QDomElement description = document.documentElement()
				.firstChildElement(QStringLiteral("description"));
		appendFrame(description, left, top, width, height, headerHeight);
		appendText(description, title, left + 10,
				   top + qMin(16, qMax(8, headerHeight / 2)), true);
		for (int i = 0 ; i < module.channels.size() ; ++i) {
			const PlcDisplayChannel &channel = module.channels.at(i);
			Context context = base;
			putChannelContext(context, channel, i, module.channels.size());
			for (const PlcTerminal &terminal : module.terminals)
				if (!channel.terminal_uuid.isNull()
						&& channel.terminal_uuid == terminal.uuid) {
					putTerminalContext(context, terminal);
					break;
				}
			QString text = renderJoined(display_template, QStringLiteral("row"),
										context, QStringLiteral("  "));
			if (text.isEmpty())
				text = fallbackTerminalRowText(channel);
			appendText(description, text, left + 10,
					   top + headerHeight + i * rowHeight + rowHeight - 4, false);
		}
		return document;
	}
	if (kind == QLatin1String("channel_exploded")) {
		const QUuid uuid = definitionUuid.isNull()
				? QUuid::createUuid() : definitionUuid;
		const int width = display_template.intParameter(QStringLiteral("width"), 180);
		const int height = display_template.intParameter(QStringLiteral("height"), 80);
		const int left = -width / 2;
		const int top = -height / 2;
		Context base;
		putModuleContext(base, module);
		const PlcDisplayChannel *channel = nullptr;
		if (!module.focus_channel_uuid.isNull()) {
			for (const PlcDisplayChannel &candidate : module.channels)
				if (candidate.channel_uuid == module.focus_channel_uuid) {
					channel = &candidate;
					break;
				}
		}
		if (!channel && !module.channels.isEmpty())
			channel = &module.channels.first();
		if (channel) {
			putChannelContext(base, *channel, 0, module.channels.size());
			for (const PlcTerminal &terminal : module.terminals)
				if (!channel->terminal_uuid.isNull()
						&& channel->terminal_uuid == terminal.uuid) {
					putTerminalContext(base, terminal);
					break;
				}
		}
		QString title = renderJoined(display_template, QStringLiteral("title"), base);
		if (title.isEmpty() && channel)
			title = channel->tag.isEmpty()
					? (channel->address.isEmpty() ? QString::number(channel->number)
												   : channel->address)
					: channel->tag;
		QString subtitle = renderJoined(display_template, QStringLiteral("subtitle"),
										base, QStringLiteral(" · "));
		QDomDocument document = startDefinition(uuid, width, height,
												QStringLiteral("channel_exploded"), title);
		QDomElement description = document.documentElement()
				.firstChildElement(QStringLiteral("description"));
		appendFrame(description, left, top, width, height, 28);
		appendText(description, title, left + 8, top + 18, true);
		if (!subtitle.isEmpty())
			appendText(description, subtitle, left + 8, top + 40, false);
		const QStringList lines = renderLines(display_template, QStringLiteral("line"), base);
		int lineY = top + 58;
		for (const QString &line : lines) {
			appendText(description, line, left + 8, lineY, false);
			lineY += 14;
		}
		if (channel) {
			const PlcTerminal *linked = nullptr;
			for (const PlcTerminal &terminal : module.terminals)
				if (!channel->terminal_uuid.isNull()
						&& channel->terminal_uuid == terminal.uuid) {
					linked = &terminal;
					break;
				}
			const QString name = linked && !linked->designation().isEmpty()
					? linked->designation()
					: (channel->address.isEmpty() ? QString::number(channel->number)
												   : channel->address);
			const bool outputSide = channel->direction != PlcDisplayDirection::Input;
			QDomElement terminal = document.createElement(QStringLiteral("terminal"));
			const QUuid terminalSource = linked && !linked->uuid.isNull()
					? linked->uuid
					: (!channel->terminal_uuid.isNull() ? channel->terminal_uuid
														 : channel->channel_uuid);
			terminal.setAttribute(QStringLiteral("uuid"),
								  QUuid::createUuidV5(
									  uuid,
									  QByteArrayLiteral("terminal/")
									  + terminalSource.toByteArray()).toString());
			terminal.setAttribute(QStringLiteral("name"), name);
			terminal.setAttribute(QStringLiteral("x"),
								  outputSide ? width / 2 : left);
			terminal.setAttribute(QStringLiteral("y"), 0);
			terminal.setAttribute(QStringLiteral("orientation"),
								  outputSide ? QStringLiteral("e") : QStringLiteral("w"));
			terminal.setAttribute(QStringLiteral("type"), QStringLiteral("Generic"));
			terminal.setAttribute(QStringLiteral("direction"),
								  directionValue(channel->direction));
			terminal.setAttribute(QStringLiteral("signal"),
								  signalValue(channel->signalKind));
			description.appendChild(terminal);
		}
		return document;
	}
	if (kind == QLatin1String("rack_overview")
			|| kind == QLatin1String("summary")) {
		PlcDisplayRack rack;
		rack.stationName = module.stationName;
		rack.stationPlant = module.stationPlant;
		rack.stationLocation = module.stationLocation;
		rack.deviceKind = module.deviceKind;
		rack.deviceName = module.deviceName;
		rack.deviceLabel = module.deviceLabel;
		rack.deviceType = module.deviceType;
		rack.deviceOrderNumber = module.deviceOrderNumber;
		rack.modules = {module};
		if (kind == QLatin1String("rack_overview"))
			return rackOverviewDefinition(display_template, rack, definitionUuid);
		return summaryDefinition(display_template, rack, definitionUuid);
	}
	return QDomDocument();
}

QDomDocument PlcDisplayRenderer::rackOverviewDefinition(
		const PlcDisplayTemplate &display_template,
		const PlcDisplayRack &rack,
		const QUuid &definitionUuid)
{
	const QUuid uuid = definitionUuid.isNull()
			? QUuid::createUuid() : definitionUuid;
	const int width = display_template.intParameter(QStringLiteral("width"), 360);
	const int rowHeight = display_template.intParameter(QStringLiteral("row_height"), 20);
	const int headerHeight = display_template.intParameter(QStringLiteral("header_height"), 44);
	const int bottomMargin = display_template.intParameter(QStringLiteral("bottom_margin"), 10);
	const int height = roundedHeight(
				headerHeight + rack.modules.size() * rowHeight + bottomMargin);
	const int left = -width / 2;
	const int top = -height / 2;
	Context base;
	put(base, QStringLiteral("station.name"), rack.stationName);
	put(base, QStringLiteral("station.plant"), rack.stationPlant);
	put(base, QStringLiteral("station.location"), rack.stationLocation);
	put(base, QStringLiteral("device.kind"), rack.deviceKind);
	put(base, QStringLiteral("device.name"), rack.deviceName);
	put(base, QStringLiteral("device.label"), rack.deviceLabel);
	put(base, QStringLiteral("device.type"), rack.deviceType);
	put(base, QStringLiteral("device.order_number"), rack.deviceOrderNumber);
	put(base, QStringLiteral("module.count"), QString::number(rack.modules.size()));
	QString title = renderJoined(display_template, QStringLiteral("title"), base);
	QString subtitle = renderJoined(display_template, QStringLiteral("subtitle"),
									base, QStringLiteral(" · "));
	QDomDocument document = startDefinition(uuid, width, height,
											QStringLiteral("rack_overview"), title);
	QDomElement description = document.documentElement()
			.firstChildElement(QStringLiteral("description"));
	appendFrame(description, left, top, width, height, headerHeight);
	appendText(description, title, left + 10,
			   top + qMin(16, qMax(8, headerHeight / 3)), true);
	if (!subtitle.isEmpty())
		appendText(description, subtitle, left + 10,
				   top + qMin(34, qMax(16, headerHeight - 10)), false);
	for (int i = 0 ; i < rack.modules.size() ; ++i) {
		Context context = base;
		putModuleContext(context, rack.modules.at(i));
		QString text = renderJoined(display_template, QStringLiteral("row"),
									context, QStringLiteral("  "));
		if (text.isEmpty())
			text = rack.modules.at(i).title;
		const int rowTop = top + headerHeight + i * rowHeight;
		appendText(description, text, left + 10, rowTop + rowHeight - 5, false);
	}
	return document;
}

QDomDocument PlcDisplayRenderer::summaryDefinition(
		const PlcDisplayTemplate &display_template,
		const PlcDisplayRack &rack,
		const QUuid &definitionUuid)
{
	const QUuid uuid = definitionUuid.isNull()
			? QUuid::createUuid() : definitionUuid;
	Context base;
	put(base, QStringLiteral("station.name"), rack.stationName);
	put(base, QStringLiteral("station.plant"), rack.stationPlant);
	put(base, QStringLiteral("station.location"), rack.stationLocation);
	put(base, QStringLiteral("device.kind"), rack.deviceKind);
	put(base, QStringLiteral("device.name"), rack.deviceName);
	put(base, QStringLiteral("device.label"), rack.deviceLabel);
	put(base, QStringLiteral("device.type"), rack.deviceType);
	put(base, QStringLiteral("device.order_number"), rack.deviceOrderNumber);
	int channels = 0;
	int terminals = rack.deviceTerminals.size();
	for (const PlcDisplayModule &module : rack.modules) {
		channels += module.channels.size();
		terminals += module.terminals.size();
	}
	put(base, QStringLiteral("station.count"), QStringLiteral("1"));
	put(base, QStringLiteral("device.count"),
		QString::number(qMax(1, rack.device_count)));
	put(base, QStringLiteral("module.count"), QString::number(rack.modules.size()));
	put(base, QStringLiteral("channel.count"), QString::number(channels));
	put(base, QStringLiteral("terminal.count"), QString::number(terminals));
	const QStringList lines = renderLines(display_template, QStringLiteral("line"), base);
	const int width = display_template.intParameter(QStringLiteral("width"), 300);
	const int rowHeight = display_template.intParameter(QStringLiteral("row_height"), 18);
	const int headerHeight = display_template.intParameter(QStringLiteral("header_height"), 44);
	const int bottomMargin = display_template.intParameter(QStringLiteral("bottom_margin"), 10);
	const int height = roundedHeight(headerHeight + lines.size() * rowHeight + bottomMargin);
	const int left = -width / 2;
	const int top = -height / 2;
	QString title = renderJoined(display_template, QStringLiteral("title"), base);
	QString subtitle = renderJoined(display_template, QStringLiteral("subtitle"),
									base, QStringLiteral(" · "));
	QDomDocument document = startDefinition(uuid, width, height,
											QStringLiteral("summary"), title);
	QDomElement description = document.documentElement()
			.firstChildElement(QStringLiteral("description"));
	appendFrame(description, left, top, width, height, headerHeight);
	appendText(description, title, left + 10,
			   top + qMin(16, qMax(8, headerHeight / 3)), true);
	if (!subtitle.isEmpty())
		appendText(description, subtitle, left + 10,
				   top + qMin(34, qMax(16, headerHeight - 10)), false);
	for (int i = 0 ; i < lines.size() ; ++i) {
		const int rowTop = top + headerHeight + i * rowHeight;
		appendText(description, lines.at(i), left + 10, rowTop + rowHeight - 5, false);
	}
	return document;
}

QDomDocument PlcDisplayRenderer::definitionForModel(
		const PlcManager &manager,
		const QUuid &model_uuid,
		const QString &kind,
		const PlcDisplayTemplate &display_template,
		const QUuid &definitionUuid)
{
	struct ModelContext {
		const PlcStation *station = nullptr;
		const PlcDevice *device = nullptr;
		const PlcModule *module = nullptr;
		const PlcChannel *channel = nullptr;
	};
	const auto find_context = [&manager, &model_uuid]() {
		ModelContext context;
		for (const PlcStation &station : manager.stations) {
			if (station.uuid == model_uuid) {
				context.station = &station;
				return context;
			}
			for (const PlcDevice &device : station.devices) {
				if (device.uuid == model_uuid) {
					context.station = &station;
					context.device = &device;
					return context;
				}
				for (const PlcModule &module : device.modules) {
					if (module.uuid == model_uuid) {
						context.station = &station;
						context.device = &device;
						context.module = &module;
						return context;
					}
					for (const PlcChannel &channel : module.channels) {
						if (channel.uuid == model_uuid) {
							context.station = &station;
							context.device = &device;
							context.module = &module;
							context.channel = &channel;
							return context;
						}
					}
				}
			}
		}
		return context;
	};
	const ModelContext context = find_context();
	if (!context.station)
		return QDomDocument();

	if (kind == QLatin1String("module_card")
			|| kind == QLatin1String("table")) {
		if (!context.module || !context.device)
			return QDomDocument();
		const PlcDisplayModule module = fromModel(
					*context.station, *context.device, *context.module);
		return definition(display_template, module, definitionUuid);
	}
	if (kind == QLatin1String("channel_exploded")) {
		if (!context.module || !context.device || !context.channel)
			return QDomDocument();
		PlcDisplayModule module = fromModel(
					*context.station, *context.device, *context.module);
		module.focus_channel_uuid = context.channel->uuid;
		return definition(display_template, module, definitionUuid);
	}
	if (kind == QLatin1String("rack_overview")) {
		if (!context.device)
			return QDomDocument();
		const PlcDisplayRack rack = rackFromModel(
					*context.station, *context.device);
		return rackOverviewDefinition(display_template, rack, definitionUuid);
	}
	if (kind == QLatin1String("summary")) {
		PlcDisplayRack rack;
		if (context.device) {
			rack = rackFromModel(*context.station, *context.device);
		} else {
			rack.stationName = context.station->name;
			rack.stationPlant = context.station->plant;
			rack.stationLocation = context.station->location;
			rack.device_count = context.station->devices.size();
			for (const PlcDevice &device : context.station->devices) {
				rack.deviceTerminals.append(device.terminals);
				for (const PlcModule &module : device.modules)
					rack.modules.append(fromModel(
							*context.station, device, module));
			}
		}
		return summaryDefinition(display_template, rack, definitionUuid);
	}
	return QDomDocument();
}

/**
	@brief PlcDisplayRenderer::exportElmt
	Write the generated module-card definition as a regular .elmt file.
	The export is atomic: an existing destination is replaced only after
	the complete file was written.
*/
QDomElement PlcDisplayRenderer::exportElmt(
		const PlcDisplayModule &module,
		const QString &filePath,
		const QUuid &definitionUuid,
		QString *errorMessage)
{
	return writeDefinitionFile(
				moduleCardDefinition(module, definitionUuid),
				filePath, errorMessage);
}

QDomElement PlcDisplayRenderer::exportModelElmt(
		const PlcManager &manager,
		const QUuid &model_uuid,
		const QString &kind,
		const PlcDisplayTemplate &display_template,
		const QString &filePath,
		const QUuid &definitionUuid,
		QString *errorMessage)
{
	const QDomDocument definition = definitionForModel(
				manager, model_uuid, kind, display_template, definitionUuid);
	return writeDefinitionFile(definition, filePath, errorMessage);
}

/**
	@brief PlcDisplayRenderer::createBoundModuleCard
	Create a real QElectroTech element bound to @p bindingUuid whose
	definition is the generated module-card definition. The generated
	definition is embedded in the project's collection.
*/
PlcBoundElement *PlcDisplayRenderer::createBoundModuleCard(
		QETProject *project,
		const PlcDisplayModule &module,
		const QUuid &bindingUuid,
		int *state)
{
	if (!project) {
		if (state) *state = 1;
		return nullptr;
	}
	XmlElementCollection *collection = project->embeddedElementCollection();
	if (!collection) {
		if (state) *state = 1;
		return nullptr;
	}
	if (!collection->createDir(QStringLiteral("import"),
							   QStringLiteral("plc_displays"), NamesList())) {
		if (state) *state = 1;
		return nullptr;
	}

	const QUuid binding = bindingUuid.isNull()
			? QUuid::createUuid() : bindingUuid;
	const QUuid definitionUuid = QUuid::createUuidV5(
			binding, definitionKey(module).toUtf8());

	QString key = binding.toString(QUuid::WithoutBraces);
	key.remove(QLatin1Char('-'));
	const QString fileName = QStringLiteral("module_card_%1.elmt").arg(key);
	const QString directoryPath = QStringLiteral("import/plc_displays");
	const QString path = directoryPath + QLatin1Char('/') + fileName;

	const QDomDocument definition =
			moduleCardDefinition(module, definitionUuid);
	bool stored = false;
	if (collection->element(path).isNull()) {
		stored = collection->addElementDefinition(
					directoryPath, fileName, definition.documentElement());
	} else {
		stored = collection->replaceElementDefinition(
					path, definition.documentElement());
	}
	if (!stored) {
		if (state) *state = 1;
		return nullptr;
	}

	const ElementsLocation location(QStringLiteral("embed://") + path, project);
	int itemState = 1;
	PlcBoundElement *item = new PlcBoundElement(location, binding, nullptr, &itemState);
	if (itemState != 0 || !item) {
		delete item;
		if (state) *state = itemState;
		return nullptr;
	}
	if (state) *state = 0;
	return item;
}
