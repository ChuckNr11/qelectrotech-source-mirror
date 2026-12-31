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
#include "plcmanager/PlcIoImport.h"
#include "plcmanager/PlcVendorImport.h"
#include "plcmanager/ui/PlcIoImportDialog.h"
#include "qetapptest.h"
#include "qetproject.h"
#include "xlsxexport.h"

#include <QComboBox>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

namespace {

PlcTableData readCsv(const QByteArray &csv)
{
	PlcTableData data;
	QString error;
	if (!PlcIoImport::readCsvBytes(csv, QString(), &data, &error))
		qWarning() << "CSV fixture failed:" << error;
	return data;
}

void applyTable(QETProject &project, PlcTableData &data,
				const QString &scheme = QString(),
				const QString &expect = QString())
{
	PlcIoImportOptions options;
	options.column_map = PlcIoImport::detectColumnMapping(data.headers);
	options.address_scheme = scheme;
	const PlcIoImportPreview preview =
			PlcIoImport::preview(project.plcManager(), data, options);
	if (!expect.isEmpty())
		qWarning() << "preview:" << options.column_map << preview.create_count
				   << preview.error_count << preview.rows.size();
	Q_UNUSED(expect)
	QVERIFY2(preview.error_count == 0, qPrintable(
				 QStringLiteral("errors: %1").arg(preview.error_count)));
	QString error;
	QVERIFY2(PlcIoImport::apply(&project, preview, &error), qPrintable(error));
}

const PlcChannel *firstChannel(const QETProject &project)
{
	const PlcManager &manager = project.plcManager();
	for (const PlcStation &station : manager.stations)
		for (const PlcDevice &device : station.devices)
			for (const PlcModule &module : device.modules)
				if (!module.channels.isEmpty())
					return &module.channels.first();
	return nullptr;
}

} // namespace

class tst_plcvendorimport : public QObject
{
	Q_OBJECT

private slots:
	void tiaSymbolTableCsvAndXlsxConvert()
	{
		const QByteArray csv =
				"Name;Path;Data Type;Address;Comment;HmiVisible\n"
				"Start_PB;=FACTORY+CP1/-K1/DI 16x24VDC;Bool;%I0.0;Start button;True\n"
				"Stop_PB;=FACTORY+CP1/-K1/DI 16x24VDC;Bool;%I0.1;Stop button;True\n"
				"Lamp;=FACTORY+CP1/-K1/DI 16x24VDC;Bool;%Q0.0;Lamp output;True\n";
		PlcTableData source = readCsv(csv);
		PlcTableData converted;
		bool recognized = false;
		QString error;
		QVERIFY2(PlcVendorImport::convertTiaTable(source, &converted,
												  &recognized, &error),
				 qPrintable(error));
		QVERIFY(recognized);
		QCOMPARE(converted.headers.first(), QStringLiteral("Station"));
		QCOMPARE(converted.rows.size(), 3);
		QCOMPARE(converted.rows.at(0).at(0), QStringLiteral("=FACTORY+CP1"));
		QCOMPARE(converted.rows.at(0).at(3), QStringLiteral("-K1"));
		QCOMPARE(converted.rows.at(0).at(5), QStringLiteral("DI 16x24VDC"));
		QCOMPARE(converted.rows.at(0).at(8), QStringLiteral("0"));
		QCOMPARE(converted.rows.at(0).at(9), QStringLiteral("input"));
		QCOMPARE(converted.rows.at(0).at(10), QStringLiteral("digital"));
		QCOMPARE(converted.rows.at(0).at(11), QStringLiteral("Bool"));
		QCOMPARE(converted.rows.at(0).at(12), QStringLiteral("%I0.0"));
		QCOMPARE(converted.rows.at(0).at(13), QStringLiteral("Start_PB"));
		QCOMPARE(converted.rows.at(0).at(15), QStringLiteral("Start button"));
		QCOMPARE(converted.rows.at(1).at(8), QStringLiteral("1"));
		QCOMPARE(converted.rows.at(2).at(8), QStringLiteral("2"));
		QCOMPARE(converted.rows.at(2).at(9), QStringLiteral("output"));

		QETProject project;
		applyTable(project, converted);
		const PlcManager &manager = project.plcManager();
		QCOMPARE(manager.stations.size(), 1);
		QCOMPARE(manager.stations.first().name, QStringLiteral("=FACTORY+CP1"));
		QCOMPARE(manager.stations.first().devices.first().name, QStringLiteral("-K1"));
		QCOMPARE(manager.stations.first().devices.first().modules.first().name,
				 QStringLiteral("DI 16x24VDC"));
		QCOMPARE(manager.stations.first().devices.first().modules.first()
				 .channels.size(), 3);
		QCOMPARE(firstChannel(project)->tag, QStringLiteral("Start_PB"));
		QCOMPARE(firstChannel(project)->address, QStringLiteral("%I0.0"));

		// A plain CSV is not mistaken for a TIA table.
		PlcTableData plain = readCsv("Station;Channel;Tag\nS1;0;Start\n");
		PlcTableData ignored;
		recognized = true;
		QVERIFY(!PlcVendorImport::convertTiaTable(plain, &ignored,
												  &recognized, &error));
		QVERIFY(!recognized);
	}

