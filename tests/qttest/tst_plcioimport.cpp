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
#include "qetapptest.h"
#include "container/qetzip.h"
#include "plcmanager/PlcIoImport.h"
#include "plcmanager/ui/PlcIoImportDialog.h"
#include "qetproject.h"

#include <QComboBox>
#include <QFile>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

namespace {

QByteArray utf16le(const QString &text)
{
	QByteArray bytes;
	bytes.append('\xFF');
	bytes.append('\xFE');
	for (const QChar c : text) {
		bytes.append(static_cast<char>(c.unicode() & 0xFF));
		bytes.append(static_cast<char>((c.unicode() >> 8) & 0xFF));
	}
	return bytes;
}

const char *const CsvHeaders =
		"Station;Device;Slot;Channel;IO;Signal;DataType;Address;Tag;Function;Comment;Terminal\n";

} // namespace

class tst_plcioimport : public QObject
{
	Q_OBJECT

private slots:
	void csvReadsEncodingsQuotesDelimiterAndText()
	{
		QByteArray csv("\xEF\xBB\xBF");
		csv += CsvHeaders;
		csv += "Station_1;-K1;1;0;DI;digital;bool;%I0.0;\"Start \"\"PB\"\"\";"
			   "\"Start; press\";\"Line1\nLine2\";1\n";
		csv += "Station_1;-K1;1;1;DO;digital;bool;%Q0.0;01;Stop;Comment;2\n";
		PlcTableData data;
		QString error;
		QVERIFY2(PlcIoImport::readCsvBytes(csv, QString(), &data, &error),
				 qPrintable(error));
		QCOMPARE(data.delimiter, QStringLiteral(";"));
		QCOMPARE(data.headers.size(), 12);
		QCOMPARE(data.headers.at(0), QStringLiteral("Station"));
		QCOMPARE(data.rows.size(), 2);
		QCOMPARE(data.row_numbers.at(0), 2);
		QCOMPARE(data.rows.at(0).at(8), QStringLiteral("Start \"PB\""));
		QCOMPARE(data.rows.at(0).at(9), QStringLiteral("Start; press"));
		QCOMPARE(data.rows.at(0).at(10), QStringLiteral("Line1\nLine2"));
		QCOMPARE(data.rows.at(1).at(8), QStringLiteral("01"));
		QVERIFY(data.row_numbers.at(1) >= 4);

		PlcTableData utf16;
		const QByteArray bytes = utf16le(QStringLiteral(
				"Station\tDevice\tChannel\tTag\nS1\tCPU1\t01\t1E3\n"));
		QVERIFY2(PlcIoImport::readCsvBytes(bytes, QString(), &utf16, &error),
				 qPrintable(error));
		QCOMPARE(utf16.delimiter, QStringLiteral("\t"));
		QCOMPARE(utf16.headers, QStringList(
					 {QStringLiteral("Station"), QStringLiteral("Device"),
					  QStringLiteral("Channel"), QStringLiteral("Tag")}));
		QCOMPARE(utf16.rows.size(), 1);
		QCOMPARE(utf16.rows.first().at(2), QStringLiteral("01"));
		QCOMPARE(utf16.rows.first().at(3), QStringLiteral("1E3"));

		PlcTableData comma;
		QVERIFY(PlcIoImport::readCsvBytes(
					QByteArray("A,B,C\n-K1,1.50,1-2\n"), QString(),
					&comma, &error));
		QCOMPARE(comma.delimiter, QStringLiteral(","));
		QCOMPARE(comma.rows.first().at(0), QStringLiteral("-K1"));
		QCOMPARE(comma.rows.first().at(1), QStringLiteral("1.50"));
		QCOMPARE(comma.rows.first().at(2), QStringLiteral("1-2"));

		QVERIFY(!PlcIoImport::readCsvBytes(QByteArray(), QString(), &data, &error));
		QVERIFY(!error.isEmpty());
	}

