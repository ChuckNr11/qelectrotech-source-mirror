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
#include "plcmanager/PlcAmlImport.h"
#include "plcmanager/PlcIoImport.h"
#include "plcmanager/ui/PlcIoImportDialog.h"
#include "qetproject.h"

#include <QFile>
#include <QPushButton>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

namespace {

QByteArray exampleAml()
{
	return QByteArrayLiteral(
		"<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
		"<CAEXFile xmlns=\"http://www.dke.de/CAEX\" "
		"xmlns:xsi=\"http://www.w3.org/2001/XMLSchema-instance\" "
		"SchemaVersion=\"3.0\">\n"
		" <InstanceHierarchy Name=\"PlantA\">\n"
		"  <InternalElement Name=\"Station_1\" "
		"RefBaseSystemUnitPath=\"PLC/Station\">\n"
		"   <Attribute Name=\"Plant\"><Value>=A1</Value></Attribute>\n"
		"   <Attribute Name=\"Location\"><Value>+L1</Value></Attribute>\n"
		"   <InternalElement Name=\"-K1\" RefBaseSystemUnitPath=\"PLC/Device\">\n"
		"    <Attribute Name=\"Type\"><Value>CPU 1516-3</Value></Attribute>\n"
		"    <InternalElement Name=\"DI 16x24VDC\" "
		"RefBaseSystemUnitPath=\"PLC/Module\">\n"
		"     <Attribute Name=\"Slot\"><Value>1</Value></Attribute>\n"
		"     <Attribute Name=\"Type\"><Value>SM 521</Value></Attribute>\n"
		"     <Attribute Name=\"OrderNumber\"><Value>6ES7 521-1BH00-0AB0</Value></Attribute>\n"
		"     <InternalElement Name=\"Input 0\" "
		"RefBaseSystemUnitPath=\"PLC/Channel\">\n"
		"      <Attribute Name=\"Channel\"><Value>0</Value></Attribute>\n"
		"      <Attribute Name=\"IOType\"><Value>DI</Value></Attribute>\n"
		"      <Attribute Name=\"SignalKind\"><Value>digital</Value></Attribute>\n"
		"      <Attribute Name=\"DataType\"><Value>bool</Value></Attribute>\n"
		"      <Attribute Name=\"Address\"><Value>%I0.0</Value></Attribute>\n"
		"      <Attribute Name=\"Tag\"><Value>Start_PB</Value></Attribute>\n"
		"      <Attribute Name=\"FunctionText\"><Value>Start</Value></Attribute>\n"
		"      <Attribute Name=\"Comment\"><Value>Button</Value></Attribute>\n"
		"      <Attribute Name=\"Terminal\"><Value>X1</Value></Attribute>\n"
		"     </InternalElement>\n"
		"     <InternalElement Name=\"Input 1\" "
		"RefBaseSystemUnitPath=\"PLC/Channel\">\n"
		"      <Attribute Name=\"Channel\"><Value>1</Value></Attribute>\n"
		"      <Attribute Name=\"IOType\"><Value>DI</Value></Attribute>\n"
		"      <Attribute Name=\"SignalKind\"><Value>digital</Value></Attribute>\n"
		"      <Attribute Name=\"DataType\"><Value>bool</Value></Attribute>\n"
		"      <Attribute Name=\"Address\"><Value>%I0.1</Value></Attribute>\n"
		"      <Attribute Name=\"Tag\"><Value>Stop_PB</Value></Attribute>\n"
		"      <Attribute Name=\"FunctionText\"><Value>Stop</Value></Attribute>\n"
		"      <Attribute Name=\"Comment\"><Value>Button</Value></Attribute>\n"
		"      <Attribute Name=\"Terminal\"><Value>X2</Value></Attribute>\n"
		"     </InternalElement>\n"
		"    </InternalElement>\n"
		"   </InternalElement>\n"
		"  </InternalElement>\n"
		" </InstanceHierarchy>\n"
		"</CAEXFile>\n");
}

} // namespace

