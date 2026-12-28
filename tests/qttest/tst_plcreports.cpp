// SPDX-License-Identifier: GPL-2.0-or-later
/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "factory/qetgraphicstablefactory.h"
#include "factory/ui/addtabledialog.h"
#include "plcmanager/PlcDisplayTemplate.h"
#include "plcmanager/PlcEditService.h"
#include "plcmanager/PlcIoImport.h"
#include "plcmanager/PlcReports.h"
#include "plcmanager/ui/PlcReportQueryWidget.h"
#include "plcmanager/ui/PlcReportsDialog.h"
#include "qetapptest.h"
#include "qetgraphicsitem/ViewItem/projectdbmodel.h"
#include "qetgraphicsitem/ViewItem/qetgraphicstableitem.h"
#include "qetproject.h"
#include "titleblockproperties.h"

#include <QFile>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

namespace {

PlcChannel makeChannel(int number, const QString &tag, const QString &address)
{
	PlcChannel channel;
	channel.uuid = QUuid::createUuid();
	channel.number = number;
	channel.io_type = QStringLiteral("input");
	channel.signal_kind = QStringLiteral("digital");
	channel.data_type = QStringLiteral("bool");
	channel.address = address;
	channel.address_offset = number;
	channel.address_length = 1;
	channel.tag = tag;
	channel.function_text = QStringLiteral("Function ") + tag;
	channel.comment = QStringLiteral("Comment ") + tag;
	return channel;
}

struct ReportFixture
{
	QETProject project;
	Diagram *overview = nullptr;
	Diagram *channels = nullptr;
	PlcStation station;
	PlcDevice cpu;
	PlcModule module;
	PlcModule second_module;
	PlcChannel first_channel;
	PlcChannel second_channel;
	QUuid overview_placement;
	QUuid channel_placement;

	bool build()
	{
		overview = project.addNewDiagram();
		channels = project.addNewDiagram();
		if (!overview || !channels)
			return false;
		TitleBlockProperties tb = overview->border_and_titleblock.exportTitleBlock();
		tb.folio = QStringLiteral("10");
		tb.plant = QStringLiteral("FACTORY");
		tb.locmach = QStringLiteral("CP1");
		overview->border_and_titleblock.importTitleBlock(tb);
		tb = channels->border_and_titleblock.exportTitleBlock();
		tb.folio = QStringLiteral("20");
		tb.plant = QStringLiteral("FACTORY");
		tb.locmach = QStringLiteral("CP1");
		channels->border_and_titleblock.importTitleBlock(tb);

		station.uuid = QUuid::createUuid();
		station.name = QStringLiteral("Station_A");
		station.plant = QStringLiteral("=FACTORY");
		station.location = QStringLiteral("+CP1");

		cpu.uuid = QUuid::createUuid();
		cpu.kind = QStringLiteral("cpu");
		cpu.name = QStringLiteral("-K1");
		cpu.label = QStringLiteral("-K1");
		cpu.manufacturer = QStringLiteral("Siemens");
		cpu.type = QStringLiteral("CPU 1516-3");
		cpu.order_number = QStringLiteral("6ES7 516-3AN00-0AB0");

		module.uuid = QUuid::createUuid();
		module.name = QStringLiteral("DI 16x24VDC");
		module.position = QStringLiteral("1");
		module.manufacturer = QStringLiteral("Siemens");
		module.type = QStringLiteral("SM 521");
		module.order_number = QStringLiteral("6ES7 521-1BH00-0AB0");
		module.catalog_name = QStringLiteral("Siemens SM 521");
		first_channel = makeChannel(0, QStringLiteral("Start_PB"), QStringLiteral("%I0.0"));
		second_channel = makeChannel(1, QStringLiteral("Stop_PB"), QStringLiteral("%I0.1"));
		module.channels = {first_channel, second_channel};
		PlcTerminal terminal;
		terminal.uuid = QUuid::createUuid();
		terminal.connector = QStringLiteral("X1");
		terminal.number = QStringLiteral("1");
		terminal.name = QStringLiteral("DI0");
		terminal.kind = QStringLiteral("io");
		module.terminals = {terminal};
		module.channels.first().terminal_uuid = terminal.uuid;

		PlcTerminalRef terminal_ref;
		terminal_ref.uuid = QUuid::createUuid();
		terminal_ref.channel_uuid = first_channel.uuid;
		terminal_ref.role = QStringLiteral("marshalling");
		terminal_ref.comment = QStringLiteral("X1:1");

		cpu.modules = {module};
		station.devices = {cpu};

		PlcManager manager;
		manager.stations = {station};
		PlcTargetRef target;
		target.uuid = QUuid::createUuid();
		target.channel_uuid = first_channel.uuid;
		target.role = QStringLiteral("field_device");
		target.comment = QStringLiteral("Motor_M1");
		manager.target_refs = {target};
		manager.terminal_refs = {terminal_ref};
		project.setPlcManager(manager);

		QString error;
		overview_placement = PlcEditService::placeDisplay(&project, module.uuid,
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("module_card")),
				overview, QPointF(100.0, 100.0), &error);
		if (overview_placement.isNull())
			return false;
		channel_placement = PlcEditService::placeDisplay(&project, first_channel.uuid,
				PlcDisplayTemplate::builtInTemplate(QStringLiteral("channel_exploded")),
				channels, QPointF(100.0, 100.0), &error);
		return !channel_placement.isNull();
	}
};

