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
#include "plcmanager/PlcEditService.h"
#include "plcmanager/PlcManagerCommand.h"
#include "plcmanager/PlcNavigatorModel.h"
#include "plcmanager/ui/PlcEditorDialog.h"
#include "plcmanager/ui/PlcNavigatorDockWidget.h"
#include "qetapptest.h"
#include "qetproject.h"

#include <QComboBox>
#include <QLineEdit>
#include <QPushButton>
#include <QSqlQuery>
#include <QTableWidget>
#include <QToolButton>
#include <QUndoStack>
#include <QUuid>
#include <QtTest>

namespace {

const PlcChannel *findChannelByTag(const PlcManager &manager, const QString &tag)
{
	for (const PlcStation &station : manager.stations)
		for (const PlcDevice &device : station.devices)
			for (const PlcModule &module : device.modules)
				for (const PlcChannel &channel : module.channels)
					if (channel.tag == tag)
						return &channel;
	return nullptr;
}

QSet<QUuid> channelUuids(const PlcModule &module)
{
	QSet<QUuid> uuids;
	for (const PlcChannel &channel : module.channels)
		uuids.insert(channel.uuid);
	return uuids;
}

bool stationHasDevice(const PlcStation &station, const QUuid &uuid)
{
	for (const PlcDevice &device : station.devices)
		if (device.uuid == uuid) return true;
	return false;
}

bool deviceHasModule(const PlcDevice &device, const QUuid &uuid)
{
	for (const PlcModule &module : device.modules)
		if (module.uuid == uuid) return true;
	return false;
}

bool moduleHasChannel(const PlcModule &module, const QUuid &uuid)
{
	for (const PlcChannel &channel : module.channels)
		if (channel.uuid == uuid) return true;
	return false;
}

} // namespace

/**
	@brief The tst_plcediting class
	P4: create/edit/delete/rename/copy/move of PLC model objects through
	PlcEditService with one undo step each, macro editing of several
	channels, the properties dialog validation and the dock edit actions.
*/
class tst_plcediting : public QObject
{
	Q_OBJECT

private slots:
	void initTestCase()
	{
		QETProject::setBackupEnabled(false);
	}

	void lifecycleCreateEditDuplicateDeleteWithUndo()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QUndoStack *stack = project.undoStack();
		const int initial_stations = project.plcManager().stations.size();
		QCOMPARE(initial_stations, 1);

		PlcStation station;
		station.name = QStringLiteral("Station_2");
		const QUuid station_uuid = PlcEditService::addStation(&project, station);
		QVERIFY(!station_uuid.isNull());
		QCOMPARE(project.plcManager().stations.size(), initial_stations + 1);
		QVERIFY(project.plcManager().station(station_uuid));
		QCOMPARE(stack->undoText(), QStringLiteral("Add station"));
		const int after_add_station = stack->index();
		QCOMPARE(after_add_station, 1);

		stack->undo();
		QVERIFY(!project.plcManager().station(station_uuid));
		QCOMPARE(project.plcManager().stations.size(), initial_stations);
		stack->redo();
		QVERIFY(project.plcManager().station(station_uuid));

		PlcDevice device;
		device.kind = QStringLiteral("cpu");
		device.name = QStringLiteral("-K2");
		const QUuid device_uuid =
				PlcEditService::addDevice(&project, station_uuid, device);
		QVERIFY(!device_uuid.isNull());
		QVERIFY(project.plcManager().device(device_uuid));
		QCOMPARE(stack->undoText(), QStringLiteral("Add device"));

		PlcModule module;
		module.name = QStringLiteral("DI 8x24VDC");
		module.type = QStringLiteral("SM 131");
		const QUuid module_uuid =
				PlcEditService::addModule(&project, device_uuid, module);
		QVERIFY(!module_uuid.isNull());
		const PlcModule *added_module = project.plcManager().module(module_uuid);
		QVERIFY(added_module);
		QCOMPARE(added_module->position, QStringLiteral("1"));
		QCOMPARE(stack->undoText(), QStringLiteral("Add module"));

