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
#include "cli_export.h"
#include "plcmanager/PlcExports.h"
#include "plcmanager/PlcIoImport.h"
#include "plcmanager/PlcReports.h"
#include "qetapptest.h"
#include "qetproject.h"
#include "qetresult.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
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

PlcManager managerWithTwoStations()
{
	PlcManager manager;
	PlcStation station;
	station.uuid = QUuid::createUuid();
	station.name = QStringLiteral("Station_A");
	station.plant = QStringLiteral("=FACTORY");
	station.location = QStringLiteral("+CP1");
	PlcDevice cpu;
	cpu.uuid = QUuid::createUuid();
	cpu.kind = QStringLiteral("cpu");
	cpu.name = QStringLiteral("-K1");
	cpu.label = QStringLiteral("-K1");
	cpu.manufacturer = QStringLiteral("Siemens");
	cpu.type = QStringLiteral("CPU 1516-3");
	cpu.order_number = QStringLiteral("6ES7 516-3AN00-0AB0");
	PlcModule module;
	module.uuid = QUuid::createUuid();
	module.name = QStringLiteral("DI 16x24VDC");
	module.position = QStringLiteral("1");
	module.manufacturer = QStringLiteral("Siemens");
	module.type = QStringLiteral("SM 521");
	module.order_number = QStringLiteral("6ES7 521-1BH00-0AB0");
	module.catalog_name = QStringLiteral("Siemens SM 521");
	module.channels = {makeChannel(0, QStringLiteral("Start_PB"), QStringLiteral("%I0.0")),
					   makeChannel(1, QStringLiteral("Stop_PB"), QStringLiteral("%I0.1"))};
	cpu.modules = {module};
	station.devices = {cpu};
	manager.stations = {station};

	PlcStation other;
	other.uuid = QUuid::createUuid();
	other.name = QStringLiteral("Station_B");
	other.plant = QStringLiteral("=FACTORY");
	other.location = QStringLiteral("+CP2");
	PlcDevice other_cpu;
	other_cpu.uuid = QUuid::createUuid();
	other_cpu.name = QStringLiteral("-K2");
	other_cpu.label = QStringLiteral("-K2");
	PlcModule other_module;
	other_module.uuid = QUuid::createUuid();
	other_module.name = QStringLiteral("DO 8x24VDC");
	other_module.position = QStringLiteral("2");
	other_module.type = QStringLiteral("SM 522");
	other_module.order_number = QStringLiteral("6ES7 522-1BH00-0AB0");
	PlcChannel output = makeChannel(0, QStringLiteral("Lamp"), QStringLiteral("%Q0.0"));
	output.io_type = QStringLiteral("output");
	other_module.channels = {output};
	other_cpu.modules = {other_module};
	other.devices = {other_cpu};
	manager.stations << other;
	return manager;
}

QString cell(const PlcReports::Table &table, int row, const QString &key)
{
	const int column = table.column_keys.indexOf(key);
	if (row < 0 || row >= table.rows.size() || column < 0)
		return QString();
	return table.rows.at(row).value(column);
}

} // namespace

