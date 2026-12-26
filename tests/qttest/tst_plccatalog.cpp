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
#include "plcmanager/PlcCatalog.h"
#include "plcmanager/PlcModel.h"
#include "qet.h"
#include "qetapptest.h"
#include "qetproject.h"
#include "qetresult.h"

#include <QDomDocument>
#include <QFile>
#include <QFileInfo>
#include <QSqlQuery>
#include <QTemporaryDir>
#include <QTextStream>
#include <QUndoStack>
#include <QtTest>

namespace {

bool writeTextFile(const QString &path, const QString &text)
{
	QFile file(path);
	if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
		return false;
	QTextStream stream(&file);
	stream << text;
	return true;
}

} // namespace

/**
	@brief The tst_plccatalog class
	P2 basis: the module catalog model, .qetplc round-trip, example
	Siemens catalog, library search/import/export, project snapshot and
	recommended display templates.
*/
class tst_plccatalog : public QObject
{
	Q_OBJECT

private slots:
	void initTestCase()
	{
		QETProject::setBackupEnabled(false);
	}

	void exampleCatalogAndInstantiation()
	{
		const PlcCatalog catalog = PlcCatalog::siemensS7Example();
		QCOMPARE(catalog.version, 1);
		QVERIFY(!catalog.uuid.isNull());
		QCOMPARE(catalog.name, QStringLiteral("Siemens S7-1500 / ET 200SP"));
		QCOMPARE(catalog.manufacturer, QStringLiteral("Siemens"));
		QCOMPARE(catalog.modules.size(), 5);
		QCOMPARE(catalog.devices.size(), 1);
		QCOMPARE(catalog, PlcCatalog::siemensS7Example());

		const PlcCatalogDevice *cpu = catalog.deviceByOrderNumber(
					QStringLiteral("6ES7 516-3AN00-0AB0"));
		QVERIFY(cpu);
		QCOMPARE(cpu->kind, QStringLiteral("cpu"));
		QCOMPARE(cpu->terminals.size(), 7);
		QCOMPARE(cpu->terminals.at(0).connector, QStringLiteral("X80"));
		QCOMPARE(cpu->terminals.at(0).name, QStringLiteral("L+"));
		QCOMPARE(cpu->terminals.at(0).kind, QStringLiteral("power"));
		QCOMPARE(cpu->terminals.at(4).connector, QStringLiteral("X1"));
		QCOMPARE(cpu->terminals.at(4).name, QStringLiteral("Ethernet"));
		QCOMPARE(cpu->terminals.at(6).connector, QStringLiteral("X3"));
		QCOMPARE(cpu->terminals.at(6).name, QStringLiteral("PROFIBUS"));
		const PlcDevice cpu_device = catalog.instantiateDevice(cpu->uuid);
		QVERIFY(!cpu_device.uuid.isNull());
		QCOMPARE(cpu_device.kind, QStringLiteral("cpu"));
		QCOMPARE(cpu_device.terminals.size(), 7);
		QVERIFY(cpu_device.terminals.first().uuid != cpu->terminals.first().uuid);
		QVERIFY(catalog.instantiateDevice(QUuid::createUuid()).isNull());

		const PlcCatalogModule *di =
				catalog.moduleByOrderNumber(QStringLiteral("6ES7 521-1BH00-0AB0"));
		QVERIFY(di);
		QCOMPARE(di->name, QStringLiteral("DI 16x24VDC"));
		QCOMPARE(di->channels.size(), 16);
		QCOMPARE(di->terminals.size(), 20);
		QCOMPARE(di->terminals.at(0).number, QStringLiteral("1"));
		QCOMPARE(di->terminals.at(0).kind, QStringLiteral("io"));
		QCOMPARE(di->terminals.at(8).kind, QStringLiteral("reserve"));
		QCOMPARE(di->terminals.at(9).kind, QStringLiteral("reserve"));
		QCOMPARE(di->terminals.at(10).number, QStringLiteral("11"));
		QCOMPARE(di->terminals.at(18).name, QStringLiteral("L+"));
		QCOMPARE(di->terminals.at(19).name, QStringLiteral("L- (Masse)"));
		QCOMPARE(di->connections.size(), 3);
		QCOMPARE(di->templates.size(), 2);
		const PlcCatalogTemplateRecommendation *recommendation =
				di->recommendedTemplate(QStringLiteral("module_card"));
		QVERIFY(recommendation);
		QCOMPARE(recommendation->template_id, QStringLiteral("module_card"));
		QVERIFY(recommendation->template_version.has_value());
		QCOMPARE(*recommendation->template_version, 1);
		QVERIFY(!di->recommendedTemplate(QStringLiteral("summary")));

		const PlcModule module = catalog.instantiateModule(di->uuid);
		QVERIFY(!module.uuid.isNull());
		QVERIFY(module.uuid != di->uuid);
		QCOMPARE(module.catalog_uuid, catalog.uuid);
		QCOMPARE(module.catalog_module_uuid, di->uuid);
		QVERIFY(module.catalog_version.has_value());
		QCOMPARE(*module.catalog_version, 1);
		QCOMPARE(module.catalog_name, catalog.name);
		QCOMPARE(module.name, di->name);
		QCOMPARE(module.manufacturer, di->manufacturer);
		QCOMPARE(module.type, di->type);
		QCOMPARE(module.order_number, di->order_number);
		QCOMPARE(module.terminals.size(), 20);
		QSet<QUuid> terminal_uuids;
		for (const PlcTerminal &terminal : module.terminals) {
			QVERIFY(!terminal.uuid.isNull());
			terminal_uuids.insert(terminal.uuid);
		}
		QCOMPARE(terminal_uuids.size(), 20);
		QCOMPARE(module.channels.size(), 16);
		QSet<QUuid> channel_uuids;
		for (int i = 0 ; i < module.channels.size() ; ++i) {
			const PlcChannel &channel = module.channels.at(i);
			QVERIFY(!channel.uuid.isNull());
			channel_uuids.insert(channel.uuid);
			QCOMPARE(channel.number, i);
			QCOMPARE(channel.io_type, QStringLiteral("input"));
			QCOMPARE(channel.signal_kind, QStringLiteral("digital"));
			QCOMPARE(channel.data_type, QStringLiteral("bool"));
			QVERIFY(channel.address.isEmpty());
			QVERIFY(channel.tag.isEmpty());
			QVERIFY(channel.address_length.has_value());
			QCOMPARE(*channel.address_length, 1);
			QVERIFY(terminal_uuids.contains(channel.terminal_uuid));
			const QString pin = i < 8 ? QString::number(i + 1)
									 : QString::number(i + 3);
				const PlcTerminal *linked = nullptr;
				for (const PlcTerminal &terminal : module.terminals)
					if (terminal.uuid == channel.terminal_uuid)
						linked = &terminal;
				QVERIFY(linked);
				QCOMPARE(linked->number, pin);
		}
		QCOMPARE(channel_uuids.size(), 16);
		QVERIFY(di->differences(module).isEmpty());

		const QUuid fixed_uuid = QUuid::createUuid();
		QCOMPARE(catalog.instantiateModule(di->uuid, fixed_uuid).uuid, fixed_uuid);
		QVERIFY(catalog.instantiateModule(QUuid::createUuid()).isNull());

		PlcModule changed = module;
		changed.order_number = QStringLiteral("CHANGED");
		changed.channels[0].io_type = QStringLiteral("output");
		const QStringList differences = di->differences(changed);
		QVERIFY(differences.size() >= 2);
		const QString joined = differences.join(QLatin1Char('\n'));
		QVERIFY(joined.contains(QStringLiteral("order_number")));
		QVERIFY(joined.contains(QStringLiteral("channel[0].io_type")));
	}

