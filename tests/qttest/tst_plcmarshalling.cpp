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
#include "plcmanager/PlcMarshalling.h"
#include "plcmanager/PlcModel.h"
#include "plcmanager/PlcReports.h"
#include "plcmanager/ui/PlcMarshallingDialog.h"
#include "properties/elementdata.h"
#include "qetapptest.h"
#include "qetproject.h"
#include "TerminalStrip/realterminal.h"
#include "TerminalStrip/terminalstrip.h"

#include <QTableWidget>
#include <QtTest>

namespace {

PlcChannel makeChannel()
{
	PlcChannel channel;
	channel.uuid = QUuid::createUuid();
	channel.number = 0;
	channel.io_type = QStringLiteral("input");
	channel.signal_kind = QStringLiteral("digital");
	channel.data_type = QStringLiteral("bool");
	channel.address = QStringLiteral("%I0.0");
	channel.address_offset = 0;
	channel.address_length = 1;
	channel.tag = QStringLiteral("Start_PB");
	channel.function_text = QStringLiteral("Start");
	return channel;
}

struct MarshallingFixture
{
	QETProject project;
	PlcChannel channel;
	TerminalStrip *strip = nullptr;
	QSharedPointer<RealTerminal> terminal;
	PlcExternalTerminal available;

	bool build()
	{
		project.addNewDiagram();
		PlcManager manager;
		PlcStation station;
		station.uuid = QUuid::createUuid();
		station.name = QStringLiteral("Station_A");
		station.plant = QStringLiteral("=FACTORY");
		station.location = QStringLiteral("+CP1");
		PlcDevice device;
		device.uuid = QUuid::createUuid();
		device.kind = QStringLiteral("cpu");
		device.name = QStringLiteral("-K1");
		device.label = QStringLiteral("-K1");
		PlcModule module;
		module.uuid = QUuid::createUuid();
		module.name = QStringLiteral("DI 16x24VDC");
		module.position = QStringLiteral("1");
		channel = makeChannel();
		module.channels = {channel};
		device.modules = {module};
		station.devices = {device};
		manager.stations = {station};
		project.setPlcManager(manager);

		strip = project.newTerminalStrip(QStringLiteral("=FACTORY"),
										 QStringLiteral("+CP1"),
										 QStringLiteral("X1"));
		if (!strip)
			return false;
		ElementData data;
		data.m_informations.addValue(QStringLiteral("label"), QStringLiteral("X1:1"));
		terminal = RealTerminal::createSpare(data);
		if (!strip->addTerminal(terminal))
			return false;
		const QList<PlcExternalTerminal> terminals =
				PlcMarshalling::availableTerminals(&project);
		if (terminals.isEmpty())
			return false;
		available = terminals.first();
		return true;
	}
};

PlcTerminalRef refFor(const MarshallingFixture &fixture, const QString &comment)
{
	PlcTerminalRef ref;
	ref.uuid = QUuid::createUuid();
	ref.channel_uuid = fixture.channel.uuid;
	ref.strip_uuid = fixture.available.strip_uuid;
	ref.terminal_uuid = fixture.available.terminal_uuid;
	ref.element_uuid = fixture.available.element_uuid;
	ref.role = QStringLiteral("marshalling");
	ref.comment = comment;
	return ref;
}

} // namespace

class tst_plcmarshalling : public QObject
{
	Q_OBJECT

private slots:
	void assignmentsAreUndoable()
	{
		MarshallingFixture fixture;
		QVERIFY(fixture.build());
		QCOMPARE(fixture.available.strip_uuid, fixture.strip->uuid());
		QCOMPARE(fixture.available.strip_name, QStringLiteral("X1"));
		QCOMPARE(fixture.available.label, QStringLiteral("X1:1"));
		QVERIFY(!fixture.available.element_uuid.isNull());

		QString error;
		const PlcTerminalRef ref = refFor(fixture, QStringLiteral("X1:1"));
		const QUuid ref_uuid = PlcMarshalling::addRef(&fixture.project, ref, &error);
		QVERIFY2(!ref_uuid.isNull(), qPrintable(error));
		QCOMPARE(fixture.project.plcManager().terminal_refs.size(), 1);
		QCOMPARE(PlcMarshalling::refsForChannel(
					 &fixture.project, fixture.channel.uuid).size(), 1);
		// Assigning the identical mapping again is a no-op.
		QCOMPARE(PlcMarshalling::addRef(&fixture.project, ref, &error), ref_uuid);
		QCOMPARE(fixture.project.plcManager().terminal_refs.size(), 1);

		fixture.project.undoStack()->undo();
		QVERIFY(fixture.project.plcManager().terminal_refs.isEmpty());
		fixture.project.undoStack()->redo();
		QCOMPARE(fixture.project.plcManager().terminal_refs.size(), 1);

		PlcTerminalRef updated = fixture.project.plcManager().terminal_refs.first();
		updated.role = QStringLiteral("signal");
		updated.comment = QStringLiteral("Signal X1:1");
		QVERIFY2(PlcMarshalling::updateRef(&fixture.project, updated, &error),
				 qPrintable(error));
		QCOMPARE(fixture.project.plcManager().terminal_refs.first().role,
				 QStringLiteral("signal"));
		fixture.project.undoStack()->undo();
		QCOMPARE(fixture.project.plcManager().terminal_refs.first().role,
				 QStringLiteral("marshalling"));
		fixture.project.undoStack()->redo();

		QVERIFY2(PlcMarshalling::removeRef(&fixture.project, ref_uuid, &error),
				 qPrintable(error));
		QVERIFY(fixture.project.plcManager().terminal_refs.isEmpty());
		fixture.project.undoStack()->undo();
		QCOMPARE(fixture.project.plcManager().terminal_refs.size(), 1);

		PlcTerminalRef bad = ref;
		bad.uuid = QUuid::createUuid();
		bad.channel_uuid = QUuid::createUuid();
		QVERIFY(PlcMarshalling::addRef(&fixture.project, bad, &error).isNull());
		QVERIFY(!error.isEmpty());
	}