class tst_plcexports : public QObject
{
	Q_OBJECT

private slots:
	void mappingTablesFollowTheModel()
	{
		QETProject project;
		project.addNewDiagram();
		project.setPlcManager(managerWithTwoStations());
		project.dataBase()->updateDB();

		QCOMPARE(PlcExports::mappingFormats().size(), 2);
		QVERIFY(PlcExports::hasMappingFormat(QStringLiteral("tia")));
		QVERIFY(PlcExports::hasMappingFormat(QStringLiteral("Generic")));
		QVERIFY(!PlcExports::hasMappingFormat(QStringLiteral("unknown")));

		QString error;
		const PlcReports::Table tia = PlcExports::mappingTable(
					&project, QStringLiteral("tia"), QUuid(), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QCOMPARE(tia.rows.size(), 3);
		QCOMPARE(tia.headers,
				 QStringList({QStringLiteral("Name"), QStringLiteral("Path"),
							  QStringLiteral("Data type"), QStringLiteral("Address"),
							  QStringLiteral("Comment"), QStringLiteral("HMI visible"),
							  QStringLiteral("HMI accessible"),
							  QStringLiteral("HMI writeable")}));
		QCOMPARE(cell(tia, 0, QStringLiteral("name")), QStringLiteral("Start_PB"));
		QCOMPARE(cell(tia, 0, QStringLiteral("path")),
				 QStringLiteral("Station_A/-K1/DI 16x24VDC"));
		QCOMPARE(cell(tia, 0, QStringLiteral("data_type")), QStringLiteral("Bool"));
		QCOMPARE(cell(tia, 0, QStringLiteral("address")), QStringLiteral("%I0.0"));
		QCOMPARE(cell(tia, 0, QStringLiteral("comment")),
				 QStringLiteral("Function Start_PB - Comment Start_PB"));
		QCOMPARE(cell(tia, 0, QStringLiteral("hmi_visible")), QStringLiteral("True"));

		const QUuid station_b = project.plcManager().stations.last().uuid;
		const PlcReports::Table filtered = PlcExports::mappingTable(
					&project, QStringLiteral("generic"), station_b, &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
		QCOMPARE(filtered.rows.size(), 1);
		QCOMPARE(cell(filtered, 0, QStringLiteral("station_name")),
				 QStringLiteral("Station_B"));
		QCOMPARE(cell(filtered, 0, QStringLiteral("tag")), QStringLiteral("Lamp"));
		QCOMPARE(cell(filtered, 0, QStringLiteral("address")), QStringLiteral("%Q0.0"));
		QCOMPARE(cell(filtered, 0, QStringLiteral("io_type")), QStringLiteral("output"));
		QVERIFY(filtered.headers.contains(QStringLiteral("Field device")));

		QCOMPARE(PlcExports::mappingTable(&project, QStringLiteral("bad"),
										 QUuid(), &error).rows.size(), 0);
		QVERIFY(!error.isEmpty());
	}

	void cliExportsReportsAndMapping()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		QETProject project;
		project.addNewDiagram();
		project.setPlcManager(managerWithTwoStations());
		const QString project_path = dir.filePath(QStringLiteral("plc-export.qet"));
		project.setFilePath(project_path);
		QVERIFY(project.write().isOk());

		QString error;
		const QString report_csv = dir.filePath(QStringLiteral("io.csv"));
		QCOMPARE(CLIExport::run({QStringLiteral("--export-plc-report"),
								 project_path, report_csv, QStringLiteral("io"),
								 QStringLiteral("--columns"),
								 QStringLiteral("station_name,tag,address")}), 0);
		QFile csv(report_csv);
		QVERIFY(csv.open(QIODevice::ReadOnly));
		const QList<QByteArray> lines = csv.readAll().split('\n');
		QCOMPARE(lines.value(0), QByteArray("Station;Tag;Address"));
		QCOMPARE(lines.value(1), QByteArray("Station_A;Start_PB;%I0.0"));
		QCOMPARE(lines.value(2), QByteArray("Station_A;Stop_PB;%I0.1"));
		QCOMPARE(lines.value(3), QByteArray("Station_B;Lamp;%Q0.0"));
		QVERIFY(lines.value(4).isEmpty());

		const QString station_csv = dir.filePath(QStringLiteral("station-b.csv"));
		QCOMPARE(CLIExport::run({QStringLiteral("--export-plc-report"),
								 project_path, station_csv, QStringLiteral("io"),
								 QStringLiteral("--station"),
								 QStringLiteral("Station_B"),
								 QStringLiteral("--columns"),
								 QStringLiteral("tag")}), 0);
		QFile station_file(station_csv);
		QVERIFY(station_file.open(QIODevice::ReadOnly));
		QCOMPARE(station_file.readAll(), QByteArray("Tag\nLamp\n"));

		const QString pdf_path = dir.filePath(QStringLiteral("modules.pdf"));
		QCOMPARE(CLIExport::run({QStringLiteral("--export-plc-report"),
								 project_path, pdf_path,
								 QStringLiteral("modules")}), 0);
		QVERIFY(QFileInfo(pdf_path).size() > 0);

		const QString tia_xlsx = dir.filePath(QStringLiteral("tia.xlsx"));
		QCOMPARE(CLIExport::run({QStringLiteral("--export-plc-mapping"),
								 project_path, tia_xlsx, QStringLiteral("tia"),
								 QStringLiteral("--station"),
								 QStringLiteral("Station_A")}), 0);
		PlcTableData read_back;
		QVERIFY2(PlcIoImport::readXlsxFile(tia_xlsx, QString(), &read_back, &error),
				 qPrintable(error));
		QCOMPARE(read_back.headers.value(0), QStringLiteral("Name"));
		QCOMPARE(read_back.rows.size(), 2);
		QCOMPARE(read_back.rows.first().value(0), QStringLiteral("Start_PB"));

		const QString mapping_json = dir.filePath(QStringLiteral("mapping.json"));
		QCOMPARE(CLIExport::run({QStringLiteral("--export-plc-mapping"),
								 project_path, mapping_json,
								 QStringLiteral("generic")}), 0);
		QFile json_file(mapping_json);
		QVERIFY(json_file.open(QIODevice::ReadOnly));
		const QJsonArray array = QJsonDocument::fromJson(json_file.readAll()).array();
		QCOMPARE(array.size(), 3);
		const QJsonObject first = array.first().toObject();
		QCOMPARE(first.value(QStringLiteral("station_name")).toString(),
				 QStringLiteral("Station_A"));
		QCOMPARE(first.value(QStringLiteral("tag")).toString(), QStringLiteral("Start_PB"));
		QCOMPARE(first.value(QStringLiteral("address")).toString(), QStringLiteral("%I0.0"));

		QCOMPARE(CLIExport::run({QStringLiteral("--export-plc-report"),
								 project_path, dir.filePath(QStringLiteral("bad.csv")),
								 QStringLiteral("unknown")}), 2);
		QCOMPARE(CLIExport::run({QStringLiteral("--export-plc-report"),
								 project_path, dir.filePath(QStringLiteral("bad2.csv")),
								 QStringLiteral("io"), QStringLiteral("--station"),
								 QStringLiteral("Missing")}), 2);
		QCOMPARE(CLIExport::run({QStringLiteral("--export-plc-mapping"),
								 project_path, dir.filePath(QStringLiteral("bad.csv")),
								 QStringLiteral("bad")}), 2);
		QCOMPARE(CLIExport::run({QStringLiteral("--export-bom"),
								 project_path, dir.filePath(QStringLiteral("bom.csv")),
								 QStringLiteral("--station"),
								 QStringLiteral("Station_A")}), 2);
	}
};

QET_APP_TEST_MAIN(tst_plcexports)
#include "tst_plcexports.moc"