	void rockwellL5xParsesTagsAndModules()
	{
		const QByteArray xml = QByteArrayLiteral(
			"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
			"<RSLogix5000Content SchemaRevision=\"1.0\" SoftwareRevision=\"32.00\">\n"
			" <Controller Name=\"MyPLC\" ProcessorType=\"1756-L83E\">\n"
			"  <Modules>\n"
			"   <Module Name=\"Local\" CatalogNumber=\"1756-IB16\" "
			"Vendor=\"Rockwell Automation\" Slot=\"1\"/>\n"
			"  </Modules>\n"
			"  <Tags>\n"
			"   <Tag Name=\"Start_PB\" DataType=\"BOOL\" Usage=\"Input\" "
			"AliasFor=\"Local:1:I.Data.0\">\n"
			"    <Comments><Comment><![CDATA[Start button]]></Comment></Comments>\n"
			"   </Tag>\n"
			"   <Tag Name=\"Lamp\" DataType=\"BOOL\" Usage=\"Output\" "
			"AliasFor=\"Local:1:O.Data.0\">\n"
			"    <Description>Lamp output</Description>\n"
			"   </Tag>\n"
			"   <Tag Name=\"Counter\" DataType=\"DINT\" Usage=\"Local\"/>\n"
			"  </Tags>\n"
			"  <Programs><Program Name=\"Main\"><Tags>\n"
			"   <Tag Name=\"LocalProgramTag\" DataType=\"DINT\"/>\n"
			"  </Tags></Program></Programs>\n"
			" </Controller>\n"
			"</RSLogix5000Content>\n");
		PlcTableData data;
		QString error;
		QVERIFY2(PlcVendorImport::readL5xBytes(xml, QStringLiteral("plc.L5X"),
											   &data, &error), qPrintable(error));
		QCOMPARE(data.rows.size(), 2);
		QCOMPARE(data.rows.at(0).at(3), QStringLiteral("MyPLC"));
		QCOMPARE(data.rows.at(0).at(4), QStringLiteral("1"));
		QCOMPARE(data.rows.at(0).at(5), QStringLiteral("Local"));
		QCOMPARE(data.rows.at(0).at(6), QStringLiteral("1756-IB16"));
		QCOMPARE(data.rows.at(0).at(9), QStringLiteral("input"));
		QCOMPARE(data.rows.at(0).at(11), QStringLiteral("BOOL"));
		QCOMPARE(data.rows.at(0).at(12), QStringLiteral("Local:1:I.Data.0"));
		QCOMPARE(data.rows.at(0).at(13), QStringLiteral("Start_PB"));
		QCOMPARE(data.rows.at(0).at(15), QStringLiteral("Start button"));
		QCOMPARE(data.rows.at(1).at(9), QStringLiteral("output"));
		QCOMPARE(data.rows.at(1).at(12), QStringLiteral("Local:1:O.Data.0"));
		QCOMPARE(data.rows.at(1).at(13), QStringLiteral("Lamp"));
		QCOMPARE(data.rows.at(1).at(15), QStringLiteral("Lamp output"));

		QETProject project;
		applyTable(project, data, QStringLiteral("rockwell_logix"));
		const PlcManager &manager = project.plcManager();
		QCOMPARE(manager.stations.size(), 1);
		QCOMPARE(manager.stations.first().devices.first().name, QStringLiteral("MyPLC"));
		const PlcModule &module = manager.stations.first().devices.first()
				.modules.first();
		QCOMPARE(module.name, QStringLiteral("Local"));
		QCOMPARE(module.position, QStringLiteral("1"));
		QCOMPARE(module.type, QStringLiteral("1756-IB16"));
		QCOMPARE(module.channels.size(), 2);
		QCOMPARE(module.channels.at(0).address, QStringLiteral("Local:1:I.Data.0"));
		QVERIFY(module.channels.at(0).address_offset.has_value());
		QCOMPARE(module.channels.at(1).io_type, QStringLiteral("output"));
	}