	void marshallingViewAndReportListAssignments()
	{
		MarshallingFixture fixture;
		QVERIFY(fixture.build());
		QString error;
		const PlcTerminalRef ref = refFor(fixture, QStringLiteral("X1:1"));
		QVERIFY(!PlcMarshalling::addRef(&fixture.project, ref, &error).isNull());
		fixture.project.dataBase()->updateDB();

		const PlcReports::Table table = PlcReports::read(&fixture.project,
				QStringLiteral("marshalling"),
				{QStringLiteral("station_name"), QStringLiteral("device_name"),
				 QStringLiteral("tag"), QStringLiteral("address"),
				 QStringLiteral("hardware_terminal"), QStringLiteral("strip_name"),
				 QStringLiteral("terminal_label"), QStringLiteral("role"),
				 QStringLiteral("comment")});
		QVERIFY2(table.error.isEmpty(), qPrintable(table.error));
		QCOMPARE(table.rows.size(), 1);
		const auto value = [&table](const QString &key) {
			const int index = table.column_keys.indexOf(key);
			return index >= 0 ? table.rows.first().value(index) : QString();
		};
		QCOMPARE(value(QStringLiteral("station_name")), QStringLiteral("Station_A"));
		QCOMPARE(value(QStringLiteral("device_name")), QStringLiteral("-K1"));
		QCOMPARE(value(QStringLiteral("tag")), QStringLiteral("Start_PB"));
		QCOMPARE(value(QStringLiteral("address")), QStringLiteral("%I0.0"));
		QCOMPARE(value(QStringLiteral("strip_name")), QStringLiteral("X1"));
		QCOMPARE(value(QStringLiteral("role")), QStringLiteral("marshalling"));
		QCOMPARE(value(QStringLiteral("comment")), QStringLiteral("X1:1"));
		QVERIFY(!value(QStringLiteral("terminal_label")).isEmpty());
	}

	void dialogAssignsUpdatesAndRemoves()
	{
		MarshallingFixture fixture;
		QVERIFY(fixture.build());
		PlcMarshallingDialog dialog(&fixture.project, fixture.channel.uuid,
									fixture.available.element_uuid);
		QVERIFY(dialog.terminalCount() >= 1);
		dialog.setExternalTerminal(0);
		dialog.setRole(QStringLiteral("marshalling"));
		dialog.setComment(QStringLiteral("X1:1"));
		QVERIFY2(dialog.assign(), qPrintable(dialog.statusText()));
		QCOMPARE(dialog.refs().size(), 1);
		QCOMPARE(fixture.project.plcManager().terminal_refs.size(), 1);
		auto *table = dialog.findChild<QTableWidget *>(
					QStringLiteral("plc_marshalling_refs"));
		QVERIFY(table);
		QCOMPARE(table->rowCount(), 1);

		dialog.selectRefRow(0);
		dialog.setRole(QStringLiteral("signal"));
		QVERIFY(dialog.assign());
		QCOMPARE(dialog.refs().size(), 1);
		QCOMPARE(fixture.project.plcManager().terminal_refs.first().role,
				 QStringLiteral("signal"));
		QVERIFY(dialog.removeSelectedRef());
		QCOMPARE(dialog.refs().size(), 0);
		QVERIFY(fixture.project.plcManager().terminal_refs.isEmpty());
		fixture.project.undoStack()->undo();
		QCOMPARE(fixture.project.plcManager().terminal_refs.size(), 1);

		// A symbol picked in the drawing that is not a strip terminal can
		// still be assigned.
		const QUuid picked = QUuid::createUuid();
		PlcMarshallingDialog picked_dialog(&fixture.project,
										   fixture.channel.uuid, picked);
		QCOMPARE(picked_dialog.terminalCount(), dialog.terminalCount() + 1);
		QCOMPARE(picked_dialog.selectedTerminalIndex(),
				 picked_dialog.terminalCount() - 1);
		picked_dialog.setComment(QStringLiteral("picked"));
		QVERIFY(picked_dialog.assign());
		QCOMPARE(fixture.project.plcManager().terminal_refs.size(), 2);
		QVERIFY(fixture.project.plcManager().terminal_refs.last()
				.element_uuid == picked);
	}
};

QET_APP_TEST_MAIN(tst_plcmarshalling)
#include "tst_plcmarshalling.moc"