		PlcChannel channel;
		channel.number = 0;
		channel.io_type = QStringLiteral("input");
		channel.signal_kind = QStringLiteral("digital");
		channel.data_type = QStringLiteral("bool");
		channel.address = QStringLiteral("%I1.0");
		channel.tag = QStringLiteral("Tag1");
		const QUuid channel_uuid =
				PlcEditService::addChannel(&project, module_uuid, channel);
		QVERIFY(!channel_uuid.isNull());
		QVERIFY(project.plcManager().channel(channel_uuid));
		QCOMPARE(stack->undoText(), QStringLiteral("Add channel"));

		const PlcChannel *before_edit = project.plcManager().channel(channel_uuid);
		QVERIFY(before_edit);
		PlcChannel changed = *before_edit;
		changed.tag = QStringLiteral("Tag_Edited");
		changed.address = QStringLiteral("%I1.1");
		changed.status = QStringLiteral("checked");
		QVERIFY(PlcEditService::editChannel(&project, changed));
		QCOMPARE(project.plcManager().channel(channel_uuid)->tag,
				 QStringLiteral("Tag_Edited"));
		QCOMPARE(stack->undoText(), QStringLiteral("Edit channel"));
		const int after_edit = stack->index();
		stack->undo();
		QCOMPARE(project.plcManager().channel(channel_uuid)->tag,
				 QStringLiteral("Tag1"));
		stack->redo();
		QCOMPARE(project.plcManager().channel(channel_uuid)->tag,
				 QStringLiteral("Tag_Edited"));
		QCOMPARE(stack->index(), after_edit);

		PlcChannel second = channel;
		second.tag = QStringLiteral("Tag2");
		second.number = 1;
		second.address = QStringLiteral("%I1.2");
		const QUuid second_uuid =
				PlcEditService::addChannel(&project, module_uuid, second);
		QVERIFY(!second_uuid.isNull());
		const PlcChannel *second_source = project.plcManager().channel(second_uuid);
		QVERIFY(second_source);
		PlcChannel edit_a = *project.plcManager().channel(channel_uuid);
		PlcChannel edit_b = *second_source;
		edit_a.status = QStringLiteral("batch");
		edit_b.status = QStringLiteral("batch");
		const int before_batch = stack->index();
		QVERIFY(PlcEditService::editChannels(&project, {edit_a, edit_b}));
		QCOMPARE(stack->index(), before_batch + 1);
		QCOMPARE(stack->undoText(), QStringLiteral("Edit channels"));
		QCOMPARE(project.plcManager().channel(channel_uuid)->status,
				 QStringLiteral("batch"));
		QCOMPARE(project.plcManager().channel(second_uuid)->status,
				 QStringLiteral("batch"));
		stack->undo();
		QVERIFY(project.plcManager().channel(channel_uuid)->status
				!= QStringLiteral("batch"));
		QVERIFY(project.plcManager().channel(second_uuid)->status
				!= QStringLiteral("batch"));
		stack->redo();

		const PlcModule duplicate_module_source = *project.plcManager().module(module_uuid);
		const QUuid duplicate_channel =
				PlcEditService::duplicateChannel(&project, channel_uuid);
		QVERIFY(!duplicate_channel.isNull());
		QVERIFY(duplicate_channel != channel_uuid);
		QCOMPARE(project.plcManager().module(module_uuid)->channels.size(), 3);
		QCOMPARE(stack->undoText(), QStringLiteral("Duplicate channel"));
		stack->undo();
		QCOMPARE(project.plcManager().module(module_uuid)->channels.size(), 2);

		const QUuid duplicate_module =
				PlcEditService::duplicateModule(&project, module_uuid);
		QVERIFY(!duplicate_module.isNull());
		QVERIFY(duplicate_module != module_uuid);
		const PlcModule *module_copy = project.plcManager().module(duplicate_module);
		QVERIFY(module_copy);
		QVERIFY(!channelUuids(*module_copy)
				.intersects(channelUuids(duplicate_module_source)));
		QCOMPARE(stack->undoText(), QStringLiteral("Duplicate module"));
		stack->undo();
		QVERIFY(!project.plcManager().module(duplicate_module));

		const QUuid duplicate_device =
				PlcEditService::duplicateDevice(&project, device_uuid);
		QVERIFY(!duplicate_device.isNull());
		QVERIFY(duplicate_device != device_uuid);
		const PlcDevice *device_copy = project.plcManager().device(duplicate_device);
		QVERIFY(device_copy);
		QVERIFY(device_copy->modules.first().uuid != module_uuid);
		QCOMPARE(stack->undoText(), QStringLiteral("Duplicate device"));
		stack->undo();
		QVERIFY(!project.plcManager().device(duplicate_device));