QString cell(const PlcReports::Table &table, int row, const QString &key)
{
	const int column = table.column_keys.indexOf(key);
	if (row < 0 || row >= table.rows.size() || column < 0)
		return QString();
	return table.rows.at(row).value(column);
}

} // namespace

class tst_plcreports : public QObject
{
	Q_OBJECT

private slots:
	void reportsUseTheNewModelViews()
	{
		ReportFixture fixture;
		QVERIFY(fixture.build());
		fixture.project.dataBase()->updateDB();

		QCOMPARE(PlcReports::reportIds(),
				 QStringList({QStringLiteral("io"), QStringLiteral("modules"),
							  QStringLiteral("addresses"), QStringLiteral("crossref"),
							  QStringLiteral("terminals"), QStringLiteral("marshalling"),
							  QStringLiteral("parts"), QStringLiteral("open"),
							  QStringLiteral("overview")}));

		const PlcReports::Table io = PlcReports::read(&fixture.project, QStringLiteral("io"),
				QStringList({QStringLiteral("station_name"), QStringLiteral("device_name"),
							 QStringLiteral("module_name"), QStringLiteral("channel_number"),
							 QStringLiteral("address"), QStringLiteral("tag"),
							 QStringLiteral("terminal_name"), QStringLiteral("placement_folios"),
							 QStringLiteral("placement_xrefs"), QStringLiteral("overview_folios"),
							 QStringLiteral("overview_xrefs"), QStringLiteral("field_device")}));
		QVERIFY2(io.error.isEmpty(), qPrintable(io.error));
		QCOMPARE(io.rows.size(), 2);
		QCOMPARE(io.headers.first(), QStringLiteral("Station"));
		QCOMPARE(cell(io, 0, QStringLiteral("channel_number")), QStringLiteral("0"));
		QCOMPARE(cell(io, 0, QStringLiteral("station_name")), QStringLiteral("Station_A"));
		QCOMPARE(cell(io, 0, QStringLiteral("device_name")), QStringLiteral("-K1"));
		QCOMPARE(cell(io, 0, QStringLiteral("module_name")), QStringLiteral("DI 16x24VDC"));
		QCOMPARE(cell(io, 0, QStringLiteral("terminal_name")), QStringLiteral("DI0"));
		QVERIFY2(!cell(io, 0, QStringLiteral("placement_folios")).isEmpty(),
				 "placed channel has no folio in the I/O list");
		QVERIFY2(cell(io, 0, QStringLiteral("placement_folios")).contains(QStringLiteral("20")),
				 qPrintable(cell(io, 0, QStringLiteral("placement_folios"))));
		QVERIFY2(!cell(io, 0, QStringLiteral("placement_xrefs")).isEmpty(),
				 "placed channel has no cross reference");
		QVERIFY2(cell(io, 0, QStringLiteral("overview_folios")).contains(QStringLiteral("10")),
				 qPrintable(cell(io, 0, QStringLiteral("overview_folios"))));
		QVERIFY2(!cell(io, 0, QStringLiteral("overview_xrefs")).isEmpty(),
				 "placed channel has no overview cross reference");
		QCOMPARE(cell(io, 0, QStringLiteral("field_device")), QStringLiteral("Motor_M1"));
		QCOMPARE(cell(io, 1, QStringLiteral("channel_number")), QStringLiteral("1"));
		QCOMPARE(cell(io, 1, QStringLiteral("tag")), QStringLiteral("Stop_PB"));
		QCOMPARE(cell(io, 1, QStringLiteral("placement_folios")), QString());

		const PlcReports::Table modules = PlcReports::read(&fixture.project,
				QStringLiteral("modules"),
				QStringList({QStringLiteral("module_name"), QStringLiteral("channel_count"),
							 QStringLiteral("addressed_count"), QStringLiteral("tagged_count"),
							 QStringLiteral("placed_count"), QStringLiteral("free_count"),
							 QStringLiteral("module_placement_folios")}));
		QVERIFY2(modules.error.isEmpty(), qPrintable(modules.error));
		QCOMPARE(modules.rows.size(), 1);
		QCOMPARE(cell(modules, 0, QStringLiteral("module_name")), QStringLiteral("DI 16x24VDC"));
		QCOMPARE(cell(modules, 0, QStringLiteral("channel_count")), QStringLiteral("2"));
		QCOMPARE(cell(modules, 0, QStringLiteral("addressed_count")), QStringLiteral("2"));
		QCOMPARE(cell(modules, 0, QStringLiteral("tagged_count")), QStringLiteral("2"));
		QCOMPARE(cell(modules, 0, QStringLiteral("placed_count")), QStringLiteral("1"));
		QCOMPARE(cell(modules, 0, QStringLiteral("free_count")), QStringLiteral("0"));
		QVERIFY(cell(modules, 0, QStringLiteral("module_placement_folios")).contains(QStringLiteral("10")));

		const PlcReports::Table addresses = PlcReports::read(&fixture.project,
				QStringLiteral("addresses"),
				QStringList({QStringLiteral("channel_number"), QStringLiteral("address"),
							 QStringLiteral("address_offset"), QStringLiteral("duplicate_count"),
							 QStringLiteral("missing_address"), QStringLiteral("gap_before")}));
		QVERIFY2(addresses.error.isEmpty(), qPrintable(addresses.error));
		QCOMPARE(addresses.rows.size(), 2);
		QCOMPARE(cell(addresses, 0, QStringLiteral("address")), QStringLiteral("%I0.0"));
		QCOMPARE(cell(addresses, 1, QStringLiteral("address")), QStringLiteral("%I0.1"));
		QCOMPARE(cell(addresses, 0, QStringLiteral("duplicate_count")), QStringLiteral("1"));
		QCOMPARE(cell(addresses, 0, QStringLiteral("missing_address")), QStringLiteral("0"));
		QCOMPARE(cell(addresses, 1, QStringLiteral("gap_before")), QStringLiteral("0"));

		const PlcReports::Table xref = PlcReports::read(&fixture.project,
				QStringLiteral("crossref"),
				QStringList({QStringLiteral("tag"), QStringLiteral("placement_folios"),
							 QStringLiteral("overview_folios"), QStringLiteral("field_device")}));
		QVERIFY2(xref.error.isEmpty(), qPrintable(xref.error));
		QCOMPARE(xref.rows.size(), 2);
		QCOMPARE(cell(xref, 0, QStringLiteral("tag")), QStringLiteral("Start_PB"));
		QCOMPARE(cell(xref, 0, QStringLiteral("field_device")), QStringLiteral("Motor_M1"));
		QVERIFY(cell(xref, 0, QStringLiteral("overview_folios")).contains(QStringLiteral("10")));

		const PlcReports::Table terminals = PlcReports::read(&fixture.project,
				QStringLiteral("terminals"),
				QStringList({QStringLiteral("channel_number"), QStringLiteral("terminal_designation"),
							 QStringLiteral("terminal_ref_count"), QStringLiteral("external_terminal_refs")}));
		QVERIFY2(terminals.error.isEmpty(), qPrintable(terminals.error));
		QCOMPARE(terminals.rows.size(), 2);
		QCOMPARE(cell(terminals, 0, QStringLiteral("terminal_designation")), QStringLiteral("X1:1"));
		QCOMPARE(cell(terminals, 0, QStringLiteral("terminal_ref_count")), QStringLiteral("1"));
		QCOMPARE(cell(terminals, 0, QStringLiteral("external_terminal_refs")), QStringLiteral("X1:1"));

		const PlcReports::Table parts = PlcReports::read(&fixture.project,
				QStringLiteral("parts"),
				QStringList({QStringLiteral("kind"), QStringLiteral("type"),
							 QStringLiteral("order_number"), QStringLiteral("quantity")}));
		QVERIFY2(parts.error.isEmpty(), qPrintable(parts.error));
		QCOMPARE(parts.rows.size(), 2);
		QCOMPARE(cell(parts, 0, QStringLiteral("kind")), QStringLiteral("device"));
		QCOMPARE(cell(parts, 0, QStringLiteral("quantity")), QStringLiteral("1"));
		QCOMPARE(cell(parts, 1, QStringLiteral("kind")), QStringLiteral("module"));

		const PlcReports::Table open = PlcReports::read(&fixture.project,
				QStringLiteral("open"),
				QStringList({QStringLiteral("kind"), QStringLiteral("object_type"),
							 QStringLiteral("channel_number"), QStringLiteral("detail")}));
		QVERIFY2(open.error.isEmpty(), qPrintable(open.error));
		QCOMPARE(open.rows.size(), 1);
		QCOMPARE(cell(open, 0, QStringLiteral("kind")), QStringLiteral("UnplacedChannel"));
		QCOMPARE(cell(open, 0, QStringLiteral("channel_number")), QStringLiteral("1"));

		const PlcReports::Table overview = PlcReports::read(&fixture.project,
				QStringLiteral("overview"),
				QStringList({QStringLiteral("device_name"), QStringLiteral("module_name"),
							 QStringLiteral("channel_count"), QStringLiteral("placed_count"),
							 QStringLiteral("device_channel_count")}));
		QVERIFY2(overview.error.isEmpty(), qPrintable(overview.error));
		QCOMPARE(overview.rows.size(), 1);
		QCOMPARE(cell(overview, 0, QStringLiteral("channel_count")), QStringLiteral("2"));
		QCOMPARE(cell(overview, 0, QStringLiteral("placed_count")), QStringLiteral("1"));
		QCOMPARE(cell(overview, 0, QStringLiteral("device_channel_count")), QStringLiteral("2"));
	}