	void rockwellL5kParsesTags()
	{
		const QByteArray text = QByteArrayLiteral(
			"TAG\n"
			"  Start_PB : BOOL := 0; // Start button\n"
			"  Local:1:I.Data.1 : BOOL; // Stop button\n"
			"END_TAG\n"
			"ALIAS_TAG\n"
			"  Lamp : BOOL := Local:1:O.Data.0;\n"
			"END_ALIAS_TAG\n");
		PlcTableData data;
		QString error;
		QVERIFY2(PlcVendorImport::readL5kBytes(text, QStringLiteral("plc.L5K"),
											   &data, &error), qPrintable(error));
		QCOMPARE(data.rows.size(), 3);
		QCOMPARE(data.rows.at(0).at(13), QStringLiteral("Start_PB"));
		QVERIFY(data.rows.at(0).at(12).isEmpty());
		QCOMPARE(data.rows.at(1).at(12), QStringLiteral("Local:1:I.Data.1"));
		QCOMPARE(data.rows.at(1).at(15), QStringLiteral("Stop button"));
		QCOMPARE(data.rows.at(2).at(12), QStringLiteral("Local:1:O.Data.0"));
		QCOMPARE(data.rows.at(2).at(9), QStringLiteral("output"));
		QCOMPARE(data.rows.at(2).at(13), QStringLiteral("Lamp"));
	}