		const QUuid duplicate_station =
				PlcEditService::duplicateStation(&project, station_uuid);
		QVERIFY(!duplicate_station.isNull());
		QVERIFY(duplicate_station != station_uuid);
		const PlcStation *station_copy = project.plcManager().station(duplicate_station);
		QVERIFY(station_copy);
		QVERIFY(station_copy->devices.first().uuid != device_uuid);
		QCOMPARE(stack->undoText(), QStringLiteral("Duplicate station"));
		stack->undo();
		QVERIFY(!project.plcManager().station(duplicate_station));

		PlcManager with_placement = project.plcManager();
		PlcPlacement placement;
		placement.uuid = QUuid::createUuid();
		placement.model_uuid = channel_uuid;
		with_placement.placements.append(placement);
		project.setPlcManager(with_placement);
		QVERIFY(PlcEditService::removeChannel(&project, channel_uuid));
		QCOMPARE(stack->undoText(), QStringLiteral("Delete channel"));
		QVERIFY(!project.plcManager().channel(channel_uuid));
		QVERIFY(!project.plcManager().placements.isEmpty());
		QCOMPARE(PlcNavigatorQuery(project.plcManager()).orphanPlacementCount(), 1);
		stack->undo();
		QVERIFY(project.plcManager().channel(channel_uuid));
		QCOMPARE(PlcNavigatorQuery(project.plcManager()).orphanPlacementCount(), 0);

		const QUuid third_uuid = PlcEditService::addChannel(
					&project, module_uuid, second);
		const QUuid fourth_uuid = PlcEditService::addChannel(
					&project, module_uuid, second);
		QVERIFY(!third_uuid.isNull() && !fourth_uuid.isNull());
		const int before_remove_many = stack->index();
		QVERIFY(PlcEditService::removeChannels(
					&project, {channel_uuid, second_uuid}));
		QCOMPARE(stack->index(), before_remove_many + 1);
		QCOMPARE(stack->undoText(), QStringLiteral("Delete channels"));
		QVERIFY(!project.plcManager().channel(channel_uuid));
		QVERIFY(!project.plcManager().channel(second_uuid));
		QCOMPARE(project.plcManager().module(module_uuid)->channels.size(), 2);
		stack->undo();
		QVERIFY(project.plcManager().channel(channel_uuid));
		QVERIFY(project.plcManager().channel(second_uuid));

		project.dataBase()->updateDB();
		QString error;
		QSqlQuery query = project.dataBase()->newQuery(
					QStringLiteral("SELECT comment FROM qet_plc_stations "
								   "WHERE station_uuid = '%1'")
							.arg(station_uuid.toString()), &error);
		QVERIFY2(error.isEmpty(), qPrintable(error));
			//The station was undone and redone above: it exists now
		QVERIFY(query.next());

		QVERIFY(PlcEditService::removeModule(&project, module_uuid));
		QCOMPARE(stack->undoText(), QStringLiteral("Delete module"));
		QVERIFY(!project.plcManager().module(module_uuid));
		stack->undo();
		QVERIFY(project.plcManager().module(module_uuid));

		QVERIFY(PlcEditService::removeDevice(&project, device_uuid));
		QCOMPARE(stack->undoText(), QStringLiteral("Delete device"));
		QVERIFY(!project.plcManager().device(device_uuid));
		stack->undo();
		QVERIFY(project.plcManager().device(device_uuid));