	void xlsxReadsSharedInlineNumericFormulaAndBoolean()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("io.xlsx"));
		QList<QetZip::Entry> entries;
		entries << QetZip::Entry{QStringLiteral("xl/workbook.xml"),
			QByteArrayLiteral(
				"<?xml version=\"1.0\"?>"
				"<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
				"xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
				"<sheets><sheet name=\"IO\" sheetId=\"1\" r:id=\"rId1\"/>"
				"<sheet name=\"Second\" sheetId=\"2\" r:id=\"rId2\"/></sheets></workbook>"), true};
		entries << QetZip::Entry{QStringLiteral("xl/_rels/workbook.xml.rels"),
			QByteArrayLiteral(
				"<?xml version=\"1.0\"?>"
				"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
				"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" "
				"Target=\"worksheets/sheet1.xml\"/>"
				"<Relationship Id=\"rId2\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" "
				"Target=\"worksheets/sheet2.xml\"/></Relationships>"), true};
		entries << QetZip::Entry{QStringLiteral("xl/sharedStrings.xml"),
			QByteArrayLiteral(
				"<?xml version=\"1.0\"?>"
				"<sst xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" count=\"10\" uniqueCount=\"10\">"
				"<si><t>Station</t></si><si><t>Device</t></si><si><t>Slot</t></si>"
				"<si><t>Channel</t></si><si><t>Address</t></si><si><t>Tag</t></si>"
				"<si><t>Station_1</t></si><si><t>-K1</t></si><si><t>01</t></si>"
				"</sst>"), true};
		entries << QetZip::Entry{QStringLiteral("xl/worksheets/sheet1.xml"),
			QByteArrayLiteral(
				"<?xml version=\"1.0\"?>"
				"<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
				"<sheetData>"
				"<row r=\"1\">"
				"<c r=\"A1\" t=\"s\"><v>0</v></c><c r=\"B1\" t=\"s\"><v>1</v></c>"
				"<c r=\"C1\" t=\"s\"><v>2</v></c><c r=\"D1\" t=\"s\"><v>3</v></c>"
				"<c r=\"E1\" t=\"s\"><v>4</v></c><c r=\"F1\" t=\"s\"><v>5</v></c>"
				"<c r=\"G1\" t=\"inlineStr\"><is><t>Comment</t></is></c>"
				"</row>"
				"<row r=\"2\">"
				"<c r=\"A2\" t=\"s\"><v>6</v></c><c r=\"B2\" t=\"s\"><v>7</v></c>"
				"<c r=\"C2\"><v>1</v></c><c r=\"D2\"><v>0</v></c>"
				"<c r=\"E2\" t=\"inlineStr\"><is><t>%I0.0</t></is></c>"
				"<c r=\"F2\" t=\"s\"><v>8</v></c>"
				"<c r=\"G2\"><f>1+1</f><v>2</v></c>"
				"</row>"
				"<row r=\"3\">"
				"<c r=\"A3\" t=\"s\"><v>6</v></c><c r=\"B3\" t=\"s\"><v>7</v></c>"
				"<c r=\"C3\"><v>1</v></c><c r=\"D3\"><v>1</v></c>"
				"<c r=\"E3\" t=\"inlineStr\"><is><t>%Q0.0</t></is></c>"
				"<c r=\"F3\" t=\"inlineStr\"><is><t>1E3</t></is></c>"
				"<c r=\"G3\" t=\"b\"><v>1</v></c>"
				"</row>"
				"</sheetData></worksheet>"), true};
		entries << QetZip::Entry{QStringLiteral("xl/worksheets/sheet2.xml"),
			QByteArrayLiteral(
				"<?xml version=\"1.0\"?>"
				"<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
				"<sheetData><row r=\"1\">"
				"<c r=\"A1\" t=\"inlineStr\"><is><t>Station</t></is></c>"
				"<c r=\"B1\" t=\"inlineStr\"><is><t>Tag</t></is></c>"
				"</row><row r=\"2\">"
				"<c r=\"A2\" t=\"inlineStr\"><is><t>S2</t></is></c>"
				"<c r=\"B2\" t=\"inlineStr\"><is><t>Tag2</t></is></c>"
				"</row></sheetData></worksheet>"), true};
		QString error;
		QVERIFY2(QetZip::write(path, entries, &error), qPrintable(error));
		PlcTableData data;
		QVERIFY2(PlcIoImport::readFile(path, QStringLiteral("IO"), QString(),
									   &data, &error), qPrintable(error));
		QCOMPARE(data.sheet_name, QStringLiteral("IO"));
		QCOMPARE(data.headers.size(), 7);
		QCOMPARE(data.headers.at(6), QStringLiteral("Comment"));
		QCOMPARE(data.rows.size(), 2);
		QCOMPARE(data.row_numbers, QList<int>({2, 3}));
		QCOMPARE(data.rows.at(0).at(2), QStringLiteral("1"));
		QCOMPARE(data.rows.at(0).at(3), QStringLiteral("0"));
		QCOMPARE(data.rows.at(0).at(5), QStringLiteral("01"));
		QCOMPARE(data.rows.at(0).at(6), QStringLiteral("2"));
		QCOMPARE(data.rows.at(1).at(5), QStringLiteral("1E3"));
		QCOMPARE(data.rows.at(1).at(6), QStringLiteral("TRUE"));
		QVERIFY(!PlcIoImport::readFile(path, QStringLiteral("Missing"),
									   QString(), &data, &error));
		QVERIFY(!error.isEmpty());
		QStringList sheets;
		QVERIFY2(PlcIoImport::xlsxSheetNames(path, &sheets, &error),
				 qPrintable(error));
		QCOMPARE(sheets, QStringList({QStringLiteral("IO"),
									  QStringLiteral("Second")}));
		QVERIFY2(PlcIoImport::readFile(path, QStringLiteral("Second"),
									   QString(), &data, &error), qPrintable(error));
		QCOMPARE(data.sheet_name, QStringLiteral("Second"));
		QCOMPARE(data.headers, QStringList({QStringLiteral("Station"),
											QStringLiteral("Tag")}));
		QCOMPARE(data.rows.size(), 1);
		QCOMPARE(data.rows.first().at(0), QStringLiteral("S2"));

		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		PlcIoImportDialog dialog(&project, path);
		auto *sheet_combo = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_io_import_sheet"));
		QVERIFY(sheet_combo);
		QVERIFY(sheet_combo->isEnabled());
		QCOMPARE(sheet_combo->count(), 2);
		QCOMPARE(dialog.tableData().sheet_name, QStringLiteral("IO"));
		sheet_combo->setCurrentIndex(1);
		QCOMPARE(dialog.tableData().sheet_name, QStringLiteral("Second"));
		QCOMPARE(dialog.tableData().headers.first(), QStringLiteral("Station"));
	}

	void profilesAndLastDirectoryRoundTrip()
	{
		PlcIoImportOptions options;
		options.column_map = {
			{QStringLiteral("station"), 0},
			{QStringLiteral("channel"), 5},
			{QStringLiteral("tag"), 10}};
		options.match_key = PlcIoMatchKey::Tag;
		options.conflict_policy = PlcIoConflictPolicy::FillEmptyOnly;
		options.address_scheme = QStringLiteral("iec_61131");
		options.create_missing = false;
		options.default_station = QStringLiteral("S1");
		options.default_device = QStringLiteral("CPU1");
		options.default_module = QStringLiteral("M1");
		const QString name = QStringLiteral("TIA Line 1");
		QString error;
		QVERIFY2(PlcIoImport::saveProfile(name, options, &error),
				 qPrintable(error));
		QVERIFY(PlcIoImport::profileNames().contains(name));
		PlcIoImportOptions loaded;
		QVERIFY2(PlcIoImport::loadProfile(name, &loaded, &error),
				 qPrintable(error));
		QCOMPARE(loaded.column_map, options.column_map);
		QCOMPARE(loaded.match_key, options.match_key);
		QCOMPARE(loaded.conflict_policy, options.conflict_policy);
		QCOMPARE(loaded.address_scheme, options.address_scheme);
		QCOMPARE(loaded.create_missing, options.create_missing);
		QCOMPARE(loaded.default_station, options.default_station);
		QCOMPARE(loaded.default_device, options.default_device);
		QCOMPARE(loaded.default_module, options.default_module);
		QVERIFY2(PlcIoImport::removeProfile(name, &error), qPrintable(error));
		QVERIFY(!PlcIoImport::profileNames().contains(name));
		QVERIFY(!PlcIoImport::loadProfile(name, &loaded, &error));
		QVERIFY(!error.isEmpty());

		const QString previous = PlcIoImport::lastDirectory();
		PlcIoImport::setLastDirectory(QStringLiteral("/tmp/plc-io-test"));
		QCOMPARE(PlcIoImport::lastDirectory(),
				 QStringLiteral("/tmp/plc-io-test"));
		PlcIoImport::setLastDirectory(previous);
	}

	void xlsxDateCellsConvertUsingStyles()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("dates.xlsx"));
		QList<QetZip::Entry> entries;
		entries << QetZip::Entry{QStringLiteral("xl/workbook.xml"),
			QByteArrayLiteral(
				"<?xml version=\"1.0\"?>"
				"<workbook xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" "
				"xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
				"<sheets><sheet name=\"Dates\" sheetId=\"1\" r:id=\"rId1\"/></sheets>"
				"</workbook>"), true};
		entries << QetZip::Entry{QStringLiteral("xl/_rels/workbook.xml.rels"),
			QByteArrayLiteral(
				"<?xml version=\"1.0\"?>"
				"<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\">"
				"<Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/worksheet\" "
				"Target=\"worksheets/sheet1.xml\"/></Relationships>"), true};
		entries << QetZip::Entry{QStringLiteral("xl/styles.xml"),
			QByteArrayLiteral(
				"<?xml version=\"1.0\"?>"
				"<styleSheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
				"<numFmts count=\"1\"><numFmt numFmtId=\"164\" "
				"formatCode=\"yyyy-mm-dd hh:mm:ss\"/></numFmts>"
				"<cellXfs count=\"2\"><xf numFmtId=\"14\"/>"
				"<xf numFmtId=\"164\"/></cellXfs></styleSheet>"), true};
		entries << QetZip::Entry{QStringLiteral("xl/worksheets/sheet1.xml"),
			QByteArrayLiteral(
				"<?xml version=\"1.0\"?>"
				"<worksheet xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\">"
				"<sheetData>"
				"<row r=\"1\">"
				"<c r=\"A1\" t=\"inlineStr\"><is><t>Date</t></is></c>"
				"<c r=\"B1\" t=\"inlineStr\"><is><t>DateTime</t></is></c>"
				"<c r=\"C1\" t=\"inlineStr\"><is><t>Text</t></is></c>"
				"</row><row r=\"2\">"
				"<c r=\"A2\" s=\"0\"><v>45292</v></c>"
				"<c r=\"B2\" s=\"1\"><v>45292.5</v></c>"
				"<c r=\"C2\" t=\"inlineStr\"><is><t>01</t></is></c>"
				"</row></sheetData></worksheet>"), true};
		QString error;
		QVERIFY2(QetZip::write(path, entries, &error), qPrintable(error));
		PlcTableData data;
		QVERIFY2(PlcIoImport::readXlsxFile(path, QStringLiteral("Dates"),
										   &data, &error), qPrintable(error));
		QCOMPARE(data.rows.size(), 1);
		QCOMPARE(data.rows.first().at(0), QStringLiteral("2024-01-01"));
		QCOMPARE(data.rows.first().at(1), QStringLiteral("2024-01-01 12:00:00"));
		QCOMPARE(data.rows.first().at(2), QStringLiteral("01"));
	}

	void mappingDetectsCommonHeaders()
	{
		const QHash<QString, int> map = PlcIoImport::detectColumnMapping({
			QStringLiteral("Station"), QStringLiteral("Gerät"),
			QStringLiteral("Steckplatz"), QStringLiteral("Modul"),
			QStringLiteral("Bestellnummer"), QStringLiteral("Kanal"),
			QStringLiteral("IO"), QStringLiteral("Signalart"),
			QStringLiteral("Datentyp"), QStringLiteral("Adresse"),
			QStringLiteral("Tag"), QStringLiteral("Funktion"),
			QStringLiteral("Kommentar"), QStringLiteral("Klemme")});
		QCOMPARE(map.value(QStringLiteral("station")), 0);
		QCOMPARE(map.value(QStringLiteral("device")), 1);
		QCOMPARE(map.value(QStringLiteral("slot")), 2);
		QCOMPARE(map.value(QStringLiteral("module")), 3);
		QCOMPARE(map.value(QStringLiteral("order_number")), 4);
		QCOMPARE(map.value(QStringLiteral("channel")), 5);
		QCOMPARE(map.value(QStringLiteral("io_type")), 6);
		QCOMPARE(map.value(QStringLiteral("signal_kind")), 7);
		QCOMPARE(map.value(QStringLiteral("data_type")), 8);
		QCOMPARE(map.value(QStringLiteral("address")), 9);
		QCOMPARE(map.value(QStringLiteral("tag")), 10);
		QCOMPARE(map.value(QStringLiteral("function_text")), 11);
		QCOMPARE(map.value(QStringLiteral("comment")), 12);
		QCOMPARE(map.value(QStringLiteral("terminal")), 13);
	}

	void previewAndApplyUpdatesAndCreatesWithOneUndoStep()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QByteArray csv(CsvHeaders);
		csv += "Station_1;-K1;1;0;DI;digital;bool;%I0.0;Start_PB;Start pressed;Updated comment;\n";
		csv += "Station_1;-K1;1;6;DI;digital;bool;%I0.6;New_Input;New function;New comment;\n";
		csv += "Station_1;-K1;1;7;DI;digital;bool;%I0.7;Start_PB;Duplicate;Conflict;\n";
		csv += "Station_1;-K1;1;abc;DI;digital;bool;%I0.8;Bad_Input;Bad;;\n";
		PlcTableData data;
		QString error;
		QVERIFY2(PlcIoImport::readCsvBytes(csv, QString(), &data, &error),
				 qPrintable(error));
		PlcIoImportOptions options;
		options.column_map = PlcIoImport::detectColumnMapping(data.headers);
		QCOMPARE(options.column_map.size(), 12);
		const PlcIoImportPreview preview =
				PlcIoImport::preview(project.plcManager(), data, options);
		QCOMPARE(preview.rows.size(), 4);
		QCOMPARE(preview.create_count, 1);
		QCOMPARE(preview.update_count, 1);
		QCOMPARE(preview.conflict_count, 1);
		QCOMPARE(preview.error_count, 1);
		QCOMPARE(preview.rows.at(0).state, PlcIoImportState::Update);
		QCOMPARE(preview.rows.at(1).state, PlcIoImportState::Create);
		QCOMPARE(preview.rows.at(2).state, PlcIoImportState::Conflict);
		QCOMPARE(preview.rows.at(3).state, PlcIoImportState::Error);
		QCOMPARE(preview.rows.at(1).channel.address, QStringLiteral("%I0.6"));
		QVERIFY(preview.rows.at(2).messages.join(QLatin1Char(' '))
				.contains(QStringLiteral("Start_PB")));

		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		const QUuid module_uuid = module.uuid;
		const QUuid channel_uuid = module.channels.first().uuid;
		const int undo_index = project.undoStack()->index();
		QVERIFY2(PlcIoImport::apply(&project, preview, &error),
				 qPrintable(error));
		QCOMPARE(project.undoStack()->index(), undo_index + 1);
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Import I/O list"));
		const PlcModule *updated_module =
				project.plcManager().module(module_uuid);
		QVERIFY(updated_module);
		QCOMPARE(updated_module->channels.size(), 7);
		const PlcChannel *updated_channel =
				project.plcManager().channel(channel_uuid);
		QVERIFY(updated_channel);
		QCOMPARE(updated_channel->function_text, QStringLiteral("Start pressed"));
		QCOMPARE(updated_channel->comment, QStringLiteral("Updated comment"));
		const PlcChannel *created = &updated_module->channels.last();
		QCOMPARE(created->number, 6);
		QCOMPARE(created->tag, QStringLiteral("New_Input"));
		QCOMPARE(created->address, QStringLiteral("%I0.6"));
		QVERIFY(created->address_offset.has_value());
		QCOMPARE(*created->address_offset, 6);
		QVERIFY(created->address_length.has_value());
		QCOMPARE(*created->address_length, 1);
		QVERIFY(!created->uuid.isNull());

		project.undoStack()->undo();
		updated_module = project.plcManager().module(module_uuid);
		QCOMPARE(updated_module->channels.size(), 6);
		updated_channel = project.plcManager().channel(channel_uuid);
		QCOMPARE(updated_channel->function_text, QStringLiteral("Start-Taster"));
		QCOMPARE(updated_channel->comment, QStringLiteral("NO"));
		project.undoStack()->redo();
		QCOMPARE(project.plcManager().module(module_uuid)->channels.size(), 7);
		QCOMPARE(project.plcManager().channel(channel_uuid)->comment,
				 QStringLiteral("Updated comment"));
	}

	void importCreatesMissingStationDeviceAndModule()
	{
		QETProject project;
		project.undoStack()->clear();
		QByteArray csv(CsvHeaders);
		csv += "NewStation;NewCPU;2;0;DO;digital;bool;%Q0.0;Out_1;Func;Comment;X1.1\n";
		PlcTableData data;
		QString error;
		QVERIFY2(PlcIoImport::readCsvBytes(csv, QString(), &data, &error),
				 qPrintable(error));
		PlcIoImportOptions options;
		options.column_map = PlcIoImport::detectColumnMapping(data.headers);
		const PlcIoImportPreview preview =
				PlcIoImport::preview(project.plcManager(), data, options);
		QCOMPARE(preview.create_count, 1);
		QCOMPARE(preview.rows.first().state, PlcIoImportState::Create);
		QVERIFY2(PlcIoImport::apply(&project, preview, &error),
				 qPrintable(error));
		const PlcManager &manager = project.plcManager();
		QCOMPARE(manager.stations.size(), 1);
		const PlcStation &station = manager.stations.first();
		QCOMPARE(station.name, QStringLiteral("NewStation"));
		QCOMPARE(station.devices.size(), 1);
		const PlcDevice &device = station.devices.first();
		QCOMPARE(device.name, QStringLiteral("NewCPU"));
		QCOMPARE(device.modules.size(), 1);
		const PlcModule &module = device.modules.first();
		QCOMPARE(module.position, QStringLiteral("2"));
		QCOMPARE(module.channels.size(), 1);
		const PlcChannel &channel = module.channels.first();
		QCOMPARE(channel.tag, QStringLiteral("Out_1"));
		QCOMPARE(channel.address, QStringLiteral("%Q0.0"));
		QCOMPARE(channel.io_type, QStringLiteral("output"));
		QCOMPARE(module.terminals.size(), 1);
		QCOMPARE(module.terminals.first().name, QStringLiteral("X1.1"));
		QCOMPARE(channel.terminal_uuid, module.terminals.first().uuid);
		project.undoStack()->undo();
		QVERIFY(project.plcManager().stations.isEmpty());
	}

	void fieldGroupsUpdateStationAndFieldDevice()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QByteArray csv(
				"Station;Plant;Location;Higher plant;Higher location;Device;"
				"Slot;Channel;IO;Signal;DataType;Address;Tag;Function;Comment;"
				"Terminal;Status;Unit;Field device\n");
		csv += "Station_1;=A1;+L1;==H;+HL;-K1;1;0;DI;digital;bool;%I0.0;"
			   "Start_PB;Start;Comment;X1;running;V;Motor_M1\n";
		PlcTableData data;
		QString error;
		QVERIFY2(PlcIoImport::readCsvBytes(csv, QString(), &data, &error),
				 qPrintable(error));
		PlcIoImportOptions options;
		options.column_map = PlcIoImport::detectColumnMapping(data.headers);
		QCOMPARE(options.column_map.value(QStringLiteral("plant")), 1);
		QCOMPARE(options.column_map.value(QStringLiteral("location")), 2);
		QCOMPARE(options.column_map.value(QStringLiteral("higher_plant")), 3);
		QCOMPARE(options.column_map.value(QStringLiteral("higher_location")), 4);
		QCOMPARE(options.column_map.value(QStringLiteral("status")), 16);
		QCOMPARE(options.column_map.value(QStringLiteral("unit")), 17);
		QCOMPARE(options.column_map.value(QStringLiteral("field_device")), 18);
		const PlcIoImportPreview preview =
				PlcIoImport::preview(project.plcManager(), data, options);
		QCOMPARE(preview.rows.size(), 1);
		QCOMPARE(preview.rows.first().state, PlcIoImportState::Update);
		QCOMPARE(preview.update_count, 1);
		QCOMPARE(preview.rows.first().plant, QStringLiteral("=A1"));
		QCOMPARE(preview.rows.first().location, QStringLiteral("+L1"));
		QCOMPARE(preview.rows.first().channel.status, QStringLiteral("running"));
		QCOMPARE(preview.rows.first().channel.unit, QStringLiteral("V"));
		QCOMPARE(preview.rows.first().field_device, QStringLiteral("Motor_M1"));

		const QUuid channel_uuid = project.plcManager().stations.first()
				.devices.first().modules.first().channels.first().uuid;
		QVERIFY2(PlcIoImport::apply(&project, preview, &error),
				 qPrintable(error));
		const PlcStation &station = project.plcManager().stations.first();
		QCOMPARE(station.plant, QStringLiteral("=A1"));
		QCOMPARE(station.location, QStringLiteral("+L1"));
		QCOMPARE(station.higher_plant, QStringLiteral("==H"));
		QCOMPARE(station.higher_location, QStringLiteral("+HL"));
		const PlcChannel *channel = project.plcManager().channel(channel_uuid);
		QVERIFY(channel);
		QCOMPARE(channel->status, QStringLiteral("running"));
		QCOMPARE(channel->unit, QStringLiteral("V"));
		bool found_target = false;
		for (const PlcTargetRef &ref : project.plcManager().target_refs)
			if (ref.channel_uuid == channel_uuid
					&& ref.role == QLatin1String("field_device")) {
				found_target = true;
				QCOMPARE(ref.comment, QStringLiteral("Motor_M1"));
			}
		QVERIFY(found_target);
		project.undoStack()->undo();
		QVERIFY(project.plcManager().target_refs.isEmpty());
		QVERIFY(project.plcManager().stations.first().plant.isEmpty());
		QVERIFY(project.plcManager().channel(channel_uuid)->status.isEmpty());
		project.undoStack()->redo();
		QCOMPARE(project.plcManager().stations.first().plant, QStringLiteral("=A1"));
		QCOMPARE(project.plcManager().target_refs.size(), 1);
	}

	void fillOnlyAndSkipExistingProtectValues()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QByteArray csv(CsvHeaders);
		csv += "Station_1;-K1;1;0;DO;analog;int;%Q0.0;Other_Tag;Other;Other;\n";
		PlcTableData data;
		QString error;
		QVERIFY2(PlcIoImport::readCsvBytes(csv, QString(), &data, &error),
				 qPrintable(error));
		PlcIoImportOptions options;
		options.column_map = PlcIoImport::detectColumnMapping(data.headers);
		options.conflict_policy = PlcIoConflictPolicy::SkipExisting;
		PlcIoImportPreview preview =
				PlcIoImport::preview(project.plcManager(), data, options);
		QCOMPARE(preview.rows.first().state, PlcIoImportState::Unchanged);
		QCOMPARE(preview.unchanged_count, 1);

		options.match_key = PlcIoMatchKey::SlotChannel;
		options.conflict_policy = PlcIoConflictPolicy::FillEmptyOnly;
		preview = PlcIoImport::preview(project.plcManager(), data, options);
		QCOMPARE(preview.rows.first().state, PlcIoImportState::Unchanged);
		QCOMPARE(preview.rows.first().channel.tag, QStringLiteral("Start_PB"));
		QCOMPARE(preview.rows.first().channel.io_type, QStringLiteral("input"));
	}

	void catalogImportBuildsModulesAndChannels()
	{
		QByteArray csv(
				"Catalog;Manufacturer;Series;Device;Device type;Device order number;"
				"Module;Module type;Order number;Module comment;Channel;IO;Signal;"
				"DataType;Address width;Terminal;Comment\n");
		csv += "S7 Test;Siemens;S7-1500;CPU 1516;CPU;6ES7 516;DI 16x24VDC;SM 521;"
			   "6ES7 521;Digital input;0;DI;digital;bool;;X1;Input 0\n";
		csv += "S7 Test;Siemens;S7-1500;CPU 1516;CPU;6ES7 516;DI 16x24VDC;SM 521;"
			   "6ES7 521;Digital input;1;DI;digital;bool;;X2;Input 1\n";
		csv += "S7 Test;Siemens;S7-1500;CPU 1516;CPU;6ES7 516;AI 8xU/I;SM 531;"
			   "6ES7 531;Analog;0;AI;analog;int;16;X3;Level\n";
		PlcTableData data;
		QString error;
		QVERIFY2(PlcIoImport::readCsvBytes(csv, QString(), &data, &error),
				 qPrintable(error));
		PlcCatalogImportOptions options;
		options.column_map = PlcIoImport::detectCatalogColumnMapping(data.headers);
		QCOMPARE(options.column_map.value(QStringLiteral("catalog")), 0);
		QCOMPARE(options.column_map.value(QStringLiteral("module")), 6);
		QCOMPARE(options.column_map.value(QStringLiteral("address_width")), 14);
		QCOMPARE(options.column_map.value(QStringLiteral("terminal")), 15);
		const PlcCatalog catalog = PlcIoImport::buildCatalog(data, options, &error);
		QVERIFY2(!catalog.isNull(), qPrintable(error));
		QCOMPARE(catalog.name, QStringLiteral("S7 Test"));
		QCOMPARE(catalog.manufacturer, QStringLiteral("Siemens"));
		QCOMPARE(catalog.series, QStringLiteral("S7-1500"));
		QCOMPARE(catalog.devices.size(), 1);
		QCOMPARE(catalog.devices.first().name, QStringLiteral("CPU 1516"));
		QCOMPARE(catalog.modules.size(), 2);
		const PlcCatalogModule &di = catalog.modules.at(0);
		QCOMPARE(di.name, QStringLiteral("DI 16x24VDC"));
		QCOMPARE(di.type, QStringLiteral("SM 521"));
		QCOMPARE(di.order_number, QStringLiteral("6ES7 521"));
		QCOMPARE(di.channels.size(), 2);
		QCOMPARE(di.channels.at(0).number, 0);
		QCOMPARE(di.channels.at(0).io_type, QStringLiteral("input"));
		QCOMPARE(di.channels.at(0).data_type, QStringLiteral("bool"));
		QCOMPARE(di.channels.at(0).address_width, 1);
		QCOMPARE(di.channels.at(0).terminal, QStringLiteral("X1"));
		QVERIFY(!di.channels.at(0).terminal_uuid.isNull());
		QCOMPARE(di.terminals.size(), 2);
		const PlcCatalogModule &ai = catalog.modules.at(1);
		QCOMPARE(ai.name, QStringLiteral("AI 8xU/I"));
		QCOMPARE(ai.channels.first().address_width, 16);
		QCOMPARE(ai.channels.first().signal_kind, QStringLiteral("analog"));
		QCOMPARE(ai.channels.first().comment, QStringLiteral("Level"));

		QByteArray duplicate = csv;
		duplicate += "S7 Test;Siemens;S7-1500;CPU 1516;CPU;6ES7 516;DI 16x24VDC;"
					 "SM 521;6ES7 521;Digital input;0;DI;digital;bool;;X1;Dup\n";
		QVERIFY2(PlcIoImport::readCsvBytes(duplicate, QString(), &data, &error),
				 qPrintable(error));
		options.column_map = PlcIoImport::detectCatalogColumnMapping(data.headers);
		QVERIFY(PlcIoImport::buildCatalog(data, options, &error).isNull());
		QVERIFY(error.contains(QStringLiteral("Duplicate channel")));
	}

	void importDialogLoadsPreviewsAndApplies()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString path = dir.filePath(QStringLiteral("io.csv"));
		QFile file(path);
		QVERIFY(file.open(QIODevice::WriteOnly));
		QByteArray csv(CsvHeaders);
		csv += "Station_1;-K1;1;0;DI;digital;bool;%I0.0;Start_PB;Dialog function;Dialog comment;\n";
		csv += "Station_1;-K1;1;6;DI;digital;bool;%I0.6;Dialog_Input;New;New;\n";
		QCOMPARE(file.write(csv), csv.size());
		file.close();

		PlcIoImportDialog dialog(&project, path);
		auto *table = dialog.findChild<QTableWidget *>(
					QStringLiteral("plc_io_import_preview"));
		auto *apply = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_io_import_apply"));
		auto *channel_combo = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_io_import_mapping_channel"));
		QVERIFY(table && apply && channel_combo);
		QCOMPARE(dialog.tableData().rows.size(), 2);
		QCOMPARE(dialog.tableData().headers.size(), 12);
		QCOMPARE(channel_combo->currentData().toInt(), 3);
		QCOMPARE(table->rowCount(), 2);
		QCOMPARE(dialog.preview().update_count, 1);
		QCOMPARE(dialog.preview().create_count, 1);
		QVERIFY(apply->isEnabled());
		QTest::mouseClick(apply, Qt::LeftButton);
		QCOMPARE(dialog.result(), int(QDialog::Accepted));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Import I/O list"));
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		QCOMPARE(module.channels.size(), 7);
		QCOMPARE(module.channels.first().comment, QStringLiteral("Dialog comment"));
		QCOMPARE(module.channels.last().tag, QStringLiteral("Dialog_Input"));
		project.undoStack()->undo();
		QCOMPARE(project.plcManager().stations.first().devices.first()
				 .modules.first().channels.size(), 6);
	}

	void matchByTagAndAddress()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QByteArray csv(CsvHeaders);
		csv += "Other;Other;9;5;DI;digital;bool;;Start_PB;By tag;;\n";
		PlcTableData data;
		QString error;
		QVERIFY2(PlcIoImport::readCsvBytes(csv, QString(), &data, &error),
				 qPrintable(error));
		PlcIoImportOptions options;
		options.column_map = PlcIoImport::detectColumnMapping(data.headers);
		options.match_key = PlcIoMatchKey::Tag;
		PlcIoImportPreview preview =
				PlcIoImport::preview(project.plcManager(), data, options);
		QCOMPARE(preview.rows.first().state, PlcIoImportState::Update);
		QCOMPARE(preview.rows.first().channel.function_text,
				 QStringLiteral("By tag"));
		QCOMPARE(preview.rows.first().existing_channel_uuid,
				 project.plcManager().stations.first().devices.first()
				 .modules.first().channels.first().uuid);

		csv = CsvHeaders;
		csv += "Other;Other;9;5;DI;digital;bool;%Q0.0;By_Address;By address;;\n";
		QVERIFY2(PlcIoImport::readCsvBytes(csv, QString(), &data, &error),
				 qPrintable(error));
		options.column_map = PlcIoImport::detectColumnMapping(data.headers);
		options.match_key = PlcIoMatchKey::Address;
		preview = PlcIoImport::preview(project.plcManager(), data, options);
		QCOMPARE(preview.rows.first().state, PlcIoImportState::Update);
		QCOMPARE(preview.rows.first().channel.function_text,
				 QStringLiteral("By address"));
		QVERIFY(!preview.rows.first().existing_channel_uuid.isNull());
	}
};

QET_APP_TEST_MAIN(tst_plcioimport)
#include "tst_plcioimport.moc"
