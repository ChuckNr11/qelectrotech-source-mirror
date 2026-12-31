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
#include "qetapptest.h"
#include "ElementsCollection/elementslocation.h"
#include "ElementsCollection/xmlelementcollection.h"
#include "diagram.h"
#include "diagramview.h"
#include "factory/elementfactory.h"
#include "factory/elementpicturefactory.h"
#include "plcmanager/PlcBoundElement.h"
#include "plcmanager/PlcCrossRefItem.h"
#include "plcmanager/PlcEditService.h"
#include "plcmanager/PlcDisplayRenderer.h"
#include "plcmanager/PlcDisplayTemplate.h"
#include "plcmanager/ui/PlcDisplayTemplateDialog.h"
#include "plcmanager/ui/PlcDisplayTemplateLibraryDialog.h"
#include "plcmanager/ui/PlcDistributeDialog.h"
#include "plcmanager/ui/PlcPlacementDialog.h"
#include "qetgraphicsitem/conductor.h"
#include "qetgraphicsitem/element.h"
#include "qetgraphicsitem/terminal.h"
#include "qetproject.h"
#include "qetresult.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDir>
#include <QDomDocument>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QDoubleSpinBox>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QSpinBox>
#include <QTableWidget>
#include <QTextStream>
#include <QTreeWidget>
#include <QPicture>
#include <QTemporaryDir>
#include <QUuid>
#include <QtTest>

#include <utility>

namespace {

PlcDisplayChannel channel(
		int number,
		PlcDisplayDirection direction,
		PlcDisplaySignalKind signal,
		const QString &address,
		const QString &tag)
{
	PlcDisplayChannel channel;
	channel.number = number;
	channel.direction = direction;
	channel.signalKind = signal;
	channel.dataType = signal == PlcDisplaySignalKind::Analog
			? QStringLiteral("int") : QStringLiteral("bool");
	channel.address = address;
	channel.tag = tag;
	channel.functionText = tag;
	return channel;
}

PlcDisplayModule module()
{
	PlcDisplayModule module;
	module.title = QStringLiteral("DI 16x24VDC");
	module.type = QStringLiteral("SM 521");
	module.manufacturer = QStringLiteral("Siemens");
	module.orderNumber = QStringLiteral("6ES7 521-1BH00-0AB0");
	module.position = QStringLiteral("1");
	module.channels = {
		channel(0, PlcDisplayDirection::Input, PlcDisplaySignalKind::Digital,
				QStringLiteral("%I0.0"), QStringLiteral("Start_PB")),
		channel(1, PlcDisplayDirection::Input, PlcDisplaySignalKind::Digital,
				QStringLiteral("%I0.1"), QStringLiteral("Stop_PB")),
		channel(2, PlcDisplayDirection::Output, PlcDisplaySignalKind::Digital,
				QStringLiteral("%Q0.0"), QStringLiteral("Valve_Fill")),
		channel(3, PlcDisplayDirection::Bidirectional, PlcDisplaySignalKind::Analog,
				QStringLiteral("%IW64"), QStringLiteral("Tank_1_Level"))
	};
	return module;
}

int countElements(const QDomElement &parent, const QString &tagName)
{
	int count = parent.tagName() == tagName ? 1 : 0;
	for (QDomElement child = parent.firstChildElement() ; !child.isNull() ;
		 child = child.nextSiblingElement()) {
		count += countElements(child, tagName);
	}
	return count;
}

}

/**
	@brief The tst_plcdisplay class
	P0 architecture spike of the PLC Navigator: generated module-card
	definitions, an Element built from one with real terminals, wiring on
	those terminals, .elmt export and the realistic fixture project.
*/
class tst_plcdisplay : public QObject
{
	Q_OBJECT

private slots:
	void definitionHasRealTerminals()
	{
		const QUuid definitionUuid = QUuid::createUuid();
		const PlcDisplayModule card = module();
		const QDomDocument document =
				PlcDisplayRenderer::moduleCardDefinition(card, definitionUuid);

		const QDomElement definition = document.documentElement();
		QCOMPARE(definition.tagName(), QStringLiteral("definition"));
		QCOMPARE(definition.attribute(QStringLiteral("width")).toInt(), 300);
		QCOMPARE(definition.attribute(QStringLiteral("height")).toInt(), 160);
		QCOMPARE(definition.firstChildElement(QStringLiteral("uuid"))
						 .attribute(QStringLiteral("uuid")),
				 definitionUuid.toString());

		const QDomElement description =
				definition.firstChildElement(QStringLiteral("description"));
		const QList<QDomElement> terminals = [&description]() {
			QList<QDomElement> list;
			for (QDomElement terminal =
						 description.firstChildElement(QStringLiteral("terminal")) ;
				 !terminal.isNull() ;
				 terminal = terminal.nextSiblingElement(QStringLiteral("terminal"))) {
				list << terminal;
			}
			return list;
		}();
		QCOMPARE(terminals.size(), 4);
		QCOMPARE(terminals.at(0).attribute(QStringLiteral("name")),
				 QStringLiteral("%I0.0"));
		QCOMPARE(terminals.at(0).attribute(QStringLiteral("orientation")),
				 QStringLiteral("w"));
		QCOMPARE(terminals.at(0).attribute(QStringLiteral("direction")),
				 QStringLiteral("input"));
		QCOMPARE(terminals.at(2).attribute(QStringLiteral("name")),
				 QStringLiteral("%Q0.0"));
		QCOMPARE(terminals.at(2).attribute(QStringLiteral("orientation")),
				 QStringLiteral("e"));
		QCOMPARE(terminals.at(3).attribute(QStringLiteral("signal")),
				 QStringLiteral("analog"));
		QCOMPARE(terminals.at(3).attribute(QStringLiteral("orientation")),
				 QStringLiteral("e"));

		QSet<QString> uuids;
		for (const QDomElement &terminal : terminals) {
			QVERIFY(!QUuid(terminal.attribute(QStringLiteral("uuid"))).isNull());
			uuids.insert(terminal.attribute(QStringLiteral("uuid")));
		}
		QCOMPARE(uuids.size(), terminals.size());

		// The same model and definition identity always give the same XML
		const QDomDocument again =
				PlcDisplayRenderer::moduleCardDefinition(card, definitionUuid);
		QCOMPARE(again.toString(), document.toString());
	}