	void twincatXtiAndEsiRead()
	{
		const QByteArray xti = QByteArrayLiteral(
			"<?xml version=\"1.0\"?>\n"
			"<TwinCAT>\n"
			" <Device Name=\"CX9020\" Type=\"CX9020\">\n"
			"  <Box Name=\"EL1008\" Slot=\"1\" OrderNumber=\"EL1008\" "
			"Type=\"8-channel DI\">\n"
			"   <Channel Name=\"Input 1\" Type=\"BOOL\" Address=\"%IX0.0\" "
			"Tag=\"Start_PB\" Comment=\"Start\"/>\n"
			"   <Channel Name=\"Input 2\" Type=\"BOOL\" Address=\"%IX0.1\" "
			"Tag=\"Stop_PB\"/>\n"
			"  </Box>\n"
			" </Device>\n"
			"</TwinCAT>\n");
		PlcTableData data;
		QString error;
		QVERIFY2(PlcVendorImport::readTwinCatBytes(xti, QStringLiteral("io.xti"),
												   &data, &error), qPrintable(error));
		QCOMPARE(data.rows.size(), 2);
		QCOMPARE(data.rows.at(0).at(3), QStringLiteral("CX9020"));
		QCOMPARE(data.rows.at(0).at(4), QStringLiteral("1"));
		QCOMPARE(data.rows.at(0).at(5), QStringLiteral("EL1008"));
		QCOMPARE(data.rows.at(0).at(6), QStringLiteral("8-channel DI"));
		QCOMPARE(data.rows.at(0).at(7), QStringLiteral("EL1008"));
		QCOMPARE(data.rows.at(0).at(8), QStringLiteral("0"));
		QCOMPARE(data.rows.at(0).at(9), QStringLiteral("input"));
		QCOMPARE(data.rows.at(0).at(12), QStringLiteral("%IX0.0"));
		QCOMPARE(data.rows.at(0).at(13), QStringLiteral("Start_PB"));
		QCOMPARE(data.rows.at(0).at(15), QStringLiteral("Start"));
		QCOMPARE(data.rows.at(1).at(8), QStringLiteral("1"));
		QCOMPARE(data.rows.at(1).at(13), QStringLiteral("Stop_PB"));

		const QByteArray esi = QByteArrayLiteral(
			"<EtherCATInfo><Descriptions><Devices><Device>\n"
			" <Name>EL1008</Name><Type>EL1008</Type><ProductCode>#x00000000</ProductCode>\n"
			" <TxPdo><Index>#x1A00</Index><Name>Inputs</Name>\n"
			"  <Entry><Index>#x6000</Index><SubIndex>1</SubIndex><BitLen>1</BitLen>"
			"<Name>Input 1</Name></Entry>\n"
			"  <Entry><Index>#x6000</Index><SubIndex>2</SubIndex><BitLen>1</BitLen>"
			"<Name>Input 2</Name></Entry>\n"
			" </TxPdo>\n"
			" <RxPdo><Index>#x1600</Index><Name>Outputs</Name>\n"
			"  <Entry><Index>#x7000</Index><SubIndex>1</SubIndex><BitLen>8</BitLen>"
			"<Name>Output 1</Name></Entry>\n"
			" </RxPdo>\n"
			"</Device></Devices></Descriptions></EtherCATInfo>\n");
		PlcTableData esi_data;
		QVERIFY2(PlcVendorImport::readEsiBytes(esi, QStringLiteral("EL1008.xml"),
											   &esi_data, &error), qPrintable(error));
		QCOMPARE(esi_data.rows.size(), 3);
		QCOMPARE(esi_data.rows.at(0).at(0), QStringLiteral("EtherCAT"));
		QCOMPARE(esi_data.rows.at(0).at(3), QStringLiteral("EL1008"));
		QCOMPARE(esi_data.rows.at(0).at(9), QStringLiteral("input"));
		QCOMPARE(esi_data.rows.at(0).at(11), QStringLiteral("bool"));
		QCOMPARE(esi_data.rows.at(0).at(13), QStringLiteral("Input_1"));
		QCOMPARE(esi_data.rows.at(2).at(9), QStringLiteral("output"));
		QCOMPARE(esi_data.rows.at(2).at(11), QStringLiteral("byte"));
	}

	void eplanAssignmentListMapsColumns()
	{
		const QByteArray csv = QByteArrayLiteral(
			"PLC;BMK;Steckplatz;Kanal;Adresse;Symbol;Funktionstext;Kommentar;Klemme\n"
			"=NET+PLC1;-K1;1;0;%I0.0;Start_PB;Start press;Button;X1:1\n");
		PlcTableData data;
		QString error;
		QVERIFY2(PlcIoImport::readCsvBytes(csv, QString(), &data, &error),
				 qPrintable(error));
		const QHash<QString, int> map = PlcIoImport::detectColumnMapping(data.headers);
		QCOMPARE(map.value(QStringLiteral("station")), 0);
		QCOMPARE(map.value(QStringLiteral("device")), 1);
		QCOMPARE(map.value(QStringLiteral("slot")), 2);
		QCOMPARE(map.value(QStringLiteral("channel")), 3);
		QCOMPARE(map.value(QStringLiteral("address")), 4);
		QCOMPARE(map.value(QStringLiteral("tag")), 5);
		QCOMPARE(map.value(QStringLiteral("function_text")), 6);
		QCOMPARE(map.value(QStringLiteral("comment")), 7);
		QCOMPARE(map.value(QStringLiteral("terminal")), 8);

		QETProject project;
		applyTable(project, data);
		QCOMPARE(project.plcManager().stations.first().name, QStringLiteral("=NET+PLC1"));
		const PlcDevice &device = project.plcManager().stations.first().devices.first();
		QCOMPARE(device.name, QStringLiteral("-K1"));
		const PlcModule &module = device.modules.first();
		QCOMPARE(module.position, QStringLiteral("1"));
		QCOMPARE(module.channels.first().tag, QStringLiteral("Start_PB"));
		QCOMPARE(module.channels.first().address, QStringLiteral("%I0.0"));
		QCOMPARE(module.channels.first().function_text, QStringLiteral("Start press"));
		QCOMPARE(module.channels.first().comment, QStringLiteral("Button"));
		QVERIFY(!module.channels.first().terminal_uuid.isNull());
	}