	void stationFilterColumnsProfilesAndExports()
	{
		ReportFixture fixture;
		QVERIFY(fixture.build());
		PlcStation other;
		other.uuid = QUuid::createUuid();
		other.name = QStringLiteral("Station_B");
		PlcDevice other_device;
		other_device.uuid = QUuid::createUuid();
		other_device.name = QStringLiteral("-K2");
		PlcModule other_module;
		other_module.uuid = QUuid::createUuid();
		other_module.name = QStringLiteral("DO 8x24VDC");
		other_module.position = QStringLiteral("2");
		other_module.channels = {makeChannel(0, QStringLiteral("Lamp"),
											 QStringLiteral("%Q0.0"))};
		other_device.modules = {other_module};
		other.devices = {other_device};
		PlcManager manager = fixture.project.plcManager();
		manager.stations << other;
		fixture.project.setPlcManager(manager);

		const PlcReports::Table all = PlcReports::read(&fixture.project,
				QStringLiteral("io"), {QStringLiteral("station_name"), QStringLiteral("tag")});
		QVERIFY2(all.error.isEmpty(), qPrintable(all.error));
		QCOMPARE(all.rows.size(), 3);
		QCOMPARE(all.headers, QStringList({QStringLiteral("Station"), QStringLiteral("Tag")}));

		const PlcReports::Table filtered = PlcReports::read(&fixture.project,
				QStringLiteral("io"), {QStringLiteral("station_name"), QStringLiteral("tag")},
				other.uuid);
		QCOMPARE(filtered.rows.size(), 1);
		QCOMPARE(cell(filtered, 0, QStringLiteral("station_name")), QStringLiteral("Station_B"));
		QCOMPARE(cell(filtered, 0, QStringLiteral("tag")), QStringLiteral("Lamp"));

		const QString sql = PlcReports::sql(QStringLiteral("io"),
				{QStringLiteral("tag"), QStringLiteral("address")});
		QVERIFY(sql.startsWith(QStringLiteral("SELECT tag, address FROM qet_plc_report_io")));
		QVERIFY(sql.contains(QStringLiteral("ORDER BY")));

		QString error;
		QVERIFY(PlcReports::saveProfile(QStringLiteral("io"),
				QStringLiteral("compact"),
				{QStringLiteral("tag"), QStringLiteral("address")}, &error));
		QVERIFY2(PlcReports::profileNames(QStringLiteral("io")).contains(QStringLiteral("compact")),
				 qPrintable(error));
		QStringList columns;
		QVERIFY2(PlcReports::loadProfile(QStringLiteral("io"), QStringLiteral("compact"),
										 &columns, &error), qPrintable(error));
		QCOMPARE(columns, QStringList({QStringLiteral("tag"), QStringLiteral("address")}));
		QVERIFY(PlcReports::removeProfile(QStringLiteral("io"),
										  QStringLiteral("compact"), &error));
		QVERIFY(!PlcReports::profileNames(QStringLiteral("io")).contains(QStringLiteral("compact")));

		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const PlcReports::Table compact = PlcReports::read(&fixture.project,
				QStringLiteral("io"), columns);
		const QString csv_path = dir.filePath(QStringLiteral("io.csv"));
		QVERIFY2(PlcReports::writeCsv(compact, csv_path, &error), qPrintable(error));
		QFile csv(csv_path);
		QVERIFY(csv.open(QIODevice::ReadOnly));
		const QByteArray csv_data = csv.readAll();
		QVERIFY(csv_data.startsWith("Tag;Address\n"));
		QVERIFY(csv_data.contains("Start_PB;%I0.0\n"));
		QVERIFY(csv_data.contains("Lamp;%Q0.0\n"));

		const QString xlsx_path = dir.filePath(QStringLiteral("io.xlsx"));
		QVERIFY2(PlcReports::writeFile(compact, QStringLiteral("io"), xlsx_path,
									   QString(), &error), qPrintable(error));
		PlcTableData read_back;
		QVERIFY2(PlcIoImport::readXlsxFile(xlsx_path, QString(), &read_back, &error),
				 qPrintable(error));
		QCOMPARE(read_back.headers, compact.headers);
		QCOMPARE(read_back.rows.size(), 3);
		QCOMPARE(read_back.rows.first().value(0), QStringLiteral("Start_PB"));
		QCOMPARE(read_back.rows.first().value(1), QStringLiteral("%I0.0"));

		const QString pdf_path = dir.filePath(QStringLiteral("io.pdf"));
		QVERIFY2(PlcReports::writeFile(compact, QStringLiteral("io"), pdf_path,
									   QStringLiteral("Test project"), &error),
				 qPrintable(error));
		QVERIFY(QFileInfo(pdf_path).size() > 0);
	}