		QVERIFY(PlcEditService::removeStation(&project, station_uuid));
		QCOMPARE(stack->undoText(), QStringLiteral("Delete station"));
		QVERIFY(!project.plcManager().station(station_uuid));
		stack->undo();
		QVERIFY(project.plcManager().station(station_uuid));
	}

	void moveNodesAndCatalogAndMergeFlags()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcManager &manager = project.plcManager();
		const QUuid station1_uuid = manager.stations.first().uuid;
		const QUuid cpu_uuid = manager.stations.first().devices.at(0).uuid;
		const QUuid remote_uuid = manager.stations.first().devices.at(1).uuid;
		const QUuid cpu_di_uuid = manager.stations.first().devices.at(0).modules.at(0).uuid;
		const QUuid cpu_ai_uuid = manager.stations.first().devices.at(0).modules.at(1).uuid;
		const QUuid first_channel_uuid =
				manager.stations.first().devices.at(0).modules.at(0).channels.at(0).uuid;
		const QUuid second_channel_uuid =
				manager.stations.first().devices.at(0).modules.at(0).channels.at(1).uuid;

		QVERIFY(!PlcEditService::moveChannelBy(&project, first_channel_uuid, -1));
		QVERIFY(PlcEditService::moveChannelBy(&project, first_channel_uuid, 1));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Move channel"));
		const PlcModule *moved_module = project.plcManager().module(cpu_di_uuid);
		QCOMPARE(moved_module->channels.at(0).uuid, second_channel_uuid);
		QCOMPARE(moved_module->channels.at(1).uuid, first_channel_uuid);
		project.undoStack()->undo();
		QCOMPARE(project.plcManager().module(cpu_di_uuid)->channels.at(0).uuid,
				 first_channel_uuid);

		QVERIFY(PlcEditService::moveChannel(&project, first_channel_uuid,
											cpu_ai_uuid, 0));
		QVERIFY(!moduleHasChannel(
					*project.plcManager().module(cpu_di_uuid), first_channel_uuid));
		QCOMPARE(project.plcManager().module(cpu_ai_uuid)->channels.first().uuid,
				 first_channel_uuid);
		project.undoStack()->undo();
		QCOMPARE(project.plcManager().module(cpu_di_uuid)->channels.first().uuid,
				 first_channel_uuid);

		QVERIFY(PlcEditService::moveModule(&project, cpu_di_uuid, remote_uuid, 0));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Move module"));
		QCOMPARE(project.plcManager().device(remote_uuid)->modules.first().uuid,
				 cpu_di_uuid);
		QVERIFY(!deviceHasModule(*project.plcManager().device(cpu_uuid), cpu_di_uuid));
		project.undoStack()->undo();
		QVERIFY(deviceHasModule(*project.plcManager().device(cpu_uuid), cpu_di_uuid));

		PlcStation station2;
		station2.name = QStringLiteral("Station_2");
		const QUuid station2_uuid = PlcEditService::addStation(&project, station2);
		QVERIFY(PlcEditService::moveDevice(&project, remote_uuid, station2_uuid));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Move device"));
		QVERIFY(stationHasDevice(*project.plcManager().station(station2_uuid),
								 remote_uuid));
		QVERIFY(!stationHasDevice(*project.plcManager().station(station1_uuid),
								  remote_uuid));
		project.undoStack()->undo();
		QVERIFY(stationHasDevice(*project.plcManager().station(station1_uuid),
								 remote_uuid));

		QVERIFY(PlcEditService::moveStation(&project, station2_uuid, 0));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Move station"));
		QCOMPARE(project.plcManager().stations.first().uuid, station2_uuid);
		project.undoStack()->undo();
		QCOMPARE(project.plcManager().stations.first().uuid, station1_uuid);

		QVERIFY(PlcEditService::moveStationBy(&project, station2_uuid, -1));
		QCOMPARE(project.plcManager().stations.first().uuid, station2_uuid);
		project.undoStack()->undo();
		QCOMPARE(project.plcManager().stations.first().uuid, station1_uuid);

		QVERIFY(!PlcEditService::moveStationBy(&project, QUuid::createUuid(), 1));
		QVERIFY(!PlcEditService::moveDevice(&project, remote_uuid,
										   QUuid::createUuid()));

		const PlcCatalog catalog = PlcCatalog::siemensS7Example();
		const PlcCatalogModule *catalog_module = catalog.moduleByOrderNumber(
					QStringLiteral("6ES7 531-7KF00-0AB0"));
		QVERIFY(catalog_module);
		const QUuid from_catalog = PlcEditService::addModuleFromCatalog(
					&project, cpu_uuid, catalog, catalog_module->uuid);
		QVERIFY(!from_catalog.isNull());
		const PlcModule *snapshot = project.plcManager().module(from_catalog);
		QVERIFY(snapshot);
		QCOMPARE(snapshot->catalog_uuid, catalog.uuid);
		QCOMPARE(snapshot->catalog_module_uuid, catalog_module->uuid);
		QCOMPARE(snapshot->channels.size(), 8);
		QCOMPARE(project.undoStack()->undoText(),
				 QStringLiteral("Add module from catalog"));
		project.undoStack()->undo();
		QVERIFY(!project.plcManager().module(from_catalog));

		const PlcCatalogDevice *catalog_device =
				catalog.deviceByOrderNumber(QStringLiteral("6ES7 516-3AN00-0AB0"));
		QVERIFY(catalog_device);
		const QUuid device_from_catalog = PlcEditService::addDeviceFromCatalog(
					&project, station1_uuid, catalog, catalog_device->uuid);
		QVERIFY(!device_from_catalog.isNull());
		const PlcDevice *added_device =
				project.plcManager().device(device_from_catalog);
		QVERIFY(added_device);
		QCOMPARE(added_device->terminals.size(), 7);
		QCOMPARE(project.undoStack()->undoText(),
					 QStringLiteral("Add device"));
		project.undoStack()->undo();
		QVERIFY(!project.plcManager().device(device_from_catalog));

		const int merge_start_index = project.undoStack()->index();
		const PlcManager base = project.plcManager();
		PlcManager first = base;
		first.stations.first().comment = QStringLiteral("one");
		project.undoStack()->push(new PlcManagerCommand(
									  &project, base, first, QStringLiteral("Merge edit"),
									  nullptr, true));
		const int after_first = project.undoStack()->index();
		QCOMPARE(after_first, merge_start_index + 1);
		const int count_after_first = project.undoStack()->count();
		PlcManager second = first;
		second.stations.first().comment = QStringLiteral("two");
		project.undoStack()->push(new PlcManagerCommand(
									  &project, first, second, QStringLiteral("Merge edit"),
									  nullptr, true));
		QCOMPARE(project.undoStack()->index(), after_first);
		QCOMPARE(project.undoStack()->count(), count_after_first);
		project.undoStack()->undo();
		QVERIFY(project.plcManager().station(station1_uuid)->comment
				!= QStringLiteral("two"));
		project.undoStack()->redo();
		QCOMPARE(project.plcManager().station(station1_uuid)->comment,
				 QStringLiteral("two"));

		PlcManager third = second;
		third.stations.first().comment = QStringLiteral("three");
		project.undoStack()->push(new PlcManagerCommand(
									  &project, second, third,
									  QStringLiteral("Merge edit")));
		QCOMPARE(project.undoStack()->index(), after_first + 1);
	}

	void propertiesDialogValidationAndRoundTrip()
	{
		PlcChannel source;
		source.uuid = QUuid::createUuid();
		source.number = 3;
		source.io_type = QStringLiteral("output");
		source.signal_kind = QStringLiteral("analog");
		source.data_type = QStringLiteral("int");
		source.address = QStringLiteral("%QW64");
		source.address_offset = 512;
		source.address_length = 16;
		source.tag = QStringLiteral("Level_Out");
		source.function_text = QStringLiteral("Level output");
		source.comment = QStringLiteral("Analog");
		source.scale_min = QStringLiteral("0");
		source.scale_max = QStringLiteral("100");
		source.scale_offset = QStringLiteral("0");
		source.scale_factor = QStringLiteral("0.01");
		source.unit = QStringLiteral("%");
		source.status = QStringLiteral("ok");
		source.unknown_attributes.insert(QStringLiteral("vendor"), QStringLiteral("ACME"));
		source.unknown_children.append(QStringLiteral("<plc_vendor_extension/>"));

		PlcTerminal source_terminal;
		source_terminal.uuid = QUuid::createUuid();
		source_terminal.number = QStringLiteral("1");
		source_terminal.name = QStringLiteral("L+");
		source_terminal.kind = QStringLiteral("power");
		source.terminal_uuid = source_terminal.uuid;

		PlcEditorDialog dialog(PlcEditorDialog::Kind::Channel);
		dialog.setChannelTerminals({source_terminal});
		dialog.setChannel(source);
		QVERIFY(dialog.validate());
		QCOMPARE(dialog.channel(), source);
		auto *terminal_combo = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_field_terminal"));
		QVERIFY(terminal_combo);
		QCOMPARE(terminal_combo->currentData().toString(),
				 source_terminal.uuid.toString());

		auto *number = dialog.findChild<QLineEdit *>(QStringLiteral("plc_field_number"));
		auto *data_type = dialog.findChild<QLineEdit *>(QStringLiteral("plc_field_data_type"));
		auto *offset = dialog.findChild<QLineEdit *>(QStringLiteral("plc_field_address_offset"));
		auto *scale = dialog.findChild<QLineEdit *>(QStringLiteral("plc_field_scale_factor"));
		QVERIFY(number && data_type && offset && scale);
		QString error;
		number->setText(QStringLiteral("bad"));
		QVERIFY(!dialog.validate(&error));
		QVERIFY(!error.isEmpty());
		number->setText(QStringLiteral("-1"));
		QVERIFY(!dialog.validate(&error));
		number->setText(QStringLiteral("3"));
		data_type->setText(QString());
		QVERIFY(!dialog.validate(&error));
		data_type->setText(QStringLiteral("int"));
		offset->setText(QStringLiteral("-1"));
		QVERIFY(!dialog.validate(&error));
		offset->setText(QStringLiteral("512"));
		scale->setText(QStringLiteral("not-a-number"));
		QVERIFY(!dialog.validate(&error));
		scale->setText(QStringLiteral("0.01"));
		QVERIFY(dialog.validate(&error));
		QCOMPARE(dialog.channel(), source);

		PlcStation station;
		station.uuid = QUuid::createUuid();
		station.plant = QStringLiteral("=A1");
		station.location = QStringLiteral("+L1");
		station.higher_plant = QStringLiteral("A0");
		station.higher_location = QStringLiteral("S1");
		station.comment = QStringLiteral("Station comment");
		station.unknown_attributes.insert(QStringLiteral("x"), QStringLiteral("y"));
		PlcEditorDialog station_dialog(PlcEditorDialog::Kind::Station);
		station_dialog.setStation(station);
		QVERIFY(!station_dialog.validate(&error));
		auto *station_name = station_dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_field_name"));
		QVERIFY(station_name);
		station_name->setText(QStringLiteral("Station"));
		QVERIFY(station_dialog.validate(&error));
		QCOMPARE(station_dialog.station().uuid, station.uuid);
		QCOMPARE(station_dialog.station().plant, station.plant);
		QCOMPARE(station_dialog.station().location, station.location);
		QCOMPARE(station_dialog.station().higher_plant, station.higher_plant);
		QCOMPARE(station_dialog.station().higher_location, station.higher_location);
		QCOMPARE(station_dialog.station().comment, station.comment);
		QCOMPARE(station_dialog.station().unknown_attributes,
				 station.unknown_attributes);

		PlcEditorDialog device_dialog(PlcEditorDialog::Kind::Device);
		PlcDevice device;
		device.label = QStringLiteral("K1");
		device.comment = QStringLiteral("Device comment");
		device_dialog.setDevice(device);
		QVERIFY(!device_dialog.validate(&error));
		auto *kind = device_dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_field_kind"));
		auto *name = device_dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_field_name"));
		QVERIFY(kind && name);
		kind->setText(QStringLiteral("cpu"));
		QVERIFY(!device_dialog.validate(&error));
		name->setText(QStringLiteral("-K1"));
		QVERIFY(device_dialog.validate(&error));
		QCOMPARE(device_dialog.device().label, device.label);
		QCOMPARE(device_dialog.device().comment, device.comment);

		PlcEditorDialog module_dialog(PlcEditorDialog::Kind::Module);
		PlcModule module;
		module.label = QStringLiteral("M1");
		module.comment = QStringLiteral("Module comment");
		PlcTerminal module_terminal;
		module_terminal.uuid = QUuid::createUuid();
		module_terminal.number = QStringLiteral("19");
		module_terminal.name = QStringLiteral("L+");
		module_terminal.kind = QStringLiteral("power");
		module_terminal.description = QStringLiteral("24 V DC");
		module.terminals = {module_terminal};
		module_dialog.setModule(module);
		QVERIFY(!module_dialog.validate(&error));
		auto *module_name = module_dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_field_name"));
		QVERIFY(module_name);
		module_name->setText(QStringLiteral("DI"));
		QVERIFY(module_dialog.validate(&error));
		QCOMPARE(module_dialog.module().label, module.label);
		QCOMPARE(module_dialog.module().comment, module.comment);
		auto *terminals_table = module_dialog.findChild<QTableWidget *>(
					QStringLiteral("plc_terminals"));
		QVERIFY(terminals_table);
		QCOMPARE(terminals_table->rowCount(), 1);
		QCOMPARE(terminals_table->item(0, 1)->text(), QStringLiteral("19"));
		terminals_table->item(0, 2)->setText(QStringLiteral("L+ edited"));
		auto *add_terminal = module_dialog.findChild<QPushButton *>(
					QStringLiteral("plc_terminal_add"));
		QVERIFY(add_terminal);
		add_terminal->click();
		QCOMPARE(terminals_table->rowCount(), 2);
		terminals_table->item(1, 0)->setText(QStringLiteral("X1"));
		terminals_table->item(1, 1)->setText(QStringLiteral("1"));
		terminals_table->item(1, 2)->setText(QStringLiteral("Ethernet"));
		terminals_table->item(1, 3)->setText(QStringLiteral("communication"));
		const QList<PlcTerminal> edited_terminals =
				module_dialog.module().terminals;
		QCOMPARE(edited_terminals.size(), 2);
		QCOMPARE(edited_terminals.first().uuid, module_terminal.uuid);
		QCOMPARE(edited_terminals.first().name, QStringLiteral("L+ edited"));
		QCOMPARE(edited_terminals.at(1).connector, QStringLiteral("X1"));
		QCOMPARE(edited_terminals.at(1).name, QStringLiteral("Ethernet"));
		QVERIFY(edited_terminals.at(1).uuid != module_terminal.uuid);
	}

	void terminalCopyAndChannelMove()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcCatalog catalog = PlcCatalog::siemensS7Example();
		const PlcCatalogModule *catalog_module =
				catalog.moduleByOrderNumber(QStringLiteral("6ES7 521-1BH00-0AB0"));
		QVERIFY(catalog_module);
		const QUuid cpu_uuid = project.plcManager().stations.first()
				.devices.first().uuid;
		const QUuid module_uuid = PlcEditService::addModuleFromCatalog(
					&project, cpu_uuid, catalog, catalog_module->uuid);
		QVERIFY(!module_uuid.isNull());
		const PlcModule *source = project.plcManager().module(module_uuid);
		QVERIFY(source);
		QCOMPARE(source->terminals.size(), 20);
		QSet<QUuid> source_terminals;
		for (const PlcTerminal &terminal : source->terminals)
			source_terminals.insert(terminal.uuid);
		QVERIFY(source_terminals.contains(source->channels.first().terminal_uuid));

		const QUuid channel_uuid = source->channels.first().uuid;
		const QUuid duplicate_channel_uuid =
				PlcEditService::duplicateChannel(&project, channel_uuid);
		QVERIFY(!duplicate_channel_uuid.isNull());
		QVERIFY(project.plcManager().channel(duplicate_channel_uuid)
				->terminal_uuid.isNull());
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Duplicate channel"));
		project.undoStack()->undo();
		QVERIFY(!project.plcManager().channel(duplicate_channel_uuid));

		PlcModule without_terminal = *project.plcManager().module(module_uuid);
		const QUuid linked_terminal = without_terminal.channels.first().terminal_uuid;
		for (int i = 0 ; i < without_terminal.terminals.size() ; ++i)
			if (without_terminal.terminals.at(i).uuid == linked_terminal) {
				without_terminal.terminals.removeAt(i);
				break;
			}
		QVERIFY(PlcEditService::editModule(&project, without_terminal));
		QVERIFY(project.plcManager().module(module_uuid)->channels.first()
				.terminal_uuid.isNull());
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Edit module"));
		project.undoStack()->undo();
		QCOMPARE(project.plcManager().module(module_uuid)->channels.first()
				.terminal_uuid, linked_terminal);

		const QUuid duplicate_uuid =
				PlcEditService::duplicateModule(&project, module_uuid);
		QVERIFY(!duplicate_uuid.isNull());
		const PlcModule *duplicate = project.plcManager().module(duplicate_uuid);
		QVERIFY(duplicate);
		QCOMPARE(duplicate->terminals.size(), 20);
		QSet<QUuid> duplicate_terminals;
		for (const PlcTerminal &terminal : duplicate->terminals) {
			QVERIFY(!source_terminals.contains(terminal.uuid));
			duplicate_terminals.insert(terminal.uuid);
		}
		QVERIFY(duplicate_terminals.contains(duplicate->channels.first().terminal_uuid));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Duplicate module"));
		project.undoStack()->undo();
		QVERIFY(!project.plcManager().module(duplicate_uuid));

		PlcModule empty_module;
		empty_module.name = QStringLiteral("Empty");
		const QUuid empty_uuid =
				PlcEditService::addModule(&project, cpu_uuid, empty_module);
		QVERIFY(!empty_uuid.isNull());
		const QUuid original_channel_uuid =
				project.plcManager().module(module_uuid)->channels.first().uuid;
		QVERIFY(PlcEditService::moveChannel(
					&project, original_channel_uuid, empty_uuid, 0));
		const PlcModule *target = project.plcManager().module(empty_uuid);
		QVERIFY(target);
		QCOMPARE(target->channels.size(), 1);
		QVERIFY(target->channels.first().terminal_uuid.isNull());
		project.undoStack()->undo();
		QCOMPARE(project.plcManager().module(module_uuid)->channels.size(), 16);
		QVERIFY(!project.plcManager().module(module_uuid)->channels.first()
				.terminal_uuid.isNull());
	}

	void dockEditActionsUseUndo()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		auto *edit_button = dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_edit"));
		auto *duplicate_button = dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_duplicate"));
		auto *delete_button = dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_delete"));
		QVERIFY(edit_button && duplicate_button && delete_button);
		QVERIFY(!edit_button->isEnabled());
		QVERIFY(!duplicate_button->isEnabled());
		QVERIFY(!delete_button->isEnabled());

		const PlcChannel *start =
				findChannelByTag(project.plcManager(), QStringLiteral("Start_PB"));
		const PlcChannel *stop =
				findChannelByTag(project.plcManager(), QStringLiteral("Stop_PB"));
		QVERIFY(start && stop);
		const QUuid start_uuid = start->uuid;
		const QUuid stop_uuid = stop->uuid;
		const QUuid module_uuid = project.plcManager().stations.first()
				.devices.first().modules.first().uuid;
		QVERIFY(dock.selectModelObject(start_uuid, false));
		QVERIFY(edit_button->isEnabled());
		QVERIFY(delete_button->isEnabled());
		QCOMPARE(dock.findChild<QTableWidget *>(
					 QStringLiteral("plc_navigator_channels"))->rowCount(), 6);

		QVERIFY(QMetaObject::invokeMethod(&dock, "deleteSelected", Qt::DirectConnection));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Delete channel"));
		QCOMPARE(project.plcManager().module(module_uuid)->channels.size(), 5);
		QVERIFY(!project.plcManager().channel(start_uuid));
		project.undoStack()->undo();
		dock.reload();
		QCOMPARE(project.plcManager().module(module_uuid)->channels.size(), 6);
		QVERIFY(project.plcManager().channel(start_uuid));

		QVERIFY(dock.selectModelObject(module_uuid, false));
		QMetaObject::invokeMethod(&dock, "duplicateSelected", Qt::DirectConnection);
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Duplicate module"));
		QCOMPARE(project.plcManager().device(
					 project.plcManager().stations.first().devices.first().uuid)->modules.size(), 4);
		project.undoStack()->undo();
		dock.reload();
		QCOMPARE(project.plcManager().device(
					 project.plcManager().stations.first().devices.first().uuid)->modules.size(), 3);

		QVERIFY(dock.selectModelObject(stop_uuid, false));
		QMetaObject::invokeMethod(&dock, "moveSelectedUp", Qt::DirectConnection);
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Move channel"));
		const PlcModule *moved = project.plcManager().module(module_uuid);
		QCOMPARE(moved->channels.first().uuid, stop_uuid);
		project.undoStack()->undo();
		dock.reload();
		QCOMPARE(project.plcManager().module(module_uuid)->channels.first().uuid,
				 start_uuid);
	}
};

QET_APP_TEST_MAIN(tst_plcediting)
#include "tst_plcediting.moc"