	void exportedDefinitionLoadsAsAnElement()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("module_card.elmt"));
		const QUuid definitionUuid = QUuid::createUuid();
		QString error;
		const QDomElement exported =
				PlcDisplayRenderer::exportElmt(
					module(), path, definitionUuid, &error);
		QVERIFY2(!exported.isNull(), qPrintable(error));
		QVERIFY(error.isEmpty());
		QCOMPARE(exported.tagName(), QStringLiteral("definition"));

		QFile file(path);
		QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
		QDomDocument reloaded;
		QVERIFY(reloaded.setContent(&file));
		QCOMPARE(reloaded.documentElement().tagName(), QStringLiteral("definition"));

		QETProject project;
		XmlElementCollection *collection = project.embeddedElementCollection();
		QVERIFY(collection->addElementDefinition(
					QStringLiteral("import"), QStringLiteral("module_card.elmt"),
					reloaded.documentElement()));
		const ElementsLocation location(
					QStringLiteral("embed://import/module_card.elmt"), &project);
		QVERIFY(location.isElement());
		QVERIFY(location.exist());
		QCOMPARE(location.xml().tagName(), QStringLiteral("definition"));

		int state = 1;
		Element *element = ElementFactory::Instance()->createElement(
					location, nullptr, &state);
		QVERIFY2(element, qPrintable(error));
		QCOMPARE(state, 0);
		QCOMPARE(element->terminals().size(), 4);
		delete element;
	}

	void boundItemHasRealTerminalsAndCanBeWired()
	{
		QETProject project;
		Diagram *folio = project.addNewDiagram();
		QVERIFY(folio);

		const QUuid bindingUuid = QUuid::createUuid();
		int state = 1;
		PlcBoundElement *first = PlcDisplayRenderer::createBoundModuleCard(
					&project, module(), bindingUuid, &state);
		QVERIFY2(first, "bound module card could not be created");
		QCOMPARE(state, 0);
		QCOMPARE(first->bindingUuid(), bindingUuid);
		QCOMPARE(first->size(), QSize(300, 160));
		QCOMPARE(first->terminals().size(), 4);

		const ElementsLocation definition = first->location();
		QVERIFY(definition.isElement());
		QVERIFY(definition.exist());
		QCOMPARE(definition.xml().tagName(), QStringLiteral("definition"));

		const QStringList names = {
			QStringLiteral("%I0.0"), QStringLiteral("%I0.1"),
			QStringLiteral("%Q0.0"), QStringLiteral("%IW64")
		};
		const Qet::Orientation orientations[] = {
			Qet::West, Qet::West, Qet::East, Qet::East
		};
		const QList<Terminal *> terminals = first->terminals();
		QSet<QUuid> terminalUuids;
		for (int i = 0 ; i < terminals.size() ; ++i) {
			Terminal *terminal = terminals.at(i);
			QCOMPARE(terminal->parentElement(), first);
			QCOMPARE(terminal->name(), names.at(i));
			QCOMPARE(terminal->orientation(), orientations[i]);
			QVERIFY(!terminal->uuid().isNull());
			terminalUuids.insert(terminal->uuid());
		}
		QCOMPARE(terminalUuids.size(), terminals.size());

		folio->addItem(first);
		first->setPos(200, 200);
		QCOMPARE(first->terminals().size(), 4);
		for (Terminal *terminal : first->terminals())
			QCOMPARE(terminal->scene(), folio);

		// Painting the bound item uses the same generated definition
		const QRectF bounds = first->boundingRect();
		QImage image(bounds.size().toSize(), QImage::Format_ARGB32_Premultiplied);
		image.fill(Qt::white);
		{
			QPainter painter(&image);
			painter.translate(-bounds.topLeft());
			first->paint(&painter, nullptr, nullptr);
		}
		int drawn = 0;
		for (int y = 0 ; y < image.height() ; ++y)
			for (int x = 0 ; x < image.width() ; ++x)
				if (image.pixel(x, y) != qRgb(255, 255, 255))
					++drawn;
		QVERIFY2(drawn > 100, "the bound module card paints nothing");

		// A second bound card, and an ordinary conductor between them
		PlcDisplayModule otherModule = module();
		otherModule.title = QStringLiteral("DQ 16x24VDC");
		PlcBoundElement *second = PlcDisplayRenderer::createBoundModuleCard(
					&project, otherModule, QUuid::createUuid(), &state);
		QVERIFY(second);
		QCOMPARE(state, 0);
		folio->addItem(second);
		second->setPos(700, 200);

		Terminal *output = first->terminals().at(2);
		Terminal *input = second->terminals().at(0);
		auto *wire = new Conductor(output, input);
		QVERIFY(wire->isValid());
		folio->addItem(wire);
		QVERIFY(output->conductors().contains(wire));
		QVERIFY(input->conductors().contains(wire));
	}

	void builtInDisplayTemplatesAndXml()
	{
		const QStringList kinds = PlcDisplayTemplate::kinds();
		QCOMPARE(kinds, QStringList({QStringLiteral("table"),
									 QStringLiteral("module_card"),
									 QStringLiteral("rack_overview"),
									 QStringLiteral("channel_exploded"),
									 QStringLiteral("summary")}));
		QSet<QUuid> uuids;
		for (const QString &kind : kinds) {
			const PlcDisplayTemplate item = PlcDisplayTemplate::builtInTemplate(kind);
			QVERIFY(!item.isNull());
			QCOMPARE(item.kind, kind);
			QCOMPARE(item.version, 1);
			QVERIFY(!item.id.isEmpty());
			QVERIFY(!item.name.isEmpty());
			QVERIFY(!item.bindings.isEmpty());
			QVERIFY(!uuids.contains(item.uuid));
			uuids.insert(item.uuid);
		}
		QCOMPARE(PlcDisplayTemplate::builtInTemplates().size(), 5);
		QVERIFY(PlcDisplayTemplate::builtInTemplate(QStringLiteral("unknown")).isNull());

		PlcDisplayTemplate custom =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("module_card"));
		custom.id = QStringLiteral("custom_card");
		custom.comment = QStringLiteral("Custom template");
		custom.parameters.insert(QStringLiteral("width"), QStringLiteral("320"));
		custom.bindings[0].format = QStringLiteral("upper");
		custom.unknown_attributes.insert(QStringLiteral("vendor"), QStringLiteral("ACME"));
		custom.unknown_children.append(QStringLiteral("<plc_vendor_template/>"));
		QDomDocument document;
		const QDomElement xml = custom.toXml(document);
		QVERIFY(!xml.isNull());
		document.appendChild(xml);
		QString error;
		const PlcDisplayTemplate reread =
				PlcDisplayTemplate::fromXml(xml, &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QCOMPARE(reread, custom);
		QCOMPARE(reread.unknown_attributes.value(QStringLiteral("vendor")),
				 QStringLiteral("ACME"));
		QVERIFY(!reread.unknown_children.isEmpty());

		const PlcDisplayTemplate copy = custom.copied();
		QVERIFY(copy.uuid != custom.uuid);
		QVERIFY(copy.id != custom.id);
		QVERIFY(copy.name != custom.name);
		QVERIFY(copy.bindings == custom.bindings);
		QVERIFY(PlcDisplayTemplate().toXml(document).isNull());
		QVERIFY(PlcDisplayTemplate::fromXml(QDomElement()).isNull());
	}

	void displayTemplateLibraryPersistence()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString library_dir = dir.filePath(QStringLiteral("plcdisplays"));
		PlcDisplayTemplateLibrary library(library_dir);
		QVERIFY(PlcDisplayTemplateLibrary::defaultDirectory().endsWith(
					QStringLiteral("/plcdisplays")));
		QStringList errors;
		QVERIFY(library.reload(&errors));
		QVERIFY(errors.isEmpty());
		QVERIFY(library.templates().isEmpty());
		QCOMPARE(library.allTemplates().size(), 5);
		QVERIFY(library.pathOf(QUuid::createUuid()).isEmpty());

		PlcDisplayTemplate custom =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("module_card"));
		custom = custom.copied(QStringLiteral("my_card"));
		custom.name = QStringLiteral("My card");
		custom.parameters.insert(QStringLiteral("width"), QStringLiteral("310"));
		const QUuid built_in_uuid =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("table")).uuid;
		QString error;
		QVERIFY(!library.saveTemplate(
					PlcDisplayTemplate::builtInTemplate(QStringLiteral("table")), &error));
		QVERIFY(!error.isEmpty());

		error.clear();
		QVERIFY2(library.saveTemplate(custom, &error), qPrintable(error));
		QVERIFY(QFileInfo::exists(library.pathOf(custom.uuid)));
		QVERIFY(library.pathOf(custom.uuid).endsWith(QStringLiteral(".qetplcdisp")));
		QVERIFY(library.reload(&errors));
		QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QStringLiteral("; "))));
		QCOMPARE(library.templates().size(), 1);
		QCOMPARE(library.templates().first(), custom);
		QCOMPARE(library.allTemplates().size(), 6);
		QCOMPARE(library.find(custom.uuid), custom);
		QCOMPARE(library.templateForKind(QStringLiteral("module_card")), custom);
		QCOMPARE(library.find(built_in_uuid).kind, QStringLiteral("table"));

		const QString exported = dir.filePath(QStringLiteral("exported.qetplcdisp"));
		QVERIFY2(library.exportTemplate(custom.uuid, exported, &error),
				 qPrintable(error));
		QCOMPARE(PlcDisplayTemplate::readFromFile(exported, &error), custom);
		QVERIFY(!library.exportTemplate(QUuid::createUuid(), exported, &error));

		PlcDisplayTemplateLibrary other(dir.filePath(QStringLiteral("other")));
		error.clear();
		QVERIFY2(other.importTemplate(exported, &error), qPrintable(error));
		QCOMPARE(other.templates().size(), 1);
		QVERIFY(other.reload(&errors));
		QVERIFY(errors.isEmpty());
		QCOMPARE(other.templates().first(), custom);
		QVERIFY(!other.importTemplate(exported, &error));

		const QString bad_path = dir.filePath(QStringLiteral("bad.qetplcdisp"));
		QFile bad(bad_path);
		QVERIFY(bad.open(QIODevice::WriteOnly));
		bad.write("<not-a-template/>");
		bad.close();
		error.clear();
		QVERIFY(!other.importTemplate(bad_path, &error));
		QVERIFY(!error.isEmpty());

		QFile broken(QDir(library_dir).filePath(QStringLiteral("broken.qetplcdisp")));
		QVERIFY(broken.open(QIODevice::WriteOnly));
		broken.write("not xml");
		broken.close();
		errors.clear();
		QVERIFY(library.reload(&errors));
		QCOMPARE(library.templates().size(), 1);
		QCOMPARE(errors.size(), 1);
		QVERIFY(errors.first().contains(QStringLiteral("broken.qetplcdisp")));

		const QString custom_path = library.pathOf(custom.uuid);
		error.clear();
		QVERIFY(!library.removeTemplate(built_in_uuid, &error));
		QVERIFY(!library.removeTemplate(QUuid::createUuid(), &error));
		error.clear();
		QVERIFY2(library.removeTemplate(custom.uuid, &error), qPrintable(error));
		QVERIFY(!QFileInfo::exists(custom_path));
		QVERIFY(library.templates().isEmpty());
		QVERIFY(!library.removeTemplate(custom.uuid, &error));
	}

	void modelDisplayDataUsesPhysicalTerminals()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcStation &station = project.plcManager().stations.first();
		const PlcDevice &device = station.devices.first();
		const PlcModule &module = device.modules.first();
		const PlcDisplayModule display =
				PlcDisplayRenderer::fromModel(station, device, module);
		QCOMPARE(display.module_uuid, module.uuid);
		QCOMPARE(display.title, QStringLiteral("DI 16x24VDC"));
		QCOMPARE(display.stationName, QStringLiteral("Station_1"));
		QCOMPARE(display.stationPlant, QString());
		QCOMPARE(display.deviceName, QStringLiteral("-K1"));
		QCOMPARE(display.deviceLabel, QStringLiteral("-K1"));
		QCOMPARE(display.channels.size(), 6);
		QCOMPARE(display.terminals.size(), 20);
		QCOMPARE(display.channels.first().terminal_uuid,
				 module.channels.first().terminal_uuid);
		QVERIFY(!display.channels.first().terminal_uuid.isNull());

		const PlcDisplayTemplate card_template =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("module_card"));
		const QUuid definition_uuid = QUuid::createUuid();
		QDomDocument document = PlcDisplayRenderer::definition(
					card_template, display, definition_uuid);
		QDomElement definition = document.documentElement();
		QCOMPARE(definition.tagName(), QStringLiteral("definition"));
		QCOMPARE(countElements(definition, QStringLiteral("terminal")), 20);
		auto find_terminal = [&definition](const QString &name) {
			QDomElement description =
					definition.firstChildElement(QStringLiteral("description"));
			for (QDomElement terminal =
					 description.firstChildElement(QStringLiteral("terminal"));
				 !terminal.isNull();
				 terminal = terminal.nextSiblingElement(QStringLiteral("terminal")))
				if (terminal.attribute(QStringLiteral("name")) == name)
					return terminal;
			return QDomElement();
		};
		const QDomElement pin1 = find_terminal(QStringLiteral("1"));
		QVERIFY(!pin1.isNull());
		QCOMPARE(pin1.attribute(QStringLiteral("orientation")), QStringLiteral("w"));
		QVERIFY(!QUuid(pin1.attribute(QStringLiteral("uuid"))).isNull());
		QVERIFY(!find_terminal(QStringLiteral("9")).isNull());
		const QDomElement pin19 = find_terminal(QStringLiteral("19"));
		QVERIFY(!pin19.isNull());
		QCOMPARE(pin19.attribute(QStringLiteral("direction")),
				 QStringLiteral("bidirectional"));
		QStringList texts;
		QDomElement description =
				definition.firstChildElement(QStringLiteral("description"));
		for (QDomElement text = description.firstChildElement(QStringLiteral("text"));
			 !text.isNull(); text = text.nextSiblingElement(QStringLiteral("text")))
			texts << text.attribute(QStringLiteral("text"));
		QVERIFY(texts.join(QLatin1Char('\n')).contains(QStringLiteral("1 (DI)")));
		QVERIFY(texts.join(QLatin1Char('\n')).contains(QStringLiteral("19 (L+)")));
		QVERIFY(texts.join(QLatin1Char('\n')).contains(QStringLiteral("%I0.0")));

		PlcDisplayModule reordered = display;
		std::swap(reordered.terminals[0], reordered.terminals[1]);
		const QDomDocument reordered_document = PlcDisplayRenderer::definition(
					card_template, reordered, definition_uuid);
		const QDomElement reordered_definition = reordered_document.documentElement();
		QDomElement reordered_description =
				reordered_definition.firstChildElement(QStringLiteral("description"));
		QString reordered_pin1_uuid;
		for (QDomElement terminal =
			 reordered_description.firstChildElement(QStringLiteral("terminal"));
			 !terminal.isNull();
			 terminal = terminal.nextSiblingElement(QStringLiteral("terminal")))
			if (terminal.attribute(QStringLiteral("name")) == QLatin1String("1"))
				reordered_pin1_uuid = terminal.attribute(QStringLiteral("uuid"));
		QCOMPARE(reordered_pin1_uuid, pin1.attribute(QStringLiteral("uuid")));

		PlcDisplayTemplate without_unused = card_template;
		without_unused.parameters.insert(QStringLiteral("show_unused"), QStringLiteral("false"));
		const QDomDocument filtered = PlcDisplayRenderer::definition(
					without_unused, display, definition_uuid);
		QCOMPARE(countElements(filtered.documentElement(), QStringLiteral("terminal")), 18);

		PlcDisplayTemplate upper = card_template;
		upper.bindings.clear();
		PlcDisplayTemplateBinding title;
		title.target = QStringLiteral("title");
		title.source = QStringLiteral("%{module.name}");
		title.format = QStringLiteral("upper");
		upper.bindings = {title};
		const QDomDocument upper_doc = PlcDisplayRenderer::definition(
					upper, display, definition_uuid);
		const QDomElement first_text = upper_doc.documentElement()
				.firstChildElement(QStringLiteral("description"))
				.firstChildElement(QStringLiteral("text"));
		QCOMPARE(first_text.attribute(QStringLiteral("text")),
				 QStringLiteral("DI 16X24VDC"));
	}

	void rendererBuildsAllDisplayKinds()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcStation &station = project.plcManager().stations.first();
		const PlcDevice &device = station.devices.first();
		const PlcDisplayModule display =
				PlcDisplayRenderer::fromModel(station, device, device.modules.first());
		const PlcDisplayRack rack = PlcDisplayRenderer::rackFromModel(station, device);
		QCOMPARE(rack.modules.size(), 3);
		QCOMPARE(rack.deviceTerminals.size(), 7);
		const QUuid uuid = QUuid::createUuid();
		for (const QString &kind : PlcDisplayTemplate::kinds()) {
			const PlcDisplayTemplate item = PlcDisplayTemplate::builtInTemplate(kind);
			QDomDocument document;
			if (kind == QLatin1String("rack_overview"))
				document = PlcDisplayRenderer::rackOverviewDefinition(item, rack, uuid);
			else if (kind == QLatin1String("summary"))
				document = PlcDisplayRenderer::summaryDefinition(item, rack, uuid);
			else
				document = PlcDisplayRenderer::definition(item, display, uuid);
			QVERIFY2(!document.documentElement().isNull(), qPrintable(kind));
			QCOMPARE(document.documentElement().tagName(), QStringLiteral("definition"));
			QVERIFY(document.documentElement().attribute(QStringLiteral("width")).toInt() > 0);
			QVERIFY(document.documentElement().attribute(QStringLiteral("height")).toInt() > 0);
			QCOMPARE(document.documentElement()
					 .firstChildElement(QStringLiteral("kindInformations"))
					 .firstChildElement(QStringLiteral("kindInformation"))
					 .text(),
					 kind);
		}

		const PlcDisplayTemplate table =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("table"));
		QCOMPARE(countElements(
					PlcDisplayRenderer::definition(table, display, uuid)
						.documentElement(), QStringLiteral("terminal")), 0);
		const PlcDisplayTemplate exploded =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("channel_exploded"));
		QCOMPARE(countElements(
					PlcDisplayRenderer::definition(exploded, display, uuid)
						.documentElement(), QStringLiteral("terminal")), 1);
		const PlcDisplayTemplate summary =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("summary"));
		const QDomDocument summary_document =
				PlcDisplayRenderer::summaryDefinition(summary, rack, uuid);
		QStringList summary_texts;
		QDomElement summary_description = summary_document.documentElement()
				.firstChildElement(QStringLiteral("description"));
		for (QDomElement text =
			 summary_description.firstChildElement(QStringLiteral("text"));
			 !text.isNull(); text = text.nextSiblingElement(QStringLiteral("text")))
			summary_texts << text.attribute(QStringLiteral("text"));
		QVERIFY(summary_texts.contains(QStringLiteral("Stations: 1")));
		QVERIFY(summary_texts.contains(QStringLiteral("Modules: 3")));
		QVERIFY(summary_texts.contains(QStringLiteral("Channels: 16")));
		QVERIFY(summary_texts.contains(QStringLiteral("Terminals: 27")));
	}

	void templateDialogEditsAndPreviews()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcStation &station = project.plcManager().stations.first();
		const PlcDevice &device = station.devices.first();
		const PlcDisplayModule display =
				PlcDisplayRenderer::fromModel(station, device, device.modules.first());
		const PlcDisplayRack rack = PlcDisplayRenderer::rackFromModel(station, device);
		const PlcDisplayTemplate card =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("module_card"));
		PlcDisplayTemplateDialog dialog(card, display, rack);
		QVERIFY(dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_display_template_name")));
		auto *id_edit = dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_display_template_id"));
		auto *name_edit = dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_display_template_name"));
		auto *kind_combo = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_display_template_kind"));
		auto *width = dialog.findChild<QSpinBox *>(
					QStringLiteral("plc_display_param_width"));
		auto *unused = dialog.findChild<QCheckBox *>(
					QStringLiteral("plc_display_param_show_unused"));
		auto *bindings = dialog.findChild<QTableWidget *>(
					QStringLiteral("plc_display_bindings"));
		auto *add = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_display_binding_add"));
		auto *remove = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_display_binding_remove"));
		auto *down = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_display_binding_down"));
		auto *preview = dialog.findChild<QLabel *>(
					QStringLiteral("plc_display_preview"));
		QVERIFY(id_edit && name_edit && kind_combo && width && unused
				&& bindings && add && remove && down && preview);
		QCOMPARE(id_edit->text(), card.id);
		QCOMPARE(name_edit->text(), card.name);
		QCOMPARE(bindings->rowCount(), card.bindings.size());
		QVERIFY(!preview->pixmap().isNull());
		const QSize initial_preview = preview->pixmap().size();

		name_edit->setText(QStringLiteral("Edited card"));
		width->setValue(360);
		unused->setChecked(false);
		bindings->item(0, 1)->setText(QStringLiteral("%{module.name}!"));
		bindings->setCurrentCell(0, 0);
		down->click();
		add->click();
		QCOMPARE(bindings->rowCount(), card.bindings.size() + 1);
		bindings->item(bindings->rowCount() - 1, 0)->setText(QStringLiteral("line"));
		bindings->item(bindings->rowCount() - 1, 1)->setText(QStringLiteral("Extra"));
		const PlcDisplayTemplate updated = dialog.displayTemplate();
		QCOMPARE(updated.name, QStringLiteral("Edited card"));
		QCOMPARE(updated.intParameter(QStringLiteral("width"), 0), 360);
		QCOMPARE(updated.boolParameter(QStringLiteral("show_unused"), true), false);
		QCOMPARE(updated.bindings.size(), card.bindings.size() + 1);
		QCOMPARE(updated.bindings.at(1).source, QStringLiteral("%{module.name}!"));
		QCOMPARE(updated.bindings.last().target, QStringLiteral("line"));
		QCOMPARE(updated.bindings.last().source, QStringLiteral("Extra"));
		QVERIFY(!preview->pixmap().isNull());
		QVERIFY(preview->pixmap().size() != initial_preview
				|| preview->pixmap().size().width() > 0);

		bindings->selectRow(bindings->rowCount() - 1);
		remove->click();
		QCOMPARE(bindings->rowCount(), card.bindings.size());

		const int summary_index = kind_combo->findData(QStringLiteral("summary"));
		QVERIFY(summary_index >= 0);
		kind_combo->setCurrentIndex(summary_index);
		QCOMPARE(dialog.displayTemplate().kind, QStringLiteral("summary"));
		QVERIFY(!preview->pixmap().isNull());

		const int card_index = kind_combo->findData(QStringLiteral("module_card"));
		kind_combo->setCurrentIndex(card_index);
		QVERIFY(!preview->pixmap().isNull());
	}

	void displayTemplateManagerListsAndDuplicates()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		PlcDisplayTemplateLibrary library(dir.filePath(QStringLiteral("plcdisplays")));
		QStringList errors;
		QVERIFY(library.reload(&errors));
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcStation &station = project.plcManager().stations.first();
		const PlcDevice &device = station.devices.first();
		const PlcDisplayModule display =
				PlcDisplayRenderer::fromModel(station, device, device.modules.first());
		const PlcDisplayRack rack = PlcDisplayRenderer::rackFromModel(station, device);
		PlcDisplayTemplateLibraryDialog dialog(&library, display, rack);
		auto *tree = dialog.findChild<QTreeWidget *>(
					QStringLiteral("plc_display_templates"));
		auto *duplicate = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_display_library_duplicate"));
		auto *edit = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_display_library_edit"));
		auto *remove = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_display_library_delete"));
		auto *import = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_display_library_import"));
		auto *export_button = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_display_library_export"));
		QVERIFY(tree && duplicate && edit && remove && import && export_button);
		QCOMPARE(tree->topLevelItemCount(), 5);
		const QUuid card_uuid =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("module_card")).uuid;
		QTreeWidgetItem *card_item = nullptr;
		for (int i = 0 ; i < tree->topLevelItemCount() ; ++i)
			if (tree->topLevelItem(i)->data(0, Qt::UserRole).toString()
					== card_uuid.toString())
				card_item = tree->topLevelItem(i);
		QVERIFY(card_item);
		tree->setCurrentItem(card_item);
		QVERIFY(duplicate->isEnabled());
		QVERIFY(edit->isEnabled());
		QVERIFY(!remove->isEnabled());
		QVERIFY(export_button->isEnabled());
		duplicate->click();
		QCOMPARE(library.templates().size(), 1);
		QCOMPARE(tree->topLevelItemCount(), 6);
		const PlcDisplayTemplate saved = library.templates().first();
		QVERIFY(saved.uuid != card_uuid);
		QCOMPARE(saved.kind, QStringLiteral("module_card"));
		QVERIFY(saved.id.contains(QStringLiteral("module_card_custom")));
		QVERIFY(saved.name.contains(QStringLiteral("custom")));
		QCOMPARE(dialog.selectedTemplateUuid(), saved.uuid);
		QVERIFY(remove->isEnabled());
		dialog.reject();
	}

	void placementDialogOffersCompatibleTemplates()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcStation &station = project.plcManager().stations.first();
		const PlcDevice &device = station.devices.first();
		const PlcModule &module = device.modules.first();
		const PlcChannel &channel = module.channels.first();

		PlcPlacementDialog module_dialog(&project, module.uuid);
		auto *module_templates = module_dialog.findChild<QComboBox *>(
					QStringLiteral("plc_placement_template"));
		auto *folios = module_dialog.findChild<QComboBox *>(
					QStringLiteral("plc_placement_folio"));
		auto *x_spin = module_dialog.findChild<QDoubleSpinBox *>(
					QStringLiteral("plc_placement_x"));
		auto *y_spin = module_dialog.findChild<QDoubleSpinBox *>(
					QStringLiteral("plc_placement_y"));
		QVERIFY(module_templates && folios && x_spin && y_spin);
		QCOMPARE(module_templates->count(), 2);
		QCOMPARE(module_dialog.displayTemplate().kind, QStringLiteral("module_card"));
		module_templates->setCurrentIndex(1);
		QCOMPARE(module_dialog.displayTemplate().kind, QStringLiteral("table"));
		QCOMPARE(folios->count(), project.folios().size());
		QCOMPARE(module_dialog.folio(), project.folios().first());
		folios->setCurrentIndex(1);
		QCOMPARE(module_dialog.folio(), project.folios().at(1));
		x_spin->setValue(222.0);
		y_spin->setValue(333.0);
		QCOMPARE(module_dialog.position(), QPointF(222.0, 333.0));
		QString error;
		QVERIFY2(module_dialog.validate(&error), qPrintable(error));

		PlcPlacementDialog channel_dialog(&project, channel.uuid);
		auto *channel_templates = channel_dialog.findChild<QComboBox *>(
					QStringLiteral("plc_placement_template"));
		QVERIFY(channel_templates);
		QCOMPARE(channel_templates->count(), 1);
		QCOMPARE(channel_dialog.displayTemplate().kind,
				 QStringLiteral("channel_exploded"));

		PlcPlacementDialog device_dialog(&project, device.uuid);
		auto *device_templates = device_dialog.findChild<QComboBox *>(
					QStringLiteral("plc_placement_template"));
		QVERIFY(device_templates);
		QCOMPARE(device_templates->count(), 2);
		const QString first_device_kind = device_dialog.displayTemplate().kind;
		QVERIFY(first_device_kind == QStringLiteral("rack_overview")
				|| first_device_kind == QStringLiteral("summary"));
		device_templates->setCurrentIndex(1);
		QVERIFY(device_dialog.displayTemplate().kind == QStringLiteral("rack_overview")
				|| device_dialog.displayTemplate().kind == QStringLiteral("summary"));
		QVERIFY(device_dialog.displayTemplate().kind != first_device_kind);

		PlcPlacementDialog station_dialog(&project, station.uuid);
		auto *station_templates = station_dialog.findChild<QComboBox *>(
					QStringLiteral("plc_placement_template"));
		QVERIFY(station_templates);
		QCOMPARE(station_templates->count(), 1);
		QCOMPARE(station_dialog.displayTemplate().kind,
				 QStringLiteral("summary"));

		PlcPlacementDialog invalid_dialog(&project, QUuid::createUuid());
		QVERIFY(!invalid_dialog.validate(&error));
	}

	void placementCreateUndoMoveRemoveAndReload()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		Diagram *folio = project.diagrams().first();
		QVERIFY(folio);
		project.buildFolioToShow(folio);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		const PlcDisplayTemplate display_template =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("module_card"));
		QString error;
		const QUuid placement_uuid = PlcEditService::placeDisplay(
					&project, module.uuid, display_template, folio,
					QPointF(120.0, 140.0), &error);
		QVERIFY2(!placement_uuid.isNull(), qPrintable(error));
		const PlcPlacement *placement =
				project.plcManager().placement(placement_uuid);
		QVERIFY(placement);
		QCOMPARE(placement->model_uuid, module.uuid);
		QCOMPARE(placement->template_uuid, display_template.uuid);
		QCOMPARE(placement->template_id, display_template.id);
		QCOMPARE(placement->role, QStringLiteral("module_card"));
		QCOMPARE(placement->folio_uuid, folio->uuid());
		QVERIFY(placement->x.has_value());
		QCOMPARE(placement->x.value(), 120.0);
		QVERIFY(placement->y.has_value());
		QCOMPARE(placement->y.value(), 140.0);
		QVERIFY(!placement->element_uuid.isNull());
		const QUuid element_uuid = placement->element_uuid;
		auto find_bound = [&folio, &element_uuid]() -> PlcBoundElement * {
			for (Element *element : folio->elements())
				if (element && element->uuid() == element_uuid)
					return dynamic_cast<PlcBoundElement *>(element);
			return nullptr;
		};
		PlcBoundElement *bound = find_bound();
		QVERIFY(bound);
		QVERIFY(bound->hasPlacementBinding());
		QCOMPARE(bound->placementUuid(), placement_uuid);
		QCOMPARE(bound->modelUuid(), module.uuid);
		QCOMPARE(bound->templateUuid(), display_template.uuid);
		QCOMPARE(bound->templateKind(), QStringLiteral("module_card"));
		QCOMPARE(bound->bindingUuid(), module.uuid);
		QCOMPARE(bound->terminals().size(), 20);
		QCOMPARE(bound->pos(), QPointF(120.0, 140.0));

		project.undoStack()->undo();
		QVERIFY(!project.plcManager().placement(placement_uuid));
		QVERIFY(!find_bound());
		project.undoStack()->redo();
		QVERIFY(project.plcManager().placement(placement_uuid));
		bound = find_bound();
		QVERIFY(bound);
		QCOMPARE(bound->placementUuid(), placement_uuid);
		QCOMPARE(bound->terminals().size(), 20);

		QVERIFY(PlcEditService::movePlacement(
					&project, placement_uuid, QPointF(300.0, 320.0)));
		QCOMPARE(project.plcManager().placement(placement_uuid)->x.value(), 300.0);
		QCOMPARE(bound->pos(), QPointF(300.0, 320.0));
		project.undoStack()->undo();
		QCOMPARE(project.plcManager().placement(placement_uuid)->x.value(), 120.0);
		QCOMPARE(bound->pos(), QPointF(120.0, 140.0));
		project.undoStack()->redo();
		QCOMPARE(project.plcManager().placement(placement_uuid)->x.value(), 300.0);
		QCOMPARE(bound->pos(), QPointF(300.0, 320.0));

		QVERIFY(PlcEditService::removePlacement(&project, placement_uuid));
		QVERIFY(!project.plcManager().placement(placement_uuid));
		QVERIFY(!find_bound());
		project.undoStack()->undo();
		QVERIFY(project.plcManager().placement(placement_uuid));
		bound = find_bound();
		QVERIFY(bound);
		QCOMPARE(bound->pos(), QPointF(300.0, 320.0));

		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("placement.qet"));
		project.setFilePath(path);
		const QETResult written = project.write();
		QVERIFY2(written.isOk(), qPrintable(written.errorMessage()));
		QETProject reopened(path);
		QCOMPARE(reopened.state(), QETProject::Ok);
		const PlcPlacement *saved_placement =
				reopened.plcManager().placement(placement_uuid);
		QVERIFY(saved_placement);
		QCOMPARE(saved_placement->template_uuid, display_template.uuid);
		QCOMPARE(saved_placement->model_uuid, module.uuid);
		QCOMPARE(saved_placement->role, QStringLiteral("module_card"));
		Diagram *saved_folio = reopened.diagramByUuid(folio->uuid());
		QVERIFY(saved_folio);
		reopened.buildFolioToShow(saved_folio);
		PlcBoundElement *saved_bound = nullptr;
		for (Element *element : saved_folio->elements())
			if (element && element->uuid() == element_uuid)
				saved_bound = dynamic_cast<PlcBoundElement *>(element);
		QVERIFY(saved_bound);
		QVERIFY(saved_bound->hasPlacementBinding());
		QCOMPARE(saved_bound->placementUuid(), placement_uuid);
		QCOMPARE(saved_bound->modelUuid(), module.uuid);
		QCOMPARE(saved_bound->templateUuid(), display_template.uuid);
		QCOMPARE(saved_bound->templateKind(), QStringLiteral("module_card"));
		QCOMPARE(saved_bound->bindingUuid(), module.uuid);
		QCOMPARE(saved_bound->terminals().size(), 20);
		QCOMPARE(saved_bound->pos(), QPointF(300.0, 320.0));
	}

	void placementSupportsAllTemplateKinds()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		Diagram *folio = project.diagrams().first();
		QVERIFY(folio);
		project.buildFolioToShow(folio);
		const PlcStation &station = project.plcManager().stations.first();
		const PlcDevice &device = station.devices.first();
		const PlcModule &module = device.modules.first();
		const PlcChannel &channel = module.channels.first();
		const int initial_index = project.undoStack()->index();
		const QList<QPair<QString, QUuid>> targets{
			{QStringLiteral("summary"), station.uuid},
			{QStringLiteral("rack_overview"), device.uuid},
			{QStringLiteral("module_card"), module.uuid},
			{QStringLiteral("table"), module.uuid},
			{QStringLiteral("channel_exploded"), channel.uuid}};
		for (const auto &target : targets) {
			const PlcDisplayTemplate display_template =
					PlcDisplayTemplate::builtInTemplate(target.first);
			QVERIFY(!display_template.isNull());
			QString error;
			const QUuid placement_uuid = PlcEditService::placeDisplay(
					&project, target.second, display_template, folio,
					QPointF(80.0, 80.0), &error);
			QVERIFY2(!placement_uuid.isNull(),
					 qPrintable(target.first + QStringLiteral(": ") + error));
			const PlcPlacement *placement =
					project.plcManager().placement(placement_uuid);
			QVERIFY(placement);
			QCOMPARE(placement->template_uuid, display_template.uuid);
			QCOMPARE(placement->role, target.first);
			PlcBoundElement *bound = nullptr;
			for (Element *element : folio->elements())
				if (element && element->uuid() == placement->element_uuid)
					bound = dynamic_cast<PlcBoundElement *>(element);
			QVERIFY(bound);
			QCOMPARE(bound->templateKind(), target.first);
			QCOMPARE(bound->templateUuid(), display_template.uuid);
			QCOMPARE(bound->modelUuid(), target.second);
			if (target.first == QLatin1String("channel_exploded"))
				QCOMPARE(bound->terminals().size(), 1);
			else if (target.first == QLatin1String("module_card"))
				QCOMPARE(bound->terminals().size(), 20);
			else
				QVERIFY(bound->terminals().isEmpty());
			project.undoStack()->undo();
			QVERIFY(!project.plcManager().placement(placement_uuid));
			QCOMPARE(project.undoStack()->index(), initial_index);
		}
	}

	void channelSequenceDistributesOnGridInOneUndoStep()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		Diagram *folio = project.diagrams().first();
		QVERIFY(folio);
		project.buildFolioToShow(folio);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		const PlcDisplayTemplate display_template =
				PlcDisplayTemplate::builtInTemplate(
					QStringLiteral("channel_exploded"));
		QVERIFY(!display_template.isNull());
		QList<QUuid> channel_uuids;
		for (int i = 0 ; i < 3 ; ++i)
			channel_uuids << module.channels.at(i).uuid;
		const int undo_before = project.undoStack()->index();
		QString error;
		const QList<QUuid> placement_uuids =
				PlcEditService::placeChannelSequence(
					&project, module.uuid, channel_uuids, display_template,
					folio, QPointF(100.0, 100.0), 2, QPointF(220.0, 110.0),
					&error);
		QVERIFY2(placement_uuids.size() == 3, qPrintable(error));
		QCOMPARE(project.undoStack()->index(), undo_before + 1);
		QCOMPARE(project.undoStack()->undoText(),
				 QStringLiteral("Distribute PLC displays"));
		QCOMPARE(project.plcManager().placements.size(), 3);
		const QPointF expected_positions[] = {
			QPointF(100.0, 100.0), QPointF(320.0, 100.0),
			QPointF(100.0, 210.0)};
		QList<QUuid> element_uuids;
		for (int i = 0 ; i < placement_uuids.size() ; ++i) {
			const PlcPlacement *placement =
					project.plcManager().placement(placement_uuids.at(i));
			QVERIFY(placement);
			QCOMPARE(placement->model_uuid, channel_uuids.at(i));
			QCOMPARE(placement->template_uuid, display_template.uuid);
			QCOMPARE(placement->role, QStringLiteral("channel_exploded"));
			QCOMPARE(placement->folio_uuid, folio->uuid());
			QCOMPARE(placement->x.value(), expected_positions[i].x());
			QCOMPARE(placement->y.value(), expected_positions[i].y());
			element_uuids << placement->element_uuid;
			PlcBoundElement *bound = nullptr;
			for (Element *element : folio->elements())
				if (element && element->uuid() == placement->element_uuid)
					bound = dynamic_cast<PlcBoundElement *>(element);
			QVERIFY(bound);
			QCOMPARE(bound->terminals().size(), 1);
			QCOMPARE(bound->pos(), expected_positions[i]);
		}
		project.undoStack()->undo();
		QVERIFY(project.plcManager().placements.isEmpty());
		for (const QUuid &element_uuid : element_uuids) {
			for (Element *element : folio->elements())
				QVERIFY(!element || element->uuid() != element_uuid);
		}
		project.undoStack()->redo();
		QCOMPARE(project.plcManager().placements.size(), 3);
		for (const QUuid &element_uuid : element_uuids) {
			bool found = false;
			for (Element *element : folio->elements())
				if (element && element->uuid() == element_uuid)
					found = true;
			QVERIFY(found);
		}
	}

	void distributeDialogOffersChannelsAndGrid()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		PlcDistributeDialog dialog(&project, module.uuid);
		auto *channels = dialog.findChild<QListWidget *>(
					QStringLiteral("plc_distribute_channels"));
		auto *template_combo = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_distribute_template"));
		auto *folio_combo = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_distribute_folio"));
		auto *columns = dialog.findChild<QSpinBox *>(
					QStringLiteral("plc_distribute_columns"));
		auto *dx = dialog.findChild<QDoubleSpinBox *>(
					QStringLiteral("plc_distribute_dx"));
		auto *dy = dialog.findChild<QDoubleSpinBox *>(
					QStringLiteral("plc_distribute_dy"));
		QVERIFY(channels && template_combo && folio_combo
				&& columns && dx && dy);
		QCOMPARE(channels->count(), module.channels.size());
		QCOMPARE(dialog.selectedChannelUuids().size(), module.channels.size());
		QVERIFY(template_combo->count() >= 1);
		QCOMPARE(dialog.displayTemplate().kind,
				 QStringLiteral("channel_exploded"));
		QCOMPARE(folio_combo->count(), project.folios().size());
		QCOMPARE(dialog.folio(), project.folios().first());
		columns->setValue(2);
		dx->setValue(200.0);
		dy->setValue(90.0);
		QCOMPARE(dialog.columns(), 2);
		QCOMPARE(dialog.spacing(), QPointF(200.0, 90.0));
		QString error;
		QVERIFY2(dialog.validate(&error), qPrintable(error));

		channels->item(0)->setCheckState(Qt::Unchecked);
		QCOMPARE(dialog.selectedChannelUuids().size(),
				 module.channels.size() - 1);
		for (int i = 0 ; i < channels->count() ; ++i)
			channels->item(i)->setCheckState(Qt::Unchecked);
		QVERIFY(dialog.selectedChannelUuids().isEmpty());
		QVERIFY(!dialog.validate(&error));

		const QUuid preselected = module.channels.at(2).uuid;
		PlcDistributeDialog preselected_dialog(
					&project, module.uuid, {preselected});
		auto *preselected_channels = preselected_dialog.findChild<QListWidget *>(
					QStringLiteral("plc_distribute_channels"));
		QVERIFY(preselected_channels);
		QCOMPARE(preselected_dialog.selectedChannelUuids(),
				 QList<QUuid>({preselected}));
	}

	void exportModelElmtCoversAllKinds()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcManager &manager = project.plcManager();
		const PlcStation &station = manager.stations.first();
		const PlcDevice &device = station.devices.first();
		const PlcModule &module = device.modules.first();
		const PlcChannel &channel = module.channels.first();
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		struct Target {
			QUuid uuid;
			const char *kind;
		};
		const QList<Target> targets = {
			{station.uuid, "summary"},
			{device.uuid, "rack_overview"},
			{module.uuid, "module_card"},
			{module.uuid, "table"},
			{channel.uuid, "channel_exploded"}
		};
		for (int i = 0 ; i < targets.size() ; ++i) {
			const Target &target = targets.at(i);
			const PlcDisplayTemplate display_template =
					PlcDisplayTemplate::builtInTemplate(
						QString::fromLatin1(target.kind));
			QVERIFY(!display_template.isNull());
			const QString path = dir.filePath(
					QStringLiteral("%1_%2.elmt").arg(i)
					.arg(QString::fromLatin1(target.kind)));
			QString error;
			const QDomElement exported = PlcDisplayRenderer::exportModelElmt(
					manager, target.uuid, QString::fromLatin1(target.kind),
					display_template, path, QUuid(), &error);
			QVERIFY2(!exported.isNull(), qPrintable(error));
			QVERIFY(error.isEmpty());
			QFile file(path);
			QVERIFY(file.open(QIODevice::ReadOnly | QIODevice::Text));
			QDomDocument document;
			QVERIFY(document.setContent(&file));
			const QDomElement definition = document.documentElement();
			QCOMPARE(definition.tagName(), QStringLiteral("definition"));
			QCOMPARE(definition.firstChildElement(QStringLiteral("kindInformations"))
					 .firstChildElement(QStringLiteral("kindInformation"))
					 .text(), QString::fromLatin1(target.kind));
		}
		QString error;
		QVERIFY(PlcDisplayRenderer::exportModelElmt(
					manager, module.uuid, QStringLiteral("module_card"),
					PlcDisplayTemplate::builtInTemplate(
						QStringLiteral("module_card")),
					dir.filePath(QStringLiteral("unused.elmt")),
					QUuid(), &error).isNull() == false);
		QVERIFY(PlcDisplayRenderer::exportModelElmt(
					manager, station.uuid, QStringLiteral("module_card"),
					PlcDisplayTemplate::builtInTemplate(
						QStringLiteral("module_card")),
					dir.filePath(QStringLiteral("invalid.elmt")),
					QUuid(), &error).isNull());
		QVERIFY(!error.isEmpty());
	}

	void modelChangeRefreshesPlacedDisplayAndKeepsConductors()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		Diagram *folio = project.diagrams().first();
		QVERIFY(folio);
		project.buildFolioToShow(folio);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		const PlcChannel &channel = module.channels.first();
		const PlcDisplayTemplate display_template =
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("module_card"));
		QString error;
		const QUuid first_uuid = PlcEditService::placeDisplay(
					&project, module.uuid, display_template, folio,
					QPointF(100.0, 100.0), &error);
		QVERIFY2(!first_uuid.isNull(), qPrintable(error));
		const QUuid second_uuid = PlcEditService::placeDisplay(
					&project, module.uuid, display_template, folio,
					QPointF(600.0, 100.0), &error);
		QVERIFY2(!second_uuid.isNull(), qPrintable(error));
		auto bound_for = [&folio, &project](const QUuid &placement_uuid)
				-> PlcBoundElement * {
			const PlcPlacement *placement =
					project.plcManager().placement(placement_uuid);
			if (!placement)
				return nullptr;
			for (Element *element : folio->elements())
				if (element && element->uuid() == placement->element_uuid)
					return dynamic_cast<PlcBoundElement *>(element);
			return nullptr;
		};
		PlcBoundElement *first = bound_for(first_uuid);
		PlcBoundElement *second = bound_for(second_uuid);
		QVERIFY(first && second);
		QCOMPARE(first->terminals().size(), 20);
		Terminal *first_terminal = first->terminals().at(0);
		Terminal *second_terminal = second->terminals().at(0);
		auto *wire = new Conductor(first_terminal, second_terminal);
		QVERIFY(wire->isValid());
		folio->addItem(wire);
		QVERIFY(first_terminal->conductors().contains(wire));

		auto bytes_of = [](const QDomElement &definition) {
			QDomDocument document;
			document.appendChild(document.importNode(definition, true));
			return QString::fromUtf8(document.toByteArray(0));
		};
		const QString definition_uuid = first->location().xml()
				.firstChildElement(QStringLiteral("uuid"))
				.attribute(QStringLiteral("uuid"));
		QVERIFY(!definition_uuid.isEmpty());
		const QString new_tag = QStringLiteral("Start_PB_refreshed");
		QVERIFY(!bytes_of(first->location().xml()).contains(new_tag));

		PlcChannel edited = channel;
		edited.tag = new_tag;
		QVERIFY(PlcEditService::editChannel(&project, edited));
		QVERIFY(bytes_of(first->location().xml()).contains(new_tag));
		QVERIFY(bytes_of(second->location().xml()).contains(new_tag));
		QCOMPARE(first->location().xml()
				.firstChildElement(QStringLiteral("uuid"))
				.attribute(QStringLiteral("uuid")), definition_uuid);
		QCOMPARE(first->terminals().size(), 20);
		QCOMPARE(second->terminals().size(), 20);
		QCOMPARE(first->terminals().at(0), first_terminal);
		QCOMPARE(second->terminals().at(0), second_terminal);
		QVERIFY(first_terminal->conductors().contains(wire));
		QVERIFY(second_terminal->conductors().contains(wire));
		QVERIFY(wire->isValid());
		QVERIFY(folio->items().contains(wire));

		project.undoStack()->undo();
		QVERIFY(!bytes_of(first->location().xml()).contains(new_tag));
		QVERIFY(bytes_of(first->location().xml()).contains(channel.tag));
		QVERIFY(first_terminal->conductors().contains(wire));
		QVERIFY(wire->isValid());
	}

	void droppedModelObjectPlacesWithDefaultTemplate()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		Diagram *folio = project.diagrams().first();
		QVERIFY(folio);
		project.buildFolioToShow(folio);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		DiagramView view(folio);
		auto drop = [&view, &project](const QUuid &uuid,
								   const QPointF &point) {
			QMimeData mime;
			mime.setData(QString::fromLatin1(PlcEditService::ModelMimeType),
						 uuid.toString(QUuid::WithoutBraces).toLatin1());
			const QPoint pos = view.mapFromScene(point);
			QDragEnterEvent enter(pos, Qt::CopyAction, &mime,
								  Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(view.viewport(), &enter);
			QVERIFY(enter.isAccepted());
			QDropEvent drop_event(QPointF(pos), Qt::CopyAction, &mime,
								  Qt::LeftButton, Qt::NoModifier);
			QApplication::sendEvent(view.viewport(), &drop_event);
			QVERIFY(drop_event.isAccepted());
		};		const QPointF drop_point(150.0, 170.0);
		drop(module.uuid, drop_point);
		QCOMPARE(project.plcManager().placements.size(), 1);
		const PlcPlacement &placement = project.plcManager().placements.first();
		QCOMPARE(placement.model_uuid, module.uuid);
		QCOMPARE(placement.role, QStringLiteral("module_card"));
		QCOMPARE(placement.template_uuid,
				 PlcDisplayTemplate::builtInTemplate(
					QStringLiteral("module_card")).uuid);
		QCOMPARE(placement.folio_uuid, folio->uuid());
		const QPointF scene_point = view.mapToScene(view.mapFromScene(drop_point));
		QVERIFY(qAbs(placement.x.value() - scene_point.x()) < 1.0);
		QVERIFY(qAbs(placement.y.value() - scene_point.y()) < 1.0);
		QCOMPARE(project.undoStack()->undoText(),
				 QStringLiteral("Place PLC display"));
		project.undoStack()->undo();
		QVERIFY(project.plcManager().placements.isEmpty());
	}

	void placedDisplaysShowAndUpdateCrossReferences()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QList<Diagram *> folios = project.folios();
		QVERIFY(folios.size() >= 2);
		Diagram *overview_folio = folios.at(0);
		Diagram *channel_folio = folios.at(1);
		project.buildFolioToShow(overview_folio);
		project.buildFolioToShow(channel_folio);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		const PlcChannel &channel = module.channels.first();
		XRefProperties xrp = project.defaultXRefProperties(QStringLiteral("plc"));
		xrp.setDisplayHas(XRefProperties::Cross);
		xrp.setSnapTo(XRefProperties::Bottom);
		xrp.setMasterLabel(QStringLiteral("O:%F-%c"));
		xrp.setSlaveLabel(QStringLiteral("C:%F-%c"));
		project.setDefaultXRefProperties(QStringLiteral("plc"), xrp);

		QString error;
		const QUuid overview_placement = PlcEditService::placeDisplay(
					&project, module.uuid,
					PlcDisplayTemplate::builtInTemplate(
						QStringLiteral("module_card")),
					overview_folio, QPointF(120.0, 140.0), &error);
		QVERIFY2(!overview_placement.isNull(), qPrintable(error));
		const QUuid channel_placement = PlcEditService::placeDisplay(
					&project, channel.uuid,
					PlcDisplayTemplate::builtInTemplate(
						QStringLiteral("channel_exploded")),
					channel_folio, QPointF(240.0, 200.0), &error);
		QVERIFY2(!channel_placement.isNull(), qPrintable(error));
		auto bound_for = [&project](const QUuid &placement_uuid) {
			const PlcPlacement *placement =
					project.plcManager().placement(placement_uuid);
			if (!placement)
				return static_cast<PlcBoundElement *>(nullptr);
			Diagram *folio = project.diagramByUuid(placement->folio_uuid);
			if (!folio)
				return static_cast<PlcBoundElement *>(nullptr);
			for (Element *element : folio->elements())
				if (element && element->uuid() == placement->element_uuid)
					return dynamic_cast<PlcBoundElement *>(element);
			return static_cast<PlcBoundElement *>(nullptr);
		};
		PlcBoundElement *overview = bound_for(overview_placement);
		PlcBoundElement *channel_bound = bound_for(channel_placement);
		QVERIFY(overview && channel_bound);
		PlcCrossRefItem *overview_xref = overview->crossReferenceItem();
		PlcCrossRefItem *channel_xref = channel_bound->crossReferenceItem();
		QVERIFY(overview_xref && channel_xref);
		QCOMPARE(overview_xref->targetElements().size(), 1);
		QCOMPARE(overview_xref->targetElements().first(), channel_bound);
		QCOMPARE(channel_xref->targetElements().size(), 1);
		QCOMPARE(channel_xref->targetElements().first(), overview);
		QVERIFY(overview_xref->text().startsWith(QStringLiteral("O:")));
		QVERIFY(channel_xref->text().startsWith(QStringLiteral("C:")));
		QVERIFY(overview_xref->isVisible());
		QVERIFY(channel_xref->isVisible());
		QVERIFY(overview_xref->boundingRect().width() > 0.0);

		const QString previous_overview_text = overview_xref->text();
		channel_bound->setPos(QPointF(1400.0, 1200.0));
		QVERIFY(overview_xref->text() != previous_overview_text);

		overview_folio->clearSelection();
		channel_bound->setSelected(false);
		QVERIFY(channel_xref->jumpAt(channel_xref->boundingRect().center()));
		QVERIFY(overview->isSelected());
		QVERIFY(overview_xref->jumpAt(overview_xref->boundingRect().center()));
		QVERIFY(channel_bound->isSelected());

		project.undoStack()->undo();
		QVERIFY(!project.plcManager().placement(channel_placement));
		QVERIFY(!overview_xref->hasReferences());
		QVERIFY(!overview_xref->isVisible());
		project.undoStack()->redo();
		channel_bound = bound_for(channel_placement);
		QVERIFY(channel_bound);
		overview_xref = overview->crossReferenceItem();
		channel_xref = channel_bound->crossReferenceItem();
		QVERIFY(overview_xref && channel_xref);
		QCOMPARE(overview_xref->targetElements().size(), 1);
		QCOMPARE(channel_xref->targetElements().size(), 1);

		xrp.setMasterLabel(QStringLiteral("M2:%F-%c"));
		project.setDefaultXRefProperties(QStringLiteral("plc"), xrp);
		QVERIFY(overview_xref->text().startsWith(QStringLiteral("M2:")));
	}

	void fixtureLoadsAndKeepsItsData()
	{
		const QString fixture =
				QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet");
		QVERIFY2(QFile::exists(fixture), qPrintable(fixture));

		QETProject project(fixture);
		QCOMPARE(project.state(), QETProject::Ok);
		QCOMPARE(project.diagrams().size(), 4);

		const QDomDocument xml = project.toXml();
		const QDomElement manager =
				xml.documentElement().firstChildElement(QStringLiteral("plc_manager"));
		QVERIFY(!manager.isNull());
		QCOMPARE(manager.attribute(QStringLiteral("version")),
				 QStringLiteral("1"));
		QCOMPARE(countElements(manager, QStringLiteral("plc_station")), 1);
		QCOMPARE(countElements(manager, QStringLiteral("plc_device")), 2);
		QCOMPARE(countElements(manager, QStringLiteral("plc_module")), 5);
		QCOMPARE(countElements(manager, QStringLiteral("plc_channel")), 24);

		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString saved = dir.filePath(QStringLiteral("plc-demo.qet"));
		QString error;
		QVERIFY2(QET::writeXmlText(xml.toByteArray(), saved, &error),
				 qPrintable(error));

		QETProject reopened(saved);
		QCOMPARE(reopened.state(), QETProject::Ok);
		QCOMPARE(reopened.diagrams().size(), 4);
		const QDomDocument reopenedXml = reopened.toXml();
		QCOMPARE(countElements(
					 reopenedXml.documentElement()
						 .firstChildElement(QStringLiteral("plc_manager")),
					 QStringLiteral("plc_channel")),
				 24);
	}

	void projectWithoutPlcDataGetsNoManagerBlock()
	{
		QETProject project;
		QVERIFY(project.addNewDiagram());
		const QDomDocument xml = project.toXml();
		QVERIFY(xml.documentElement()
				.firstChildElement(QStringLiteral("plc_manager")).isNull());
	}
};

QET_APP_TEST_MAIN(tst_plcdisplay)
#include "tst_plcdisplay.moc"