	void catalogXmlRoundTripAndUnknown()
	{
		PlcCatalog catalog = PlcCatalog::siemensS7Example();
		catalog.unknown_attributes.insert(QStringLiteral("vendor"), QStringLiteral("ACME"));
		catalog.unknown_children.append(QStringLiteral("<plc_vendor_root kind=\"test\"/>"));
		PlcCatalogModule &module = catalog.modules[0];
		module.unknown_attributes.insert(QStringLiteral("module-extra"), QStringLiteral("1"));
		module.unknown_children.append(QStringLiteral("<plc_vendor_module/>"));
		module.channels[0].unknown_attributes.insert(
					QStringLiteral("channel-extra"), QStringLiteral("y"));
		module.terminals[0].unknown_attributes.insert(
					QStringLiteral("terminal-extra"), QStringLiteral("t"));
		catalog.devices[0].terminals[0].unknown_attributes.insert(
					QStringLiteral("device-terminal-extra"), QStringLiteral("u"));
		module.connections[0].unknown_attributes.insert(
					QStringLiteral("connection-extra"), QStringLiteral("z"));
		module.templates[0].unknown_attributes.insert(
					QStringLiteral("template-extra"), QStringLiteral("w"));

		QDomDocument document;
		const QDomElement root = catalog.toXml(document);
		QVERIFY(!root.isNull());
		document.appendChild(root);
		QString error;
		const PlcCatalog reread = PlcCatalog::fromXml(root, &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QCOMPARE(reread, catalog);
		QCOMPARE(reread.unknown_attributes.value(QStringLiteral("vendor")),
				 QStringLiteral("ACME"));
		QVERIFY(!reread.unknown_children.isEmpty());
		QVERIFY(!reread.modules[0].unknown_children.isEmpty());
		QCOMPARE(reread.modules[0].channels[0].unknown_attributes.value(
					 QStringLiteral("channel-extra")), QStringLiteral("y"));
		QCOMPARE(reread.modules[0].terminals[0].unknown_attributes.value(
					 QStringLiteral("terminal-extra")), QStringLiteral("t"));
		QCOMPARE(reread.devices[0].terminals[0].unknown_attributes.value(
					 QStringLiteral("device-terminal-extra")), QStringLiteral("u"));
		QCOMPARE(reread.modules[0].connections[0].unknown_attributes.value(
					 QStringLiteral("connection-extra")), QStringLiteral("z"));
		QCOMPARE(reread.modules[0].templates[0].unknown_attributes.value(
					 QStringLiteral("template-extra")), QStringLiteral("w"));

		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("catalog.qetplc"));
		error.clear();
		QVERIFY2(catalog.writeToFile(path, &error), qPrintable(error));
		QVERIFY(QFileInfo::exists(path));
		error.clear();
		const PlcCatalog loaded = PlcCatalog::readFromFile(path, &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QCOMPARE(loaded, catalog);

		error.clear();
		const PlcCatalog invalid = PlcCatalog::fromXml(QDomElement(), &error);
		QVERIFY(invalid.isNull());
		QVERIFY(!error.isEmpty());

		const QString bad_path = dir.filePath(QStringLiteral("bad.qetplc"));
		QVERIFY(writeTextFile(bad_path, QStringLiteral("<not-a-catalog/>")));
		error.clear();
		QVERIFY(PlcCatalog::readFromFile(bad_path, &error).isNull());
		QVERIFY(!error.isEmpty());

		QDomDocument old_document;
		QVERIFY(old_document.setContent(QStringLiteral(
			"<plc_catalog uuid=\"{99999999-9999-4999-8999-999999999999}\">"
			"<plc_module uuid=\"{aaaaaaaa-aaaa-4aaa-8aaa-aaaaaaaaaaaa}\" name=\"Old\"/>"
			"</plc_catalog>")));
		const PlcCatalog old = PlcCatalog::fromXml(old_document.documentElement());
		QVERIFY(!old.isNull());
		QCOMPARE(old.modules.size(), 1);
		QVERIFY(old.devices.isEmpty());
		QCOMPARE(old.modules.first().name, QStringLiteral("Old"));
		QVERIFY(old.modules.first().terminals.isEmpty());
		QVERIFY(old.modules.first().channels.isEmpty());
		QVERIFY(old.modules.first().connections.isEmpty());
		QVERIFY(old.modules.first().templates.isEmpty());

		QDomDocument repair_document;
		QVERIFY(repair_document.setContent(QStringLiteral(
			"<plc_catalog version=\"1\">"
			"<plc_module uuid=\"{bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb}\" name=\"A\"/>"
			"<plc_module uuid=\"{bbbbbbbb-bbbb-4bbb-8bbb-bbbbbbbbbbbb}\" name=\"B\"/>"
			"</plc_catalog>")));
		const PlcCatalog repaired =
				PlcCatalog::fromXml(repair_document.documentElement());
		QVERIFY(!repaired.isNull());
		QVERIFY(!repaired.uuid.isNull());
		QCOMPARE(repaired.modules.size(), 2);
		QVERIFY(!repaired.modules.at(0).uuid.isNull());
		QVERIFY(!repaired.modules.at(1).uuid.isNull());
		QVERIFY(repaired.modules.at(0).uuid != repaired.modules.at(1).uuid);
	}

	void copiedCatalogHasFreshUuids()
	{
		const PlcCatalog original = PlcCatalog::siemensS7Example();
		const PlcCatalog copy = original.copied();
		QVERIFY(copy.uuid != original.uuid);
		QCOMPARE(copy.name, original.name);
		QCOMPARE(copy.modules.size(), original.modules.size());
		QVERIFY(copy != original);
		for (int i = 0 ; i < original.modules.size() ; ++i) {
			const PlcCatalogModule &source = original.modules.at(i);
			const PlcCatalogModule &target = copy.modules.at(i);
			QVERIFY(target.uuid != source.uuid);
			QVERIFY(target.channels.first().uuid != source.channels.first().uuid);
			if (!source.terminals.isEmpty()) {
				QVERIFY(target.terminals.first().uuid != source.terminals.first().uuid);
				QVERIFY(target.channels.first().terminal_uuid
						!= source.channels.first().terminal_uuid);
				QCOMPARE(target.terminals.first().number, source.terminals.first().number);
			}
			QVERIFY(target.connections.first().uuid != source.connections.first().uuid);
			QVERIFY(target.templates.first().uuid != source.templates.first().uuid);
		}
		const PlcCatalogModule module_copy = original.modules.first().copied();
		QVERIFY(module_copy.uuid != original.modules.first().uuid);
		QVERIFY(module_copy.channels.first().uuid
				!= original.modules.first().channels.first().uuid);
	}

	void exampleCatalogFixture()
	{
		const QString fixture =
				QStringLiteral(QET_EXAMPLES_DIR "/plccatalogs/siemens-s7-1500-et200.qetplc");
		QVERIFY2(QFile::exists(fixture), qPrintable(fixture));
		QString error;
		const PlcCatalog from_file = PlcCatalog::readFromFile(fixture, &error);
		QVERIFY2(!from_file.isNull(), qPrintable(error));
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QCOMPARE(from_file, PlcCatalog::siemensS7Example());
	}

	void librarySaveLoadSearchImportExport()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString library_dir = dir.filePath(QStringLiteral("plccatalogs"));
		PlcCatalogLibrary library(library_dir);
		QCOMPARE(library.directory(), QDir(library_dir).absolutePath());
		QVERIFY(PlcCatalogLibrary::defaultDirectory().endsWith(
					QStringLiteral("/plccatalogs")));
		QStringList errors;
		QVERIFY(library.reload(&errors));
		QVERIFY(errors.isEmpty());
		QVERIFY(library.catalogs().isEmpty());
		QVERIFY(!QFileInfo::exists(library_dir));

		const PlcCatalog catalog = PlcCatalog::siemensS7Example();
		QString error;
		QVERIFY2(library.saveCatalog(catalog, &error), qPrintable(error));
		QVERIFY(QFileInfo::exists(library.pathOf(catalog.uuid)));
		QVERIFY(library.pathOf(catalog.uuid).endsWith(QStringLiteral(".qetplc")));
		QVERIFY(library.reload(&errors));
		QVERIFY2(errors.isEmpty(), qPrintable(errors.join(QStringLiteral("; "))));
		QCOMPARE(library.catalogs().size(), 1);
		QCOMPARE(library.catalogs().first(), catalog);
		QVERIFY(library.catalog(catalog.uuid));
		QCOMPARE(library.module(catalog.uuid, catalog.modules.first().uuid)->name,
				 catalog.modules.first().name);

		QList<PlcCatalogEntry> all = library.search();
		QCOMPARE(all.size(), 5);
		QCOMPARE(all.first().catalog_uuid, catalog.uuid);
		QCOMPARE(all.first().catalog_name, catalog.name);
		QCOMPARE(all.first().module.name, catalog.modules.first().name);
		QCOMPARE(library.search(QStringLiteral("sIeMeNs")).size(), 5);
		const QList<PlcCatalogEntry> analog =
				library.search(QStringLiteral("Analog channel"));
		QCOMPARE(analog.size(), 1);
		QCOMPARE(analog.first().module.name, QStringLiteral("AI 8xU/I/RTD"));
		const QList<PlcCatalogEntry> by_order =
				library.search(QStringLiteral("6ES7 531-7KF00"));
		QCOMPARE(by_order.size(), 1);
		QCOMPARE(by_order.first().module.type, QStringLiteral("SM 531"));
		QVERIFY(library.search(QStringLiteral("does-not-exist")).isEmpty());

		PlcCatalog modified = catalog;
		modified.comment = QStringLiteral("Updated");
		QVERIFY2(library.saveCatalog(modified, &error), qPrintable(error));
		QVERIFY(library.reload(&errors));
		QVERIFY(errors.isEmpty());
		QCOMPARE(library.catalogs().size(), 1);
		QCOMPARE(library.catalogs().first().comment, QStringLiteral("Updated"));

		PlcCatalog second = modified.copied();
		second.comment = QStringLiteral("Second catalog");
		QVERIFY2(library.saveCatalog(second, &error), qPrintable(error));
		QVERIFY(library.pathOf(second.uuid) != library.pathOf(modified.uuid));
		QVERIFY(library.reload(&errors));
		QVERIFY(errors.isEmpty());
		QCOMPARE(library.catalogs().size(), 2);
		QCOMPARE(library.search().size(), 10);

		const QString exported = dir.filePath(QStringLiteral("exported.qetplc"));
		QVERIFY2(library.exportCatalog(modified.uuid, exported, &error), qPrintable(error));
		const PlcCatalog exported_catalog = PlcCatalog::readFromFile(exported, &error);
		QCOMPARE(exported_catalog, modified);
		QVERIFY(!library.exportCatalog(QUuid::createUuid(), exported, &error));
		QVERIFY(!error.isEmpty());

		PlcCatalogLibrary other_library(dir.filePath(QStringLiteral("otherlib")));
		error.clear();
		QVERIFY2(other_library.importCatalog(exported, &error), qPrintable(error));
		QCOMPARE(other_library.catalogs().size(), 1);
		QVERIFY(other_library.reload(&errors));
		QVERIFY(errors.isEmpty());
		QCOMPARE(other_library.catalogs().first(), modified);
		error.clear();
		QVERIFY(!other_library.importCatalog(exported, &error));
		QVERIFY(!error.isEmpty());

		const QString bad_path = dir.filePath(QStringLiteral("bad.qetplc"));
		QVERIFY(writeTextFile(bad_path, QStringLiteral("not xml")));
		error.clear();
		QVERIFY(!other_library.importCatalog(bad_path, &error));
		QVERIFY(!error.isEmpty());
		QCOMPARE(other_library.catalogs().size(), 1);

		QVERIFY(writeTextFile(QDir(library_dir).filePath(QStringLiteral("broken.qetplc")),
							  QStringLiteral("<broken/>")));
		errors.clear();
		QVERIFY(library.reload(&errors));
		QCOMPARE(library.catalogs().size(), 2);
		QCOMPARE(errors.size(), 1);
		QVERIFY(errors.first().contains(QStringLiteral("broken.qetplc")));
	}