	void dialogLoadsVendorFilesAndConvertsTiaXlsx()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		QETProject project;

		const QString tia_csv = dir.filePath(QStringLiteral("symbols.csv"));
		QFile tia_file(tia_csv);
		QVERIFY(tia_file.open(QIODevice::WriteOnly));
		QVERIFY(tia_file.write(
			"Name;Path;Data Type;Address;Comment\n"
			"Start_PB;Station_A/-K1/DI;Bool;%I0.0;Start\n"
			"Stop_PB;Station_A/-K1/DI;Bool;%I0.1;Stop\n") > 0);
		tia_file.close();
		{
			PlcIoImportDialog dialog(&project, tia_csv);
			QCOMPARE(dialog.tableData().headers.first(), QStringLiteral("Station"));
			QCOMPARE(dialog.tableData().rows.size(), 2);
			QCOMPARE(dialog.preview().create_count, 2);
		}

		const QString tia_xlsx = dir.filePath(QStringLiteral("symbols.xlsx"));
		QList<QStringList> rows;
		rows << QStringList{QStringLiteral("Name"), QStringLiteral("Path"),
							QStringLiteral("Data Type"), QStringLiteral("Address"),
							QStringLiteral("Comment")};
		rows << QStringList{QStringLiteral("Start_PB"), QStringLiteral("Station_A/-K1/DI"),
							QStringLiteral("Bool"), QStringLiteral("%I0.0"),
							QStringLiteral("Start")};
		QString error;
		QVERIFY2(XlsxExport::writeRows(tia_xlsx, rows, &error), qPrintable(error));
		{
			PlcIoImportDialog dialog(&project, tia_xlsx);
			QCOMPARE(dialog.tableData().headers.first(), QStringLiteral("Station"));
			QCOMPARE(dialog.tableData().rows.size(), 1);
			QCOMPARE(dialog.preview().create_count, 1);
		}

		const QString l5x = dir.filePath(QStringLiteral("plc.l5x"));
		QFile l5x_file(l5x);
		QVERIFY(l5x_file.open(QIODevice::WriteOnly));
		QVERIFY(l5x_file.write(QByteArrayLiteral(
			"<RSLogix5000Content><Controller Name=\"MyPLC\"><Modules>"
			"<Module Name=\"Local\" CatalogNumber=\"1756-IB16\" Slot=\"1\"/>"
			"</Modules><Tags><Tag Name=\"Start_PB\" DataType=\"BOOL\" "
			"AliasFor=\"Local:1:I.Data.0\"><Description>Start</Description>"
			"</Tag></Tags></Controller></RSLogix5000Content>")) > 0);
		l5x_file.close();
		{
			PlcIoImportDialog dialog(&project, l5x);
			QVERIFY(!dialog.tableData().rows.isEmpty());
			QCOMPARE(dialog.tableData().rows.first().at(12),
					 QStringLiteral("Local:1:I.Data.0"));
			auto *sheet = dialog.findChild<QComboBox *>(
						QStringLiteral("plc_io_import_sheet"));
			QVERIFY(sheet);
			QVERIFY(!sheet->isEnabled());
			QVERIFY(!dialog.preview().rows.isEmpty());
		}
	}
};

QET_APP_TEST_MAIN(tst_plcvendorimport)
#include "tst_plcvendorimport.moc"