class tst_plcaml : public QObject
{
	Q_OBJECT

private slots:
	void readsAmlHierarchyIntoTableRows()
	{
		PlcTableData data;
		QString error;
		QVERIFY2(PlcAmlImport::readXml(exampleAml(), QStringLiteral("project.aml"),
									   &data, &error), qPrintable(error));
		QCOMPARE(data.headers.size(), 17);
		QCOMPARE(data.rows.size(), 2);
		QCOMPARE(data.row_numbers.size(), 2);
		QCOMPARE(data.rows.at(0).at(0), QStringLiteral("Station_1"));
		QCOMPARE(data.rows.at(0).at(1), QStringLiteral("=A1"));
		QCOMPARE(data.rows.at(0).at(2), QStringLiteral("+L1"));
		QCOMPARE(data.rows.at(0).at(3), QStringLiteral("-K1"));
		QCOMPARE(data.rows.at(0).at(4), QStringLiteral("1"));
		QCOMPARE(data.rows.at(0).at(5), QStringLiteral("DI 16x24VDC"));
		QCOMPARE(data.rows.at(0).at(6), QStringLiteral("SM 521"));
		QCOMPARE(data.rows.at(0).at(7), QStringLiteral("6ES7 521-1BH00-0AB0"));
		QCOMPARE(data.rows.at(0).at(8), QStringLiteral("0"));
		QCOMPARE(data.rows.at(0).at(9), QStringLiteral("input"));
		QCOMPARE(data.rows.at(0).at(10), QStringLiteral("digital"));
		QCOMPARE(data.rows.at(0).at(11), QStringLiteral("bool"));
		QCOMPARE(data.rows.at(0).at(12), QStringLiteral("%I0.0"));
		QCOMPARE(data.rows.at(0).at(13), QStringLiteral("Start_PB"));
		QCOMPARE(data.rows.at(0).at(14), QStringLiteral("Start"));
		QCOMPARE(data.rows.at(0).at(15), QStringLiteral("Button"));
		QCOMPARE(data.rows.at(0).at(16), QStringLiteral("X1"));
		const QHash<QString, int> mapping =
				PlcIoImport::detectColumnMapping(data.headers);
		QCOMPARE(mapping.value(QStringLiteral("station")), 0);
		QCOMPARE(mapping.value(QStringLiteral("plant")), 1);
		QCOMPARE(mapping.value(QStringLiteral("location")), 2);
		QCOMPARE(mapping.value(QStringLiteral("device")), 3);
		QCOMPARE(mapping.value(QStringLiteral("slot")), 4);
		QCOMPARE(mapping.value(QStringLiteral("module")), 5);
		QCOMPARE(mapping.value(QStringLiteral("type")), 6);
		QCOMPARE(mapping.value(QStringLiteral("order_number")), 7);
		QCOMPARE(mapping.value(QStringLiteral("channel")), 8);
		QCOMPARE(mapping.value(QStringLiteral("io_type")), 9);
		QCOMPARE(mapping.value(QStringLiteral("signal_kind")), 10);
		QCOMPARE(mapping.value(QStringLiteral("data_type")), 11);
		QCOMPARE(mapping.value(QStringLiteral("address")), 12);
		QCOMPARE(mapping.value(QStringLiteral("tag")), 13);
		QCOMPARE(mapping.value(QStringLiteral("function_text")), 14);
		QCOMPARE(mapping.value(QStringLiteral("comment")), 15);
		QCOMPARE(mapping.value(QStringLiteral("terminal")), 16);
	}

