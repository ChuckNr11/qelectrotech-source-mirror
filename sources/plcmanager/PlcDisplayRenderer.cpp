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
#include <QSaveFile>
#include <QStringList>

namespace {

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
	return fields.join(QChar(0x1f));
}

QString directionValue(PlcDisplayDirection direction)
{
	switch (direction) {
		case PlcDisplayDirection::Input: return QStringLiteral("input");
		case PlcDisplayDirection::Output: return QStringLiteral("output");
		case PlcDisplayDirection::Bidirectional: return QStringLiteral("bidirectional");
	}
	return QStringLiteral("input");
}

QString signalValue(PlcDisplaySignalKind kind)
{
	return kind == PlcDisplaySignalKind::Analog
			? QStringLiteral("analog") : QStringLiteral("digital");
}

}

/**
	@brief PlcDisplayRenderer::moduleCardDefinition
	Build a valid element definition for a module card. Every channel gets
	a terminal at the card border: inputs on the left, outputs and
	bidirectional channels on the right. Text describes the model, the
	terminals are ordinary QElectroTech terminals.
	@param module card data
	@param definitionUuid UUID of the definition, generated when null
	@return the XML document holding the definition
*/
QDomDocument PlcDisplayRenderer::moduleCardDefinition(
		const PlcDisplayModule &module,
		const QUuid &definitionUuid)
{
	const QUuid uuid = definitionUuid.isNull()
			? QUuid::createUuid() : definitionUuid;

	constexpr int width = 300;
	constexpr int rowHeight = 22;
	constexpr int headerHeight = 56;
	constexpr int bottomMargin = 12;
	int height = headerHeight + module.channels.size() * rowHeight + bottomMargin;
	if (height % 10)
		height += 10 - (height % 10);
	const int halfWidth = width / 2;
	const int halfHeight = height / 2;
	const int left = -halfWidth;
	const int top = -halfHeight;

	QDomDocument document;
	QDomElement definition = document.createElement(QStringLiteral("definition"));
	definition.setAttribute(QStringLiteral("version"), QStringLiteral("0.100.0"));
	definition.setAttribute(QStringLiteral("type"), QStringLiteral("element"));
	definition.setAttribute(QStringLiteral("link_type"), QStringLiteral("simple"));
	definition.setAttribute(QStringLiteral("width"), width);
	definition.setAttribute(QStringLiteral("height"), height);
	definition.setAttribute(QStringLiteral("hotspot_x"), halfWidth);
	definition.setAttribute(QStringLiteral("hotspot_y"), halfHeight);
	document.appendChild(definition);

	QDomElement uuidElement = document.createElement(QStringLiteral("uuid"));
	uuidElement.setAttribute(QStringLiteral("uuid"), uuid.toString());
	definition.appendChild(uuidElement);

	QDomElement names = document.createElement(QStringLiteral("names"));
	QDomElement name = document.createElement(QStringLiteral("name"));
	name.setAttribute(QStringLiteral("lang"), QStringLiteral("en"));
	name.appendChild(document.createTextNode(
			module.title.isEmpty()
			? QCoreApplication::translate("PlcDisplayRenderer", "PLC module")
			: module.title));
	names.appendChild(name);
	definition.appendChild(names);

	QDomElement kindInformations = document.createElement(QStringLiteral("kindInformations"));
	QDomElement kind = document.createElement(QStringLiteral("kindInformation"));
	kind.setAttribute(QStringLiteral("name"), QStringLiteral("plc_display"));
	kind.appendChild(document.createTextNode(QStringLiteral("module_card")));
	kindInformations.appendChild(kind);
	definition.appendChild(kindInformations);

	QDomElement description = document.createElement(QStringLiteral("description"));
	definition.appendChild(description);

	const auto appendText = [&document, &description](
			const QString &text, int x, int y, bool bold) {
		QDomElement element = document.createElement(QStringLiteral("text"));
		element.setAttribute(QStringLiteral("text"), text);
		element.setAttribute(QStringLiteral("x"), x);
		element.setAttribute(QStringLiteral("y"), y);
		element.setAttribute(QStringLiteral("rotation"), QStringLiteral("0"));
		element.setAttribute(QStringLiteral("font"), bold
				? QStringLiteral("Liberation Sans,10,-1,5,62,0,0,0,0,0,Bold")
				: QStringLiteral("Liberation Sans,8,-1,5,50,0,0,0,0,0,Regular"));
		element.setAttribute(QStringLiteral("color"), QStringLiteral("#000000"));
		description.appendChild(element);
	};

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
	headerLine.setAttribute(QStringLiteral("x2"), halfWidth);
	headerLine.setAttribute(QStringLiteral("y2"), top + headerHeight);
	headerLine.setAttribute(QStringLiteral("end1"), QStringLiteral("none"));
	headerLine.setAttribute(QStringLiteral("end2"), QStringLiteral("none"));
	headerLine.setAttribute(QStringLiteral("length1"), QStringLiteral("1.5"));
	headerLine.setAttribute(QStringLiteral("length2"), QStringLiteral("1.5"));
	headerLine.setAttribute(QStringLiteral("style"),
			QStringLiteral("line-style:normal;line-weight:normal;filling:none;color:black"));
	headerLine.setAttribute(QStringLiteral("antialias"), QStringLiteral("false"));
	description.appendChild(headerLine);

	const QString title = module.title.isEmpty()
			? QCoreApplication::translate("PlcDisplayRenderer", "PLC module")
			: module.title;
	appendText(title, left + 10, top + 16, true);

	QStringList subtitleParts;
	if (!module.type.isEmpty()) subtitleParts << module.type;
	if (!module.orderNumber.isEmpty()) subtitleParts << module.orderNumber;
	if (!module.position.isEmpty()) {
		subtitleParts << QCoreApplication::translate(
				"PlcDisplayRenderer", "Slot %1").arg(module.position);
	}
	if (!module.manufacturer.isEmpty()) subtitleParts << module.manufacturer;
	appendText(subtitleParts.join(QStringLiteral(" · ")),
			   left + 10, top + 36, false);

	for (int i = 0; i < module.channels.size(); ++i) {
		const PlcDisplayChannel &channel = module.channels.at(i);
		const int rowTop = top + headerHeight + i * rowHeight;
		const int rowMiddle = rowTop + rowHeight / 2;
		QStringList cells;
		cells << (channel.address.isEmpty()
				  ? QString::number(channel.number) : channel.address);
		if (!channel.tag.isEmpty()) cells << channel.tag;
		if (!channel.functionText.isEmpty()) cells << channel.functionText;
		if (!channel.comment.isEmpty()) cells << channel.comment;
		appendText(cells.join(QStringLiteral("  ")),
				   left + 10, rowMiddle + 3, false);

		const bool outputSide =
				channel.direction != PlcDisplayDirection::Input;
		QDomElement terminal = document.createElement(QStringLiteral("terminal"));
		terminal.setAttribute(QStringLiteral("uuid"),
				QUuid::createUuidV5(uuid, QByteArrayLiteral("terminal/")
						+ QByteArray::number(i)).toString());
		terminal.setAttribute(QStringLiteral("name"),
				channel.address.isEmpty()
				? QString::number(channel.number) : channel.address);
		terminal.setAttribute(QStringLiteral("x"),
				outputSide ? halfWidth : left);
		terminal.setAttribute(QStringLiteral("y"), rowMiddle);
		terminal.setAttribute(QStringLiteral("orientation"),
				outputSide ? QStringLiteral("e") : QStringLiteral("w"));
		terminal.setAttribute(QStringLiteral("type"), QStringLiteral("Generic"));
		terminal.setAttribute(QStringLiteral("direction"),
				directionValue(channel.direction));
		terminal.setAttribute(QStringLiteral("signal"),
				signalValue(channel.signalKind));
		description.appendChild(terminal);
	}

	return document;
}

/**
	@brief PlcDisplayRenderer::exportElmt
	Write the generated module-card definition as a regular .elmt file.
	The export is atomic: an existing destination is replaced only after
	the complete file was written.
	@param module card data
	@param filePath destination file
	@param definitionUuid UUID of the definition, generated when null
	@param errorMessage receives a description when writing fails
	@return the written definition element, or a null element on failure
*/
QDomElement PlcDisplayRenderer::exportElmt(
		const PlcDisplayModule &module,
		const QString &filePath,
		const QUuid &definitionUuid,
		QString *errorMessage)
{
	const QDomDocument definition = moduleCardDefinition(module, definitionUuid);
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

/**
	@brief PlcDisplayRenderer::createBoundModuleCard
	Register a generated definition in the project's embedded collection
	and instantiate a PlcBoundElement from it.
	@param project project that owns the generated definition
	@param module card data
	@param bindingUuid identity of the placement/binding
	@param state receives the Element construction state
	@return the new item, or nullptr on failure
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