	void projectStoresCatalogSnapshot_data()
	{
		QTest::addColumn<QString>("file");
		QTest::newRow(".qet") << QStringLiteral("catalog-snapshot.qet");
		QTest::newRow(".qetdb") << QStringLiteral("catalog-snapshot.qetdb");
	}

	void projectStoresCatalogSnapshot()
	{
		QFETCH(QString, file);
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const PlcCatalog catalog = PlcCatalog::siemensS7Example();
		const PlcCatalogModule *catalog_module =
				catalog.moduleByOrderNumber(QStringLiteral("6ES7 521-1BH00-0AB0"));
		QVERIFY(catalog_module);
		PlcModule module = catalog.instantiateModule(catalog_module->uuid);
		module.position = QStringLiteral("9");

		const QString path = dir.filePath(file);
		{
			QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
			QCOMPARE(project.state(), QETProject::Ok);
			PlcManager model = project.plcManager();
			model.stations.first().devices.first().modules.append(module);
			project.setPlcManager(model);
			project.setFilePath(path);
			const QETResult written = project.write();
			QVERIFY2(written.isOk(), qPrintable(written.errorMessage()));
		}

		QETProject reopened(path);
		QCOMPARE(reopened.state(), QETProject::Ok);
		const PlcModule *stored = reopened.plcManager().module(module.uuid);
		QVERIFY(stored);
		QCOMPARE(stored->catalog_uuid, catalog.uuid);
		QCOMPARE(stored->catalog_module_uuid, catalog_module->uuid);
		QVERIFY(stored->catalog_version.has_value());
		QCOMPARE(*stored->catalog_version, catalog.version);
		QCOMPARE(stored->catalog_name, catalog.name);
		QCOMPARE(stored->terminals.size(), 20);
		QCOMPARE(stored->channels.size(), 16);
		QVERIFY(!stored->channels.first().terminal_uuid.isNull());
		QVERIFY(catalog_module->differences(*stored).isEmpty());

		reopened.dataBase()->updateDB();
		QString error;
		QSqlQuery query = reopened.dataBase()->newQuery(
					QStringLiteral("SELECT catalog_uuid, catalog_module_uuid, catalog_version, "
								   "catalog_name FROM qet_plc_modules WHERE module_uuid = '%1'")
							.arg(module.uuid.toString()), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(query.next());
		QCOMPARE(query.value(0).toString(), catalog.uuid.toString());
		QCOMPARE(query.value(1).toString(), catalog_module->uuid.toString());
		QCOMPARE(query.value(2).toInt(), catalog.version);
		QCOMPARE(query.value(3).toString(), catalog.name);

		QSqlQuery terminals = reopened.dataBase()->newQuery(
					QStringLiteral("SELECT terminal_uuid, owner_kind, owner_uuid, number, name, kind "
								   "FROM qet_plc_terminals WHERE owner_uuid = '%1' "
								   "ORDER BY CAST(number AS INTEGER)")
							.arg(module.uuid.toString()), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		int terminal_rows = 0;
		while (terminals.next()) {
			++terminal_rows;
			QCOMPARE(terminals.value(1).toString(), QStringLiteral("module"));
			QCOMPARE(terminals.value(2).toString(), module.uuid.toString());
		}
		QCOMPARE(terminal_rows, 20);

		QSqlQuery channel_terminal = reopened.dataBase()->newQuery(
					QStringLiteral("SELECT terminal_uuid, terminal_connector, terminal_number, "
								   "terminal_name, terminal_kind "
								   "FROM qet_plc_channels WHERE channel_uuid = '%1'")
							.arg(module.channels.first().uuid.toString()), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QVERIFY(channel_terminal.next());
		QCOMPARE(channel_terminal.value(0).toString(),
				 module.channels.first().terminal_uuid.toString());
		QCOMPARE(channel_terminal.value(1).toString(), QString());
		QCOMPARE(channel_terminal.value(2).toString(), QStringLiteral("1"));
		QCOMPARE(channel_terminal.value(3).toString(), QStringLiteral("DI"));
		QCOMPARE(channel_terminal.value(4).toString(), QStringLiteral("io"));
		QVERIFY(!channel_terminal.next());
	}
};

QET_APP_TEST_MAIN(tst_plccatalog)
#include "tst_plccatalog.moc"
