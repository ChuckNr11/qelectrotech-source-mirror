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
#include "dataBase/projectdatabase.h"
#include "plcmanager/PlcManagerCommand.h"
#include "plcmanager/PlcModel.h"
#include "qet.h"
#include "qetapptest.h"
#include "qetproject.h"
#include "qetresult.h"

#include <QDomDocument>
#include <QFile>
#include <QSignalSpy>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QUndoStack>
#include <QtTest>

namespace {

PlcChannel sampleChannel(const QUuid &uuid, int number, const QString &tag)
{
	PlcChannel channel;
	channel.uuid = uuid;
	channel.number = number;
	channel.io_type = QStringLiteral("input");
	channel.signal_kind = QStringLiteral("digital");
	channel.data_type = QStringLiteral("bool");
	channel.address = QStringLiteral("%I0.%1").arg(number);
	channel.address_offset = number;
	channel.address_length = 1;
	channel.tag = tag;
	channel.function_text = QStringLiteral("Function ") + tag;
	channel.scale_min = QStringLiteral("0");
	channel.scale_max = QStringLiteral("100");
	channel.scale_offset = QStringLiteral("-10");
	channel.scale_factor = QStringLiteral("0.5");
	channel.unit = QStringLiteral("V");
	channel.status = QStringLiteral("ok");
	channel.unknown_attributes.insert(QStringLiteral("channel-extension"), QStringLiteral("yes"));
	return channel;
}

PlcManager sampleManager()
{
	PlcManager manager;
	manager.version = 1;
	manager.unknown_attributes.insert(QStringLiteral("vendor"), QStringLiteral("ACME"));
	manager.unknown_children.append(QStringLiteral("<plc_vendor_root kind=\"test\"/>"));

	PlcStation station;
	station.uuid = QUuid::createUuid();
	station.name = QStringLiteral("Station_A");
	station.comment = QStringLiteral("Test station");
	station.plant = QStringLiteral("=A1");
	station.location = QStringLiteral("+L1");

	PlcDevice cpu;
	cpu.uuid = QUuid::createUuid();
	cpu.kind = QStringLiteral("cpu");
	cpu.name = QStringLiteral("-K1");
	cpu.manufacturer = QStringLiteral("Siemens");
	cpu.type = QStringLiteral("CPU 1516-3 PN/DP");
	cpu.order_number = QStringLiteral("6ES7 516-3AN00-0AB0");
	cpu.comment = QStringLiteral("Main CPU");

	PlcModule module;
	module.uuid = QUuid::createUuid();
	module.name = QStringLiteral("DI 16x24VDC");
	module.position = QStringLiteral("1");
	module.manufacturer = QStringLiteral("Siemens");
	module.type = QStringLiteral("SM 521");
	module.order_number = QStringLiteral("6ES7 521-1BH00-0AB0");
	module.comment = QStringLiteral("Digital inputs");
	module.catalog_uuid = QUuid::createUuid();
	module.catalog_version = 3;
	module.catalog_name = QStringLiteral("Siemens SM 521");
	module.unknown_attributes.insert(QStringLiteral("module-extension"), QStringLiteral("1"));
	module.unknown_children.append(QStringLiteral("<plc_vendor_extension kind=\"module\"/>"));

	PlcChannel channel = sampleChannel(QUuid::createUuid(), 0, QStringLiteral("Start"));
	module.channels = {channel, sampleChannel(QUuid::createUuid(), 1, QStringLiteral("Stop"))};
	cpu.modules = {module};

	PlcDevice remote;
	remote.uuid = QUuid::createUuid();
	remote.kind = QStringLiteral("remote_io");
	remote.name = QStringLiteral("-A1");
	remote.manufacturer = QStringLiteral("Siemens");
	remote.type = QStringLiteral("ET 200SP");
	remote.order_number = QStringLiteral("6ES7 155-6AU01-0BN0");
	remote.address_owner_uuid = cpu.uuid;
	remote.comment = QStringLiteral("Remote I/O");
	remote.modules = {module.copied()};
	remote.modules.first().catalog_uuid = QUuid::createUuid();
	remote.modules.first().catalog_version = 2;

	station.devices = {cpu, remote};
	manager.stations = {station};

	PlcPlacement placement;
	placement.uuid = QUuid::createUuid();
	placement.model_uuid = channel.uuid;
	placement.template_id = QStringLiteral("module_card");
	placement.template_version = 1;
	placement.folio_uuid = QUuid::createUuid();
	placement.x = 120.5;
	placement.y = 80;
	placement.role = QStringLiteral("module_card");
	placement.element_uuid = QUuid::createUuid();
	placement.visibility = QStringLiteral("always");
	placement.filter = QStringLiteral("used");
	manager.placements = {placement};

	PlcTerminalRef terminal_ref;
	terminal_ref.uuid = QUuid::createUuid();
	terminal_ref.channel_uuid = channel.uuid;
	terminal_ref.strip_uuid = QUuid::createUuid();
	terminal_ref.terminal_uuid = QUuid::createUuid();
	terminal_ref.element_uuid = QUuid::createUuid();
	terminal_ref.role = QStringLiteral("marshalling");
	manager.terminal_refs = {terminal_ref};

	PlcTargetRef target_ref;
	target_ref.uuid = QUuid::createUuid();
	target_ref.channel_uuid = channel.uuid;
	target_ref.target_uuid = QUuid::createUuid();
	target_ref.role = QStringLiteral("sensor");
	manager.target_refs = {target_ref};

	PlcAddressSchemeConfig scheme;
	scheme.uuid = QUuid::createUuid();
	scheme.device_uuid = cpu.uuid;
	scheme.scheme_id = QStringLiteral("siemens_s7");
	scheme.scheme_version = 1;
	scheme.start_address = QStringLiteral("%I0.0");
	scheme.end_address = QStringLiteral("%I1.7");
	manager.address_schemes = {scheme};

	return manager;
}

QDomDocument documentFromFile(const QString &path)
{
	QDomDocument document;
	QFile file(path);
	if (!file.open(QIODevice::ReadOnly))
		return QDomDocument();
	document.setContent(&file, QDomDocument::ParseOption::PreserveSpacingOnlyNodes);
	return document;
}

} // namespace