	void amlImportUsesP8PreviewAndUndo()
	{
		PlcTableData data;
		QString error;
		QVERIFY2(PlcAmlImport::readXml(exampleAml(), QStringLiteral("project.aml"),
									   &data, &error), qPrintable(error));
		QETProject project;
		project.undoStack()->clear();
		PlcIoImportOptions options;
		options.column_map = PlcIoImport::detectColumnMapping(data.headers);
		const PlcIoImportPreview preview =
				PlcIoImport::preview(project.plcManager(), data, options);
		QCOMPARE(preview.create_count, 2);
		QCOMPARE(preview.error_count, 0);
		QCOMPARE(preview.conflict_count, 0);
		QVERIFY2(PlcIoImport::apply(&project, preview, &error),
				 qPrintable(error));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Import I/O list"));
		const PlcManager &manager = project.plcManager();
		QCOMPARE(manager.stations.size(), 1);
		const PlcStation &station = manager.stations.first();
		QCOMPARE(station.name, QStringLiteral("Station_1"));
		QCOMPARE(station.plant, QStringLiteral("=A1"));
		QCOMPARE(station.location, QStringLiteral("+L1"));
		QCOMPARE(station.devices.size(), 1);
		const PlcDevice &device = station.devices.first();
		QCOMPARE(device.name, QStringLiteral("-K1"));
		QCOMPARE(device.modules.size(), 1);
		const PlcModule &module = device.modules.first();
		QCOMPARE(module.name, QStringLiteral("DI 16x24VDC"));
		QCOMPARE(module.position, QStringLiteral("1"));
		QCOMPARE(module.type, QStringLiteral("SM 521"));
		QCOMPARE(module.order_number, QStringLiteral("6ES7 521-1BH00-0AB0"));
		QCOMPARE(module.channels.size(), 2);
		const PlcChannel &first = module.channels.at(0);
		QCOMPARE(first.number, 0);
		QCOMPARE(first.io_type, QStringLiteral("input"));
		QCOMPARE(first.signal_kind, QStringLiteral("digital"));
		QCOMPARE(first.data_type, QStringLiteral("bool"));
		QCOMPARE(first.address, QStringLiteral("%I0.0"));
		QCOMPARE(first.tag, QStringLiteral("Start_PB"));
		QCOMPARE(first.function_text, QStringLiteral("Start"));
		QCOMPARE(first.comment, QStringLiteral("Button"));
		QVERIFY(!first.terminal_uuid.isNull());
		QCOMPARE(module.terminals.size(), 2);
		QCOMPARE(module.channels.at(1).tag, QStringLiteral("Stop_PB"));
		project.undoStack()->undo();
		QVERIFY(project.plcManager().stations.isEmpty());
	}

	void amlxAndImportDialogLoadAml()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString amlx_path = dir.filePath(QStringLiteral("project.amlx"));
		QList<QetZip::Entry> entries;
		entries << QetZip::Entry{QStringLiteral("content.aml"), exampleAml(), true};
		QString error;
		QVERIFY2(QetZip::write(amlx_path, entries, &error), qPrintable(error));
		PlcTableData data;
		QVERIFY2(PlcAmlImport::readFile(amlx_path, &data, &error),
				 qPrintable(error));
		QCOMPARE(data.rows.size(), 2);
		QCOMPARE(data.rows.first().at(13), QStringLiteral("Start_PB"));

		const QString aml_path = dir.filePath(QStringLiteral("project.aml"));
		QFile file(aml_path);
		QVERIFY(file.open(QIODevice::WriteOnly));
		QCOMPARE(file.write(exampleAml()), exampleAml().size());
		file.close();
		QETProject project;
		project.undoStack()->clear();
		PlcIoImportDialog dialog(&project, aml_path);
		auto *table = dialog.findChild<QTableWidget *>(
					QStringLiteral("plc_io_import_preview"));
		auto *apply = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_io_import_apply"));
		QVERIFY(table && apply);
		QCOMPARE(table->rowCount(), 2);
		QCOMPARE(dialog.preview().create_count, 2);
		QVERIFY(apply->isEnabled());
		QTest::mouseClick(apply, Qt::LeftButton);
		QCOMPARE(dialog.result(), int(QDialog::Accepted));
		QCOMPARE(project.plcManager().stations.first().devices.first()
				 .modules.first().channels.size(), 2);
	}

	void invalidAmlIsRejected()
	{
		PlcTableData data;
		QString error;
		QVERIFY(!PlcAmlImport::readXml(QByteArrayLiteral("<CAEXFile>"),
									   QStringLiteral("bad.aml"), &data, &error));
		QVERIFY(!error.isEmpty());
		QVERIFY(!PlcAmlImport::readXml(
					QByteArrayLiteral("<CAEXFile><InstanceHierarchy/></CAEXFile>"),
					QStringLiteral("empty.aml"), &data, &error));
		QVERIFY(!error.isEmpty());
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString amlx_path = dir.filePath(QStringLiteral("empty.amlx"));
		QList<QetZip::Entry> entries;
		entries << QetZip::Entry{QStringLiteral("readme.txt"),
			QByteArrayLiteral("no aml"), true};
		QVERIFY(QetZip::write(amlx_path, entries, &error));
		QVERIFY(!PlcAmlImport::readFile(amlx_path, &data, &error));
		QVERIFY(error.contains(QStringLiteral(".aml")));
	}
};

QET_APP_TEST_MAIN(tst_plcaml)
#include "tst_plcaml.moc"