	void reportModelAndDialog()
	{
		ReportFixture fixture;
		QVERIFY(fixture.build());
		auto *widget = new PlcReportQueryWidget(QStringLiteral("io"));
		QVERIFY(widget->selectedKeys().contains(QStringLiteral("station_name")));
		QVERIFY(widget->selectedKeys().contains(QStringLiteral("address")));
		widget->setFields({QStringLiteral("tag"), QStringLiteral("address")});
		AddTableDialog dialog(widget);
		dialog.setTableName(QStringLiteral("PLC I/O"));
		dialog.setAdjustTableToFolio(false);
		dialog.setAddNewTableToNewDiagram(false);
		QetGraphicsTableFactory::create(fixture.overview, &dialog);
		QetGraphicsTableItem *table = nullptr;
		for (QGraphicsItem *item : fixture.overview->items()) {
			if (auto *candidate = qgraphicsitem_cast<QetGraphicsTableItem *>(item)) {
				table = candidate;
				break;
			}
		}
		QVERIFY(table);
		auto *model = qobject_cast<ProjectDBModel *>(table->model());
		QVERIFY(model);
		QCOMPARE(model->identifier(), QStringLiteral("plc_report_io"));
		QCOMPARE(model->rowCount(), 2);
		QCOMPARE(model->columnCount(), 2);
		QCOMPARE(model->headerData(0, Qt::Horizontal).toString(), QStringLiteral("Tag"));
		QCOMPARE(model->headerData(1, Qt::Horizontal).toString(), QStringLiteral("Address"));
		QCOMPARE(model->data(model->index(0, 0)).toString(), QStringLiteral("Start_PB"));
		QCOMPARE(model->data(model->index(0, 1)).toString(), QStringLiteral("%I0.0"));

		PlcReportsDialog reports(&fixture.project);
		reports.setReport(QStringLiteral("io"));
		QVERIFY2(reports.refresh(), qPrintable(reports.table().error));
		auto *table_widget = reports.findChild<QTableWidget *>(
				QStringLiteral("plc_reports_table"));
		QVERIFY(table_widget);
		QCOMPARE(table_widget->rowCount(), 2);
		reports.setColumns({QStringLiteral("tag")});
		QCOMPARE(reports.table().headers, QStringList({QStringLiteral("Tag")}));
		QCOMPARE(table_widget->columnCount(), 1);
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("dialog.csv"));
		QVERIFY(reports.exportCsv(path));
		QVERIFY(QFileInfo(path).size() > 0);
		QCOMPARE(PlcReports::modelIdentifier(QStringLiteral("io")),
				 QStringLiteral("plc_report_io"));
		QCOMPARE(PlcReports::reportIdFromModelIdentifier(QStringLiteral("plc_report_io")),
				 QStringLiteral("io"));
		QCOMPARE(PlcReports::reportIdFromModelIdentifier(QStringLiteral("device_list")),
				 QString());
	}
};

QET_APP_TEST_MAIN(tst_plcreports)
#include "tst_plcreports.moc"