/**
	@brief The tst_plcmanager class
	P1: the new PLC model, its XML round-trip, uuid identity, the undo
	basis and its database synchronization and public views.
*/
class tst_plcmanager : public QObject
{
	Q_OBJECT

private slots:
	void initTestCase()
	{
		QETProject::setBackupEnabled(false);
	}

	void fixtureModelLoadsAndRoundTrips()
	{
		const QDomDocument document =
				documentFromFile(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QVERIFY(!document.isNull());
		const QDomElement manager_xml =
				document.documentElement().firstChildElement(QStringLiteral("plc_manager"));
		QVERIFY(!manager_xml.isNull());

		const PlcManager manager = PlcManager::fromXml(manager_xml);
		QCOMPARE(manager.stations.size(), 1);
		const PlcStation &station = manager.stations.first();
		QCOMPARE(station.name, QStringLiteral("Station_1"));
		QCOMPARE(station.comment, QStringLiteral("Abfüllanlage Linie 1"));
		QCOMPARE(station.devices.size(), 2);

		const PlcDevice &cpu = station.devices.at(0);
		QCOMPARE(cpu.kind, QStringLiteral("cpu"));
		QCOMPARE(cpu.modules.size(), 3);
		QCOMPARE(cpu.modules.at(0).channels.size(), 6);
		QCOMPARE(cpu.modules.at(1).channels.size(), 4);
		QCOMPARE(cpu.modules.at(2).channels.size(), 6);

		const PlcDevice &remote = station.devices.at(1);
		QCOMPARE(remote.kind, QStringLiteral("remote_io"));
		QCOMPARE(remote.address_owner_uuid, cpu.uuid);
		QCOMPARE(remote.modules.size(), 2);

		const PlcChannel *level = nullptr;
		int channel_count = 0;
		for (const PlcDevice &device : station.devices)
			for (const PlcModule &module : device.modules)
				for (const PlcChannel &channel : module.channels) {
					++channel_count;
					if (channel.tag == QLatin1String("Tank_1_Level"))
						level = &channel;
				}
		QCOMPARE(channel_count, 24);
		QVERIFY(level);
		QCOMPARE(level->address, QStringLiteral("%IW64"));
		QVERIFY(level->address_offset.has_value());
		QCOMPARE(*level->address_offset, 512);
		QVERIFY(level->address_length.has_value());
		QCOMPARE(*level->address_length, 16);
		QCOMPARE(level->function_text, QStringLiteral("Füllstand Tank 1"));

		QDomDocument document_out;
		const QDomElement out = manager.toXml(document_out);
		QVERIFY(!out.isNull());
		document_out.appendChild(out);
		const PlcManager reread = PlcManager::fromXml(out);
		QCOMPARE(reread, manager);
		QCOMPARE(PlcManager::fromXml(out).toXml(document_out).attribute(QStringLiteral("version")),
				 QStringLiteral("1"));
	}

	void bmkPlantLocationAndLegacyXml()
	{
		PlcStation station;
		station.uuid = QUuid::createUuid();
		station.name = QStringLiteral("S");
		station.plant = QStringLiteral("=A1");
		station.location = QStringLiteral("+L1");
		station.higher_plant = QStringLiteral("A0");
		station.higher_location = QStringLiteral("S1");
		QCOMPARE(station.plantPart(), QStringLiteral("==A0=A1"));
		QCOMPARE(station.locationPart(), QStringLiteral("++S1+L1"));
		QCOMPARE(station.referenceDesignation(QString()),
				 QStringLiteral("==A0=A1++S1+L1"));

		PlcDevice device;
		device.uuid = QUuid::createUuid();
		device.kind = QStringLiteral("cpu");
		device.name = QStringLiteral("-K1");
		QCOMPARE(device.effectiveLabel(), QStringLiteral("-K1"));
		QCOMPARE(device.referenceDesignation(station),
				 QStringLiteral("==A0=A1++S1+L1-K1"));
		device.label = QStringLiteral("K1");
		QCOMPARE(device.effectiveLabel(), QStringLiteral("K1"));
		QCOMPARE(device.referenceDesignation(station),
				 QStringLiteral("==A0=A1++S1+L1-K1"));

		PlcModule module;
		module.uuid = QUuid::createUuid();
		module.name = QStringLiteral("DI");
		QVERIFY(module.referenceDesignation(station).isEmpty());
		module.label = QStringLiteral("M1");
		QCOMPARE(module.referenceDesignation(station),
				 QStringLiteral("==A0=A1++S1+L1-M1"));
		device.modules = {module};
		station.devices = {device};
		PlcManager manager;
		manager.version = 1;
		manager.stations = {station};

		QDomDocument document;
		const QDomElement out = manager.toXml(document);
		QVERIFY(!out.isNull());
		QVERIFY(!out.firstChildElement(QStringLiteral("plc_station"))
				.hasAttribute(QStringLiteral("designation")));
		QCOMPARE(out.firstChildElement(QStringLiteral("plc_station"))
				 .attribute(QStringLiteral("plant")), QStringLiteral("=A1"));
		document.appendChild(out);
		QCOMPARE(PlcManager::fromXml(out), manager);

		QDomDocument legacy;
		QVERIFY(legacy.setContent(QStringLiteral(
				"<plc_manager version=\"1\">"
				"<plc_station uuid=\"{11111111-1111-4111-8111-111111111111}\" "
				"name=\"Old\" designation=\"=A9\" location=\"+L9\"/>"
				"</plc_manager>")));
		const PlcManager old = PlcManager::fromXml(legacy.documentElement());
		QCOMPARE(old.stations.first().plant, QStringLiteral("=A9"));
		QCOMPARE(old.stations.first().location, QStringLiteral("+L9"));
		QDomDocument old_out_document;
		const QDomElement old_out = old.toXml(old_out_document);
		QCOMPARE(old_out.firstChildElement(QStringLiteral("plc_station"))
				 .attribute(QStringLiteral("plant")), QStringLiteral("=A9"));
		QVERIFY(!old_out.firstChildElement(QStringLiteral("plc_station"))
				.hasAttribute(QStringLiteral("designation")));
	}

	void hardwareTerminalsRoundTripCopyAndViews()
	{
		PlcStation station;
		station.uuid = QUuid::createUuid();
		station.name = QStringLiteral("S");
		PlcDevice device;
		device.uuid = QUuid::createUuid();
		device.kind = QStringLiteral("cpu");
		device.name = QStringLiteral("-K1");
		PlcTerminal power;
		power.uuid = QUuid::createUuid();
		power.connector = QStringLiteral("X80");
		power.number = QStringLiteral("1");
		power.name = QStringLiteral("L+");
		power.kind = QStringLiteral("power");
		power.description = QStringLiteral("24 V DC");
		power.unknown_attributes.insert(QStringLiteral("terminal-extra"), QStringLiteral("x"));
		power.unknown_children.append(QStringLiteral("<plc_vendor_terminal/>"));
		device.terminals = {power};
		PlcModule module;
		module.uuid = QUuid::createUuid();
		module.name = QStringLiteral("DI");
		PlcTerminal input;
		input.uuid = QUuid::createUuid();
		input.number = QStringLiteral("1");
		input.name = QStringLiteral("DI");
		input.kind = QStringLiteral("io");
		PlcTerminal unused;
		unused.uuid = QUuid::createUuid();
		unused.number = QStringLiteral("2");
		unused.name = QStringLiteral("Not used");
		unused.kind = QStringLiteral("reserve");
		module.terminals = {input, unused};
		PlcChannel channel = sampleChannel(QUuid::createUuid(), 0, QStringLiteral("Tag"));
		channel.terminal_uuid = input.uuid;
		module.channels = {channel};
		device.modules = {module};
		station.devices = {device};
		PlcManager manager;
		manager.version = 1;
		manager.stations = {station};

		QDomDocument document;
		const QDomElement xml = manager.toXml(document);
		document.appendChild(xml);
		QVERIFY(!xml.firstChildElement(QStringLiteral("plc_station"))
				.firstChildElement(QStringLiteral("plc_device"))
				.firstChildElement(QStringLiteral("plc_terminal")).isNull());
		QCOMPARE(xml.firstChildElement(QStringLiteral("plc_station"))
				 .firstChildElement(QStringLiteral("plc_device"))
				 .firstChildElement(QStringLiteral("plc_terminal"))
				 .attribute(QStringLiteral("connector")), QStringLiteral("X80"));
		const PlcManager reread = PlcManager::fromXml(xml);
		QCOMPARE(reread, manager);
		QCOMPARE(reread.stations.first().devices.first().terminals.first().unknown_attributes.value(
					 QStringLiteral("terminal-extra")), QStringLiteral("x"));
		QVERIFY(!reread.stations.first().devices.first().terminals.first()
				.unknown_children.isEmpty());
		QCOMPARE(reread.stations.first().devices.first().modules.first()
				 .channels.first().terminal_uuid, input.uuid);

		const PlcManager copy = manager.copied();
		const PlcDevice &copy_device = copy.stations.first().devices.first();
		const PlcModule &copy_module = copy_device.modules.first();
		QVERIFY(copy_device.terminals.first().uuid != power.uuid);
		QVERIFY(copy_module.terminals.first().uuid != input.uuid);
		QVERIFY(copy_module.terminals.at(1).uuid != unused.uuid);
		QCOMPARE(copy_module.channels.first().terminal_uuid,
				 copy_module.terminals.first().uuid);
		QCOMPARE(copy_module.terminals.at(1).kind, QStringLiteral("reserve"));

		QDomDocument empty;
		QVERIFY(empty.setContent(QStringLiteral(
				"<plc_manager version=\"1\"><plc_station name=\"Old\">"
				"<plc_device kind=\"cpu\" name=\"-K1\"/>"
				"</plc_station></plc_manager>")));
		const PlcManager old = PlcManager::fromXml(empty.documentElement());
		QVERIFY(old.stations.first().devices.first().terminals.isEmpty());

		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcManager edited = project.plcManager();
		PlcModule &edited_module = edited.stations.first().devices.first().modules.first();
		edited_module.terminals = {input};
		edited_module.channels.first().terminal_uuid = input.uuid;
		project.setPlcManager(edited);
		project.dataBase()->updateDB();
		QString error;
		QSqlQuery terminals = project.dataBase()->newQuery(
					QStringLiteral("SELECT terminal_uuid, owner_kind, owner_uuid, number, name, kind "
								   "FROM qet_plc_terminals WHERE owner_uuid = '%1'")
							.arg(edited_module.uuid.toString()), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(terminals.next());
		QCOMPARE(terminals.value(0).toString(), input.uuid.toString());
		QCOMPARE(terminals.value(1).toString(), QStringLiteral("module"));
		QCOMPARE(terminals.value(2).toString(), edited_module.uuid.toString());
		QCOMPARE(terminals.value(3).toString(), QStringLiteral("1"));
		QCOMPARE(terminals.value(4).toString(), QStringLiteral("DI"));
		QCOMPARE(terminals.value(5).toString(), QStringLiteral("io"));
		QVERIFY(!terminals.next());
		QSqlQuery linked = project.dataBase()->newQuery(
					QStringLiteral("SELECT terminal_number, terminal_name, terminal_kind "
								   "FROM qet_plc_channels WHERE channel_uuid = '%1'")
							.arg(edited_module.channels.first().uuid.toString()), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(linked.next());
		QCOMPARE(linked.value(0).toString(), QStringLiteral("1"));
		QCOMPARE(linked.value(1).toString(), QStringLiteral("DI"));
		QCOMPARE(linked.value(2).toString(), QStringLiteral("io"));
	}

	void emptyModelWritesNoBlock()
	{
		PlcManager manager;
		QVERIFY(manager.isEmpty());
		QDomDocument document;
		QVERIFY(manager.toXml(document).isNull());
		QVERIFY(PlcManager::fromXml(QDomElement()).isEmpty());
	}

	void unknownXmlIsPreserved()
	{
		const QString xml = QStringLiteral(
			"<plc_manager version=\"1\" vendor=\"ACME\">"
			"<plc_station uuid=\"{11111111-1111-4111-8111-111111111111}\" "
			"name=\"S\" extra=\"station-extra\">"
			"<plc_device uuid=\"{22222222-2222-4222-8222-222222222222}\" "
			"kind=\"cpu\" name=\"-K1\" device-extra=\"x\">"
			"<plc_module uuid=\"{33333333-3333-4333-8333-333333333333}\" name=\"M\">"
			"<plc_channel uuid=\"{44444444-4444-4444-8444-444444444444}\" "
			"number=\"0\" address=\"%I0.0\" channel-extra=\"y\"/>"
			"<plc_channel uuid=\"{55555555-5555-4555-8555-555555555555}\" number=\"1\"/>"
			"<plc_vendor_extension kind=\"module\"/>"
			"</plc_module>"
			"<plc_vendor_extension kind=\"device\"/>"
			"</plc_device>"
			"<plc_vendor_extension kind=\"station\"/>"
			"</plc_station>"
			"<plc_placement uuid=\"{66666666-6666-4666-8666-666666666666}\" "
			"template_id=\"module_card\" placement-extra=\"z\"/>"
			"<plc_vendor_root/>"
			"</plc_manager>");
		QDomDocument document;
		QVERIFY(document.setContent(xml, QDomDocument::ParseOption::PreserveSpacingOnlyNodes));
		const PlcManager manager = PlcManager::fromXml(document.documentElement());
		QCOMPARE(manager.unknown_attributes.value(QStringLiteral("vendor")), QStringLiteral("ACME"));
		QCOMPARE(manager.stations.first().unknown_attributes.value(QStringLiteral("extra")),
				 QStringLiteral("station-extra"));
		QCOMPARE(manager.stations.first().devices.first().modules.first()
				 .channels.first().unknown_attributes.value(QStringLiteral("channel-extra")),
				 QStringLiteral("y"));
		QVERIFY(!manager.unknown_children.isEmpty());
		QVERIFY(!manager.stations.first().unknown_children.isEmpty());
		QVERIFY(!manager.stations.first().devices.first().unknown_children.isEmpty());
		QVERIFY(!manager.stations.first().devices.first().modules.first().unknown_children.isEmpty());

		QDomDocument out_document;
		const QDomElement out = manager.toXml(out_document);
		out_document.appendChild(out);
		QCOMPARE(out.attribute(QStringLiteral("vendor")), QStringLiteral("ACME"));
		QVERIFY(!out.firstChildElement(QStringLiteral("plc_vendor_root")).isNull());
		QVERIFY(!out.firstChildElement(QStringLiteral("plc_station"))
				.firstChildElement(QStringLiteral("plc_vendor_extension")).isNull());
		const PlcManager reread = PlcManager::fromXml(out);
		QCOMPARE(reread.unknown_attributes, manager.unknown_attributes);
		QVERIFY(!reread.unknown_children.isEmpty());
		QVERIFY(!reread.stations.first().unknown_children.isEmpty());
		QCOMPARE(reread.stations.first().devices.first().modules.first()
				 .channels.first().unknown_attributes, manager.stations.first().devices.first()
				 .modules.first().channels.first().unknown_attributes);
	}

	void missingAndDuplicateUuidsAreRepaired()
	{
		const QString xml = QStringLiteral(
			"<plc_manager version=\"1\">"
			"<plc_station name=\"no-uuid\">"
			"<plc_device uuid=\"{77777777-7777-4777-8777-777777777777}\" kind=\"cpu\" name=\"-K1\"/>"
			"<plc_device uuid=\"{77777777-7777-4777-8777-777777777777}\" kind=\"remote_io\" name=\"-A1\"/>"
			"</plc_station>"
			"<plc_placement uuid=\"{88888888-8888-4888-8888-888888888888}\"/>"
			"<plc_placement uuid=\"{88888888-8888-4888-8888-888888888888}\"/>"
			"</plc_manager>");
		QDomDocument document;
		QVERIFY(document.setContent(xml));
		const PlcManager manager = PlcManager::fromXml(document.documentElement());
		QVERIFY(!manager.stations.first().uuid.isNull());
		QVERIFY(!manager.stations.first().devices.at(0).uuid.isNull());
		QVERIFY(manager.stations.first().devices.at(0).uuid
				!= manager.stations.first().devices.at(1).uuid);
		QVERIFY(!manager.placements.at(0).uuid.isNull());
		QVERIFY(manager.placements.at(0).uuid != manager.placements.at(1).uuid);

		const PlcChannel copy = sampleChannel(QUuid::createUuid(), 0,
											  QStringLiteral("Start")).copied();
		QVERIFY(!copy.uuid.isNull());
	}

	void copiedManagerHasFreshUuidsAndRemappedReferences()
	{
		const PlcManager original = sampleManager();
		const PlcManager copy = original.copied();
		QCOMPARE(copy.stations.size(), original.stations.size());
		QVERIFY(copy.stations.first().uuid != original.stations.first().uuid);

		const PlcDevice &orig_cpu = original.stations.first().devices.at(0);
		const PlcDevice &copy_cpu = copy.stations.first().devices.at(0);
		const PlcDevice &orig_remote = original.stations.first().devices.at(1);
		const PlcDevice &copy_remote = copy.stations.first().devices.at(1);
		QVERIFY(copy_cpu.uuid != orig_cpu.uuid);
		QVERIFY(copy_remote.uuid != orig_remote.uuid);
		QCOMPARE(copy_remote.address_owner_uuid, copy_cpu.uuid);
		QVERIFY(copy_remote.address_owner_uuid != orig_cpu.uuid);

		const PlcModule &orig_module = orig_cpu.modules.first();
		const PlcModule &copy_module = copy_cpu.modules.first();
		QVERIFY(copy_module.uuid != orig_module.uuid);
		QCOMPARE(copy_module.catalog_uuid, orig_module.catalog_uuid);
		const PlcChannel &orig_channel = orig_module.channels.first();
		const PlcChannel &copy_channel = copy_module.channels.first();
		QVERIFY(copy_channel.uuid != orig_channel.uuid);

		const PlcPlacement &orig_placement = original.placements.first();
		const PlcPlacement &copy_placement = copy.placements.first();
		QVERIFY(copy_placement.uuid != orig_placement.uuid);
		QCOMPARE(copy_placement.model_uuid, copy_channel.uuid);
		QCOMPARE(copy.terminal_refs.first().uuid == original.terminal_refs.first().uuid, false);
		QCOMPARE(copy.terminal_refs.first().channel_uuid, copy_channel.uuid);
		QCOMPARE(copy.target_refs.first().channel_uuid, copy_channel.uuid);
		QCOMPARE(copy.address_schemes.first().uuid == original.address_schemes.first().uuid, false);
		QCOMPARE(copy.address_schemes.first().device_uuid, copy_cpu.uuid);

		QVERIFY(copy != original);
	}

	void fixtureProjectLoadsAndFeedsDatabaseViews()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QVERIFY(!project.projectWasModified());
		QVERIFY(project.undoStack()->isClean());
		QCOMPARE(project.plcManager().stations.size(), 1);
		QCOMPARE(project.dataBase()->stateDump().contains(QStringLiteral("plc_manager_value")), true);

		project.dataBase()->updateDB();
		QString error;
		QSqlQuery stations = project.dataBase()->newQuery(
			QStringLiteral("SELECT name, comment, designation FROM qet_plc_stations"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(stations.next());
		QCOMPARE(stations.value(0).toString(), QStringLiteral("Station_1"));
		QCOMPARE(stations.value(1).toString(), QStringLiteral("Abfüllanlage Linie 1"));
		QVERIFY(!stations.next());

		QSqlQuery devices = project.dataBase()->newQuery(
			QStringLiteral("SELECT name, kind, manufacturer FROM qet_plc_devices ORDER BY name"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QStringList device_names;
		while (devices.next()) device_names << devices.value(0).toString();
		QCOMPARE(device_names, QStringList({QStringLiteral("-A1"), QStringLiteral("-K1")}));

		QSqlQuery modules = project.dataBase()->newQuery(
			QStringLiteral("SELECT COUNT(*) FROM qet_plc_modules"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(modules.next());
		QCOMPARE(modules.value(0).toInt(), 5);

		QSqlQuery channels = project.dataBase()->newQuery(
			QStringLiteral("SELECT station_name, device_name, module_name, number, address, "
						   "address_offset, address_length, tag FROM qet_plc_channels "
						   "WHERE tag = 'Tank_1_Level'"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(channels.next());
		QCOMPARE(channels.value(0).toString(), QStringLiteral("Station_1"));
		QCOMPARE(channels.value(1).toString(), QStringLiteral("-K1"));
		QCOMPARE(channels.value(2).toString(), QStringLiteral("AI 8xU/I/RTD"));
		QCOMPARE(channels.value(3).toInt(), 0);
		QCOMPARE(channels.value(4).toString(), QStringLiteral("%IW64"));
		QCOMPARE(channels.value(5).toInt(), 512);
		QCOMPARE(channels.value(6).toInt(), 16);
		QCOMPARE(channels.value(7).toString(), QStringLiteral("Tank_1_Level"));

		QSqlQuery count = project.dataBase()->newQuery(
			QStringLiteral("SELECT COUNT(*) FROM qet_plc_channels"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(count.next());
		QCOMPARE(count.value(0).toInt(), 24);
	}

	void editUndoRedoThroughProject()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcManager before = project.plcManager();

		PlcManager after = before;
		after.stations.first().comment = QStringLiteral("Geändert");
		QSignalSpy changed_spy(&project, &QETProject::plcManagerChanged);
		QSignalSpy modified_spy(&project, &QETProject::projectModified);
		project.undoStack()->push(new PlcManagerCommand(
									  &project, before, after, QStringLiteral("Edit PLC station")));
		QCOMPARE(changed_spy.count(), 1);
		QVERIFY(!modified_spy.isEmpty());
		QCOMPARE(project.plcManager(), after);
		QVERIFY(!project.undoStack()->isClean());
		QVERIFY(project.projectWasModified());

		project.dataBase()->updateDB();
		QString error;
		QSqlQuery query = project.dataBase()->newQuery(
			QStringLiteral("SELECT comment FROM qet_plc_stations"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(query.next());
		QCOMPARE(query.value(0).toString(), QStringLiteral("Geändert"));

		project.undoStack()->undo();
		QCOMPARE(project.plcManager(), before);
		QVERIFY(project.undoStack()->isClean());
		project.dataBase()->updateDB();
		query = project.dataBase()->newQuery(
			QStringLiteral("SELECT comment FROM qet_plc_stations"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(query.next());
		QCOMPARE(query.value(0).toString(), QStringLiteral("Abfüllanlage Linie 1"));

		project.undoStack()->redo();
		QCOMPARE(project.plcManager(), after);
		QVERIFY(project.projectWasModified());
	}

	void projectSavesAndLoadsQetAndQetdb_data()
	{
		QTest::addColumn<QString>("file");
		QTest::newRow(".qet") << QStringLiteral("plc-model.qet");
		QTest::newRow(".qetdb") << QStringLiteral("plc-model.qetdb");
	}

	void projectSavesAndLoadsQetAndQetdb()
	{
		QFETCH(QString, file);
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const PlcManager manager = sampleManager();
		const QString path = dir.filePath(file);
		{
			QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
			QCOMPARE(project.state(), QETProject::Ok);
			project.setPlcManager(manager);
			QCOMPARE(project.plcManager(), manager);
			project.setFilePath(path);
			const QETResult written = project.write();
			QVERIFY2(written.isOk(), qPrintable(written.errorMessage()));
		}
		QVERIFY(QFile::exists(path));

		QETProject reopened(path);
		QCOMPARE(reopened.state(), QETProject::Ok);
		QVERIFY(!reopened.projectWasModified());
		QCOMPARE(reopened.plcManager(), manager);
		reopened.dataBase()->updateDB();
		QString error;
		QSqlQuery placements = reopened.dataBase()->newQuery(
			QStringLiteral("SELECT COUNT(*) FROM qet_plc_placements"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(placements.next());
		QCOMPARE(placements.value(0).toInt(), 1);
		QSqlQuery refs = reopened.dataBase()->newQuery(
			QStringLiteral("SELECT COUNT(*) FROM qet_plc_terminal_refs"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(refs.next());
		QCOMPARE(refs.value(0).toInt(), 1);
		QSqlQuery target_refs = reopened.dataBase()->newQuery(
			QStringLiteral("SELECT COUNT(*) FROM qet_plc_target_refs"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(target_refs.next());
		QCOMPARE(target_refs.value(0).toInt(), 1);
		QSqlQuery schemes = reopened.dataBase()->newQuery(
			QStringLiteral("SELECT COUNT(*) FROM qet_plc_address_schemes"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(schemes.next());
		QCOMPARE(schemes.value(0).toInt(), 1);
	}

	void databaseViewsJoinRepeatedParents()
	{
		QETProject project;
		PlcManager manager = sampleManager();
		PlcStation second = manager.stations.first().copied();
		second.name = QStringLiteral("Station_B");
		manager.stations.append(second);
		project.setPlcManager(manager);
		project.dataBase()->updateDB();

		QString error;
		QSqlQuery channels = project.dataBase()->newQuery(
			QStringLiteral("SELECT station_name, device_name, module_name, module_position, number, "
						   "tag, scale_factor, status FROM qet_plc_channels "
						   "WHERE tag = 'Start' AND device_name = '-K1' ORDER BY station_name"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QStringList rows;
		while (channels.next())
			rows << QStringLiteral("%1|%2|%3|%4|%5|%6|%7|%8")
					.arg(channels.value(0).toString(), channels.value(1).toString(),
						 channels.value(2).toString(), channels.value(3).toString())
					.arg(channels.value(4).toInt())
					.arg(channels.value(5).toString(), channels.value(6).toString(),
						 channels.value(7).toString());
		QCOMPARE(rows, QStringList({
			QStringLiteral("Station_A|-K1|DI 16x24VDC|1|0|Start|0.5|ok"),
			QStringLiteral("Station_B|-K1|DI 16x24VDC|1|0|Start|0.5|ok")}));
		QCOMPARE(manager.stations.size(), 2);
	}

	void legacyProjectWithoutPlcManagerStaysWithoutIt()
	{
		QETProject project;
		QVERIFY(project.addNewDiagram());
		QVERIFY(project.plcManager().isEmpty());
		const QDomDocument xml = project.toXml();
		QVERIFY(xml.documentElement().firstChildElement(QStringLiteral("plc_manager")).isNull());
		project.dataBase()->updateDB();
		QString error;
		QSqlQuery query = project.dataBase()->newQuery(
			QStringLiteral("SELECT COUNT(*) FROM plc_manager_value"), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(query.next());
		QCOMPARE(query.value(0).toInt(), 0);

		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("plain.qet"));
		QVERIFY(QET::writeXmlText(xml.toByteArray(), path, &error));
		QETProject reopened(path);
		QCOMPARE(reopened.state(), QETProject::Ok);
		QVERIFY(reopened.plcManager().isEmpty());
		QVERIFY(reopened.toXml().documentElement()
				.firstChildElement(QStringLiteral("plc_manager")).isNull());
	}
};

QET_APP_TEST_MAIN(tst_plcmanager)
#include "tst_plcmanager.moc"
