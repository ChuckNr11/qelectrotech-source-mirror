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
#include "factory/elementfactory.h"
#include "factory/elementpicturefactory.h"
#include "plcmanager/PlcBoundElement.h"
#include "plcmanager/PlcDisplayRenderer.h"
#include "qetgraphicsitem/conductor.h"
#include "qetgraphicsitem/element.h"
#include "qetgraphicsitem/terminal.h"
#include "qetproject.h"

#include <QDomDocument>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QPicture>
#include <QTemporaryDir>
#include <QUuid>
#include <QtTest>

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
