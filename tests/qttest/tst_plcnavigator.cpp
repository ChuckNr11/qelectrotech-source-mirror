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
#include "diagram.h"
#include "plcmanager/PlcAddressing.h"
#include "plcmanager/PlcBoundElement.h"
#include "plcmanager/PlcEditService.h"
#include "plcmanager/PlcDisplayRenderer.h"
#include "plcmanager/PlcDisplayTemplate.h"
#include "plcmanager/PlcNavigatorModel.h"
#include "plcmanager/ui/PlcNavigatorDockWidget.h"
#include "plcmanager/ui/PlcDistributeDialog.h"
#include "plcmanager/ui/PlcPlacementDialog.h"
#include "qetapptest.h"
#include "qetproject.h"

#include <QAction>
#include <QCoreApplication>
#include <QDoubleSpinBox>
#include <QHeaderView>
#include <QLabel>
#include <QMenu>
#include <QSettings>
#include <QSignalSpy>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QToolButton>
#include <QTimer>
#include <QTreeWidget>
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

bool hasTooltipRow(const QString &tip, const QString &label, const QString &value)
{
	return tip.contains(label + QStringLiteral(":</td><td>") + value
						+ QStringLiteral("</td>"));
}

PlcDisplayModule displayModule()
{
	PlcDisplayModule module;
	module.title = QStringLiteral("DI 8x24VDC");
	module.type = QStringLiteral("SM 131");
	module.manufacturer = QStringLiteral("Siemens");
	module.orderNumber = QStringLiteral("6ES7 131-6BF01-0BA0");
	module.position = QStringLiteral("1");
	PlcDisplayChannel channel;
	channel.number = 0;
	channel.direction = PlcDisplayDirection::Input;
	channel.signalKind = PlcDisplaySignalKind::Digital;
	channel.dataType = QStringLiteral("bool");
	channel.address = QStringLiteral("%I0.0");
	channel.tag = QStringLiteral("Start_PB");
	channel.functionText = QStringLiteral("Start");
	module.channels = {channel};
	return module;
}

} // namespace

/**
	@brief The tst_plcnavigator class
	P3: the PLC Navigator display data/filter/issues, its dock with tree,
	details table, search and status, and its placement jump and
	bidirectional selection with folio items.
*/
class tst_plcnavigator : public QObject
{
	Q_OBJECT

private slots:
	void initTestCase()
	{
		QETProject::setBackupEnabled(false);
		QSettings settings;
		settings.remove(QStringLiteral("plc_navigator"));
		settings.sync();
	}

	void queryFiltersSearchAndIssues()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcManager &manager = project.plcManager();
		const PlcNavigatorQuery query(manager);
		QCOMPARE(query.allChannels().size(), 24);
		QCOMPARE(query.channels().size(), 24);
		QCOMPARE(query.warningCount(), 0);
		QCOMPARE(query.orphanPlacementCount(), 0);
		QVERIFY(query.issues().isEmpty());

		QCOMPARE(query.channels(PlcNavigatorFilter::Inputs).size(), 14);
		QCOMPARE(query.channels(PlcNavigatorFilter::Outputs).size(), 10);
		QCOMPARE(query.channels(PlcNavigatorFilter::Analog).size(), 4);
		QCOMPARE(query.channels(PlcNavigatorFilter::Digital).size(), 20);
		QCOMPARE(query.channels(PlcNavigatorFilter::Unaddressed).size(), 0);
		QCOMPARE(query.channels(PlcNavigatorFilter::WithIssues).size(), 0);

		QCOMPARE(query.channels(PlcNavigatorFilter::All, QStringLiteral("Tank_1")).size(), 3);
		QCOMPARE(query.channels(PlcNavigatorFilter::All, QStringLiteral("S7-1500")).size(), 16);
		QCOMPARE(query.channels(PlcNavigatorFilter::All, QStringLiteral("ET200")).size(), 8);
		QCOMPARE(query.channels(PlcNavigatorFilter::All, QStringLiteral("et200")).size(), 8);
		QCOMPARE(query.channels(PlcNavigatorFilter::All, QStringLiteral("no-match")).size(), 0);

		const PlcModule &cpu_di = manager.stations.first().devices.first().modules.first();
		QCOMPARE(query.channels(PlcNavigatorFilter::All, QString(),
								cpu_di.uuid).size(), 6);
		QCOMPARE(query.channels(PlcNavigatorFilter::All, QString(),
								manager.stations.first().devices.first().uuid).size(), 16);
		QCOMPARE(query.channels(PlcNavigatorFilter::All, QString(),
								manager.stations.first().uuid).size(), 24);
		const QUuid channel_uuid = cpu_di.channels.first().uuid;
		QCOMPARE(query.channels(PlcNavigatorFilter::All, QString(),
								channel_uuid).size(), 1);
		QVERIFY(query.containsModelObject(channel_uuid));
		QVERIFY(query.containsModelObject(cpu_di.uuid));
		QVERIFY(!query.containsModelObject(QUuid::createUuid()));

		PlcManager edited = manager;
		auto &channels = edited.stations.first().devices.first().modules.first().channels;
		const QUuid missing_address = channels[0].uuid;
		const QUuid missing_tag = channels[1].uuid;
		const QUuid duplicate_address_a = channels[2].uuid;
		const QUuid duplicate_address_b = channels[3].uuid;
		const QUuid duplicate_tag_a = channels[4].uuid;
		const QUuid duplicate_tag_b = channels[5].uuid;
		channels[0].address.clear();
		channels[1].tag.clear();
		channels[2].address = channels[3].address;
		channels[4].tag = channels[5].tag;
		PlcPlacement orphan;
		orphan.uuid = QUuid::createUuid();
		orphan.model_uuid = QUuid::createUuid();
		edited.placements.append(orphan);
		PlcPlacement valid;
		valid.uuid = QUuid::createUuid();
		valid.model_uuid = missing_address;
		edited.placements.append(valid);

		const PlcNavigatorQuery edited_query(edited);
		QCOMPARE(edited_query.warningCount(), 7);
		QCOMPARE(edited_query.orphanPlacementCount(), 1);
		QCOMPARE(edited_query.channels(PlcNavigatorFilter::Unaddressed).size(), 1);
		QCOMPARE(edited_query.channels(PlcNavigatorFilter::WithIssues).size(), 6);
		QVERIFY(edited_query.issuesForChannel(missing_address).contains(
					PlcNavigatorIssueKind::MissingAddress));
		QVERIFY(edited_query.issuesForChannel(missing_tag).contains(
					PlcNavigatorIssueKind::MissingTag));
		QVERIFY(edited_query.issuesForChannel(duplicate_address_a).contains(
					PlcNavigatorIssueKind::DuplicateAddress));
		QVERIFY(edited_query.issuesForChannel(duplicate_address_b).contains(
					PlcNavigatorIssueKind::DuplicateAddress));
		QVERIFY(edited_query.issuesForChannel(duplicate_tag_a).contains(
					PlcNavigatorIssueKind::DuplicateTag));
		QVERIFY(edited_query.issuesForChannel(duplicate_tag_b).contains(
					PlcNavigatorIssueKind::DuplicateTag));
		QVERIFY(edited_query.issuesForChannel(
					edited.stations.first().devices.first().modules.at(1).channels.first().uuid).isEmpty());
		bool saw_orphan = false;
		for (const PlcNavigatorIssue &issue : edited_query.issues())
			if (issue.kind == PlcNavigatorIssueKind::OrphanPlacement
					&& issue.object_uuid == orphan.uuid)
				saw_orphan = true;
		QVERIFY(saw_orphan);
	}

	void tagScopeSeparatesAddressOwners()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcManager manager = project.plcManager();
		PlcStation &station = manager.stations.first();
		PlcChannel &cpu_channel =
				station.devices[0].modules.first().channels.first();
		PlcChannel &remote_channel =
				station.devices[1].modules.first().channels.first();
		const QUuid cpu_device_uuid = station.devices[0].uuid;
		station.devices[1].address_owner_uuid = QUuid();
		const QString shared_tag = QStringLiteral("Shared_Tag");
		cpu_channel.tag = shared_tag;
		remote_channel.tag = shared_tag;
		const QUuid cpu_uuid = cpu_channel.uuid;
		const QUuid remote_uuid = remote_channel.uuid;

		const PlcTagScope previous = PlcAddressing::tagScope();
		PlcAddressing::setTagScope(PlcTagScope::AddressOwner);
		PlcNavigatorQuery query(manager);
		QVERIFY(query.issuesForChannel(cpu_uuid).contains(
					PlcNavigatorIssueKind::DuplicateTagOtherOwner));
		QVERIFY(query.issuesForChannel(remote_uuid).contains(
					PlcNavigatorIssueKind::DuplicateTagOtherOwner));
		QVERIFY(!query.issuesForChannel(cpu_uuid).contains(
					PlcNavigatorIssueKind::DuplicateTag));

		PlcManager same_owner = manager;
		same_owner.stations.first().devices[1].address_owner_uuid = cpu_device_uuid;
		PlcNavigatorQuery same_owner_query(same_owner);
		QVERIFY(same_owner_query.issuesForChannel(cpu_uuid).contains(
					PlcNavigatorIssueKind::DuplicateTag));
		QVERIFY(!same_owner_query.issuesForChannel(cpu_uuid).contains(
					PlcNavigatorIssueKind::DuplicateTagOtherOwner));

		PlcAddressing::setTagScope(PlcTagScope::Project);
		PlcNavigatorQuery project_query(manager);
		QVERIFY(project_query.issuesForChannel(cpu_uuid).contains(
					PlcNavigatorIssueKind::DuplicateTag));
		QVERIFY(!project_query.issuesForChannel(cpu_uuid).contains(
					PlcNavigatorIssueKind::DuplicateTagOtherOwner));
		PlcAddressing::setTagScope(previous);
	}

	void dockShowsIssuesAndLiveUpdates()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		QTreeWidget *tree = dock.findChild<QTreeWidget *>(
					QStringLiteral("plc_navigator_tree"));
		QTableWidget *table = dock.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QLabel *status = dock.findChild<QLabel *>(
					QStringLiteral("plc_navigator_status"));
		QVERIFY(tree && table && status);
		QVERIFY(dock.findChild<QAction *>(
					QStringLiteral("plc_navigator_templates")));
		QVERIFY(!dock.statusText().contains(QStringLiteral("warning")));

		PlcManager edited = project.plcManager();
		auto &first_module = edited.stations.first().devices.first().modules.first();
		first_module.channels[0].address.clear();
		first_module.channels[0].tag.clear();
		PlcPlacement orphan;
		orphan.uuid = QUuid::createUuid();
		orphan.model_uuid = QUuid::createUuid();
		edited.placements.append(orphan);
		project.setPlcManager(edited);
		QTRY_VERIFY_WITH_TIMEOUT(dock.statusText().contains(QStringLiteral("3 warnings")), 2000);
		QVERIFY(status->toolTip().contains(QStringLiteral("No address")));
		QVERIFY(status->toolTip().contains(QStringLiteral("No tag")));
		QVERIFY(status->toolTip().contains(QStringLiteral("Orphaned placement")));
		QCOMPARE(table->rowCount(), 24);
		QVERIFY(table->item(0, 10)->text().contains(QStringLiteral("No address")));
		QVERIFY(table->item(0, 10)->text().contains(QStringLiteral("No tag")));
		QVERIFY(table->item(0, 10)->toolTip().contains(QStringLiteral("No address")));
		QVERIFY(table->item(0, 10)->toolTip().contains(QStringLiteral("No tag")));
		QVERIFY(hasTooltipRow(table->item(0, 10)->toolTip(),
							  QStringLiteral("Warnings"),
							  QStringLiteral("No address, No tag")));
		QVERIFY(hasTooltipRow(tree->topLevelItem(0)->toolTip(0),
							  QStringLiteral("Warnings"), QStringLiteral("2")));
		QTreeWidgetItem *changed_channel_item =
				tree->topLevelItem(0)->child(0)->child(0)->child(0);
		QCOMPARE(changed_channel_item->text(0), QStringLiteral("Channel 0"));
		QCOMPARE(changed_channel_item->data(0, PlcNavigatorDockWidget::WarningCountRole).toInt(),
				 2);
		QVERIFY(changed_channel_item->text(2).contains(QStringLiteral("warning")));
		QVERIFY(changed_channel_item->toolTip(0).contains(QStringLiteral("No address")));
		QVERIFY(changed_channel_item->toolTip(0).contains(QStringLiteral("No tag")));
		QCOMPARE(table->item(1, 10)->text(), QString());
		QVERIFY(tree->topLevelItem(0));
		QVERIFY(tree->topLevelItem(0)->data(0, PlcNavigatorDockWidget::WarningCountRole).toInt() >= 2);
		QVERIFY(tree->topLevelItem(0)->text(2).contains(QStringLiteral("warning")));

		PlcManager renamed = edited;
		renamed.stations.first().name = QStringLiteral("Station_Renamed");
		project.setPlcManager(renamed);
		QTRY_VERIFY_WITH_TIMEOUT(tree->topLevelItem(0)
								 && tree->topLevelItem(0)->text(0)
									== QStringLiteral("Station_Renamed"), 2000);

		PlcManager escaped = renamed;
		escaped.stations.first().devices.first().modules.first().channels.first().tag
				= QStringLiteral("<b>x&y");
		project.setPlcManager(escaped);
		QTRY_VERIFY_WITH_TIMEOUT(table->item(0, 0)
								 && table->item(0, 0)->text()
									== QStringLiteral("<b>x&y"), 2000);
		const QString escaped_tip = table->item(0, 0)->toolTip();
		QVERIFY(hasTooltipRow(escaped_tip, QStringLiteral("Tag"),
							  QStringLiteral("&lt;b&gt;x&amp;y")));
		QVERIFY(!escaped_tip.contains(
					QStringLiteral("Tag:</td><td><b>")));
		QTreeWidgetItem *escaped_channel_item =
				tree->topLevelItem(0)->child(0)->child(0)->child(0);
		QCOMPARE(escaped_channel_item->text(0), QStringLiteral("Channel 0"));
		QCOMPARE(escaped_channel_item->text(1),
				 QStringLiteral("<b>x&y / Start-Taster"));
		QVERIFY(hasTooltipRow(escaped_channel_item->toolTip(0), QStringLiteral("Tag"),
							  QStringLiteral("&lt;b&gt;x&amp;y")));
	}

	void dockShowsTreeTableSearchStatus()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		QCOMPARE(dock.filter(), PlcNavigatorFilter::All);
		QVERIFY(dock.selectedModelUuid().isNull());

		QTreeWidget *tree = dock.findChild<QTreeWidget *>(
					QStringLiteral("plc_navigator_tree"));
		QTableWidget *table = dock.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QLabel *status = dock.findChild<QLabel *>(
					QStringLiteral("plc_navigator_status"));
		QVERIFY(tree);
		QVERIFY(table);
		QVERIFY(status);
		QCOMPARE(table->columnCount(), 12);
		QCOMPARE(table->horizontalHeaderItem(10)->text(), QStringLiteral("Status"));
		QCOMPARE(table->horizontalHeaderItem(11)->text(), QStringLiteral("Terminal"));
		QCOMPARE(tree->topLevelItemCount(), 1);
		QCOMPARE(tree->topLevelItem(0)->text(0), QStringLiteral("Station_1"));
		QCOMPARE(tree->topLevelItem(0)->childCount(), 2);
		QCOMPARE(tree->topLevelItem(0)->child(0)->text(0), QStringLiteral("-K1"));
		QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(), 3);
		QCOMPARE(tree->topLevelItem(0)->child(1)->text(0), QStringLiteral("-A1"));
		QCOMPARE(tree->topLevelItem(0)->child(1)->childCount(), 2);

		QTreeWidgetItem *station_item = tree->topLevelItem(0);
		QTreeWidgetItem *device_item = station_item->child(0);
		QTreeWidgetItem *module_item = device_item->child(0);
		QVERIFY(!station_item->toolTip(0).isEmpty());
		QCOMPARE(station_item->toolTip(0), station_item->toolTip(1));
		QCOMPARE(station_item->toolTip(0), station_item->toolTip(2));
		QVERIFY(station_item->toolTip(0).contains(QStringLiteral("<table")));
		QVERIFY(station_item->toolTip(0).contains(QStringLiteral("</table>")));
		QVERIFY(hasTooltipRow(station_item->toolTip(0), QStringLiteral("Name"),
							  QStringLiteral("Station_1")));
		QVERIFY(hasTooltipRow(station_item->toolTip(0), QStringLiteral("Comment"),
							  QStringLiteral("Abfüllanlage Linie 1")));
		QVERIFY(hasTooltipRow(
					station_item->toolTip(0), QStringLiteral("UUID"),
					QStringLiteral("{2a000001-0001-4000-8000-000000000001}")));
		QVERIFY(hasTooltipRow(device_item->toolTip(0), QStringLiteral("Name"),
							  QStringLiteral("-K1")));
		QVERIFY(hasTooltipRow(device_item->toolTip(0), QStringLiteral("Kind"),
							  QStringLiteral("cpu")));
		QVERIFY(hasTooltipRow(device_item->toolTip(0),
							  QStringLiteral("Manufacturer"), QStringLiteral("Siemens")));
		QVERIFY(hasTooltipRow(device_item->toolTip(0), QStringLiteral("Type"),
							  QStringLiteral("SIMATIC S7-1500 CPU 1516-3 PN/DP")));
		QVERIFY(hasTooltipRow(device_item->toolTip(0),
							  QStringLiteral("Order number"),
							  QStringLiteral("6ES7 516-3AN00-0AB0")));
		QVERIFY(hasTooltipRow(
					device_item->toolTip(0), QStringLiteral("UUID"),
					QStringLiteral("{2a000002-0001-4000-8000-000000000001}")));
		QVERIFY(hasTooltipRow(module_item->toolTip(0), QStringLiteral("Name"),
							  QStringLiteral("DI 16x24VDC")));
		QVERIFY(hasTooltipRow(module_item->toolTip(0), QStringLiteral("Position"),
							  QStringLiteral("1")));
		QVERIFY(hasTooltipRow(module_item->toolTip(0), QStringLiteral("Type"),
							  QStringLiteral("SM 521")));
		QVERIFY(hasTooltipRow(module_item->toolTip(0),
							  QStringLiteral("Order number"),
							  QStringLiteral("6ES7 521-1BH00-0AB0")));
		QVERIFY(hasTooltipRow(
					module_item->toolTip(0), QStringLiteral("UUID"),
					QStringLiteral("{2a000003-0001-4000-8000-000000000001}")));
		QCOMPARE(module_item->childCount(), 6);
		QTreeWidgetItem *first_channel_item = module_item->child(0);
		QCOMPARE(first_channel_item->data(0, PlcNavigatorDockWidget::NodeTypeRole).toInt(),
				 int(PlcNavigatorDockWidget::ChannelNode));
		QCOMPARE(first_channel_item->text(0), QStringLiteral("%I0.0"));
		QCOMPARE(first_channel_item->text(1),
				 QStringLiteral("Start_PB / Start-Taster"));

		QCOMPARE(table->rowCount(), 24);
		QTableWidgetItem *first_channel = table->item(0, 0);
		QVERIFY(first_channel);
		const QString channel_tip = first_channel->toolTip();
		QVERIFY(!channel_tip.isEmpty());
		QCOMPARE(first_channel_item->toolTip(0), channel_tip);
		QVERIFY(channel_tip.contains(QStringLiteral("<table")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Tag"),
							  QStringLiteral("Start_PB")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Address"),
							  QStringLiteral("%I0.0")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Direction"),
							  QStringLiteral("input")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Signal"),
							  QStringLiteral("digital")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Data type"),
							  QStringLiteral("bool")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Function"),
							  QStringLiteral("Start-Taster")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Module"),
							  QStringLiteral("DI 16x24VDC")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Device"),
							  QStringLiteral("-K1")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Station"),
							  QStringLiteral("Station_1")));
		QVERIFY(hasTooltipRow(
					channel_tip, QStringLiteral("UUID"),
					QStringLiteral("{2a000004-0001-4000-8000-000000000001}")));
		QVERIFY(table->item(0, 10));
		QCOMPARE(table->item(0, 10)->toolTip(), channel_tip);
		QCOMPARE(dock.statusText(),
				 QStringLiteral("Stations: 1, devices: 2, modules: 5, channels: 24"));
		QVERIFY(status->toolTip().isEmpty());

		dock.setSearchText(QStringLiteral("Tank_1"));
		QCOMPARE(table->rowCount(), 3);
		QCOMPARE(tree->topLevelItemCount(), 1);
		QCOMPARE(tree->topLevelItem(0)->childCount(), 1);
		QCOMPARE(tree->topLevelItem(0)->child(0)->text(0), QStringLiteral("-K1"));
		QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(), 2);
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(0)->childCount(), 1);
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(0)->child(0)->text(0),
				 QStringLiteral("%I0.4"));
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(1)->childCount(), 2);
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(1)->child(0)->text(0),
				 QStringLiteral("%IW64"));
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(1)->child(1)->text(0),
				 QStringLiteral("%IW68"));
		QVERIFY(dock.statusText().contains(QStringLiteral("shown: 3")));

		dock.setSearchText(QString());
		dock.setFilter(PlcNavigatorFilter::Inputs);
		QCOMPARE(dock.filter(), PlcNavigatorFilter::Inputs);
		QCOMPARE(table->rowCount(), 14);
		QCOMPARE(tree->topLevelItem(0)->childCount(), 2);
		QCOMPARE(tree->topLevelItem(0)->child(0)->childCount(), 2);
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(0)->childCount(), 6);
		QCOMPARE(tree->topLevelItem(0)->child(1)->childCount(), 1);
		QCOMPARE(tree->topLevelItem(0)->child(1)->child(0)->childCount(), 4);

		dock.setFilter(PlcNavigatorFilter::Analog);
		QCOMPARE(table->rowCount(), 4);
		dock.setFilter(PlcNavigatorFilter::All);
		QCOMPARE(table->rowCount(), 24);

		const PlcModule &cpu_di = project.plcManager().stations.first()
				.devices.first().modules.first();
		QVERIFY(dock.selectModelObject(cpu_di.uuid, false));
		QCOMPARE(dock.selectedModelUuid(), cpu_di.uuid);
		QCOMPARE(table->rowCount(), 6);
		QCOMPARE(table->item(0, 7)->text(), QStringLiteral("DI 16x24VDC"));

		const QUuid channel_uuid = cpu_di.channels.first().uuid;
		QVERIFY(dock.selectModelObject(channel_uuid, false));
		QCOMPARE(dock.selectedModelUuid(), channel_uuid);
		QCOMPARE(tree->currentItem()->text(0), QStringLiteral("%I0.0"));
		QCOMPARE(tree->currentItem()->data(0, PlcNavigatorDockWidget::NodeTypeRole).toInt(),
				 int(PlcNavigatorDockWidget::ChannelNode));
		QCOMPARE(table->rowCount(), 6);
		QVERIFY(!table->selectedItems().isEmpty());
		QCOMPARE(table->selectedItems().first()->row(), 0);
		QCOMPARE(table->item(0, 0)->text(), QStringLiteral("Start_PB"));

		QETProject plain;
		dock.setProject(&plain);
		dock.reload();
		QCOMPARE(tree->topLevelItemCount(), 0);
		QCOMPARE(table->rowCount(), 0);
		QCOMPARE(dock.statusText(), QStringLiteral("No PLC data in this project"));
	}

	void dockPlacementJumpAndBidirectionalSelection()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcChannel *start_channel =
				findChannelByTag(project.plcManager(), QStringLiteral("Start_PB"));
		const PlcChannel *stop_channel =
				findChannelByTag(project.plcManager(), QStringLiteral("Stop_PB"));
		QVERIFY(start_channel);
		QVERIFY(stop_channel);

		Diagram *folio = project.diagrams().first();
		QVERIFY(folio);
		project.buildFolioToShow(folio);
		int state = 0;
		PlcBoundElement *bound = PlcDisplayRenderer::createBoundModuleCard(
					&project, displayModule(), start_channel->uuid, &state);
		QVERIFY2(bound, "bound element could not be created");
		QCOMPARE(state, 0);
		folio->addItem(bound);
		bound->setPos(120, 120);

		PlcManager manager = project.plcManager();
		PlcPlacement placement;
		placement.uuid = QUuid::createUuid();
		placement.model_uuid = start_channel->uuid;
		placement.template_id = QStringLiteral("module_card");
		placement.template_version = 1;
		placement.folio_uuid = folio->uuid();
		placement.element_uuid = bound->uuid();
		placement.role = QStringLiteral("module_card");
		manager.placements.append(placement);
		project.setPlcManager(manager);

		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		QTableWidget *table = dock.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QTreeWidget *tree = dock.findChild<QTreeWidget *>(
					QStringLiteral("plc_navigator_tree"));
		QVERIFY(table);
		QVERIFY(tree);
		QCOMPARE(table->rowCount(), 24);

		folio->clearSelection();
		QSignalSpy show_spy(folio, &Diagram::showDiagram);
		QVERIFY(dock.jumpToModelObject(start_channel->uuid));
		QVERIFY(show_spy.count() >= 1);
		QVERIFY(bound->isSelected());
		QVERIFY(!dock.jumpToModelObject(stop_channel->uuid));
		QVERIFY(!dock.jumpToModelObject(QUuid::createUuid()));

		QVERIFY(dock.selectModelObject(project.plcManager().stations.first().uuid, false));
		QVERIFY(dock.selectedModelUuid() == project.plcManager().stations.first().uuid);
		QSignalSpy selected_spy(&dock, &PlcNavigatorDockWidget::modelObjectSelected);
		folio->clearSelection();
		bound->setSelected(true);
		QCoreApplication::processEvents();
		QCOMPARE(dock.selectedModelUuid(), start_channel->uuid);
		QVERIFY(!selected_spy.isEmpty());
		QCOMPARE(table->selectedItems().first()->row(), 0);

		folio->clearSelection();
		QVERIFY(!bound->isSelected());
		QVERIFY(dock.selectModelObject(start_channel->uuid, true));
		QVERIFY(bound->isSelected());
		QCOMPARE(dock.selectedModelUuid(), start_channel->uuid);
	}

	void servicePlacementJumpsAndSelects()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		Diagram *folio = project.diagrams().first();
		QVERIFY(folio);
		project.buildFolioToShow(folio);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		QString error;
		const QUuid placement_uuid = PlcEditService::placeDisplay(
					&project, module.uuid,
					PlcDisplayTemplate::builtInTemplate(
						QStringLiteral("module_card")),
					folio, QPointF(150.0, 160.0), &error);
		QVERIFY2(!placement_uuid.isNull(), qPrintable(error));
		const PlcPlacement *placement =
				project.plcManager().placement(placement_uuid);
		QVERIFY(placement);
		auto find_bound = [&folio, placement]() -> Element * {
			for (Element *element : folio->elements())
				if (element && element->uuid() == placement->element_uuid)
					return element;
			return nullptr;
		};
		Element *bound = find_bound();
		QVERIFY(bound);
		QVERIFY(dynamic_cast<PlcBoundElement *>(bound));

		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		folio->clearSelection();
		QVERIFY(dock.jumpToModelObject(module.uuid));
		QVERIFY(bound->isSelected());

		folio->clearSelection();
		bound->setSelected(true);
		QCoreApplication::processEvents();
		QCOMPARE(dock.selectedModelUuid(), module.uuid);

		project.undoStack()->undo();
		QVERIFY(!project.plcManager().placement(placement_uuid));
		QVERIFY(!find_bound());
	}

	void dockPlaceActionPlacesOnFolio()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		Diagram *folio = project.diagrams().first();
		QVERIFY(folio);
		project.buildFolioToShow(folio);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		QVERIFY(dock.selectModelObject(module.uuid, false));
		auto *place = dock.findChild<QAction *>(
					QStringLiteral("plc_navigator_place"));
		QVERIFY(place);
		QVERIFY(place->isEnabled());

		QTimer::singleShot(0, [] {
			QWidget *widget = QApplication::activeModalWidget();
			QVERIFY(widget);
			auto *dialog = qobject_cast<PlcPlacementDialog *>(widget);
			QVERIFY(dialog);
			auto *template_combo = dialog->findChild<QComboBox *>(
						QStringLiteral("plc_placement_template"));
			auto *folio_combo = dialog->findChild<QComboBox *>(
						QStringLiteral("plc_placement_folio"));
			auto *x_spin = dialog->findChild<QDoubleSpinBox *>(
						QStringLiteral("plc_placement_x"));
			auto *y_spin = dialog->findChild<QDoubleSpinBox *>(
						QStringLiteral("plc_placement_y"));
			QVERIFY(template_combo && folio_combo && x_spin && y_spin);
			QCOMPARE(template_combo->count(), 2);
			x_spin->setValue(222.0);
			y_spin->setValue(333.0);
			dialog->accept();
		});
		QMetaObject::invokeMethod(&dock, "placeSelected", Qt::DirectConnection);

		QCOMPARE(project.plcManager().placements.size(), 1);
		const PlcPlacement &placement = project.plcManager().placements.first();
		QCOMPARE(placement.model_uuid, module.uuid);
		QCOMPARE(placement.folio_uuid, folio->uuid());
		QCOMPARE(placement.x.value(), 222.0);
		QCOMPARE(placement.y.value(), 333.0);
		QCOMPARE(placement.role, QStringLiteral("module_card"));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Place PLC display"));
		Element *bound = nullptr;
		for (Element *element : folio->elements())
			if (element && element->uuid() == placement.element_uuid)
				bound = element;
		QVERIFY(bound);
		QVERIFY(dynamic_cast<PlcBoundElement *>(bound));
		QVERIFY(bound->isSelected());
		project.undoStack()->undo();
		QVERIFY(project.plcManager().placements.isEmpty());
	}

	void dockDistributeActionPlacesChannels()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		Diagram *folio = project.diagrams().first();
		QVERIFY(folio);
		project.buildFolioToShow(folio);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		QVERIFY(dock.selectModelObject(module.uuid, false));
		QTimer::singleShot(0, [] {
			QWidget *widget = QApplication::activeModalWidget();
			QVERIFY(widget);
			auto *dialog = qobject_cast<PlcDistributeDialog *>(widget);
			QVERIFY(dialog);
			QCOMPARE(dialog->selectedChannelUuids().size(), 6);
			dialog->accept();
		});
		QMetaObject::invokeMethod(&dock, "distributeChannels", Qt::DirectConnection);

		QCOMPARE(project.plcManager().placements.size(), 6);
		QCOMPARE(project.undoStack()->undoText(),
				 QStringLiteral("Distribute PLC displays"));
		const QPointF expected_positions[] = {
			QPointF(100.0, 100.0), QPointF(320.0, 100.0),
			QPointF(540.0, 100.0), QPointF(760.0, 100.0),
			QPointF(100.0, 210.0), QPointF(320.0, 210.0)};
		for (int i = 0 ; i < project.plcManager().placements.size() ; ++i) {
			const PlcPlacement &placement = project.plcManager().placements.at(i);
			QCOMPARE(placement.model_uuid, module.channels.at(i).uuid);
			QCOMPARE(placement.role, QStringLiteral("channel_exploded"));
			QCOMPARE(placement.x.value(), expected_positions[i].x());
			QCOMPARE(placement.y.value(), expected_positions[i].y());
		}
		Element *first_bound = nullptr;
		const PlcPlacement &first = project.plcManager().placements.first();
		for (Element *element : folio->elements())
			if (element && element->uuid() == first.element_uuid)
				first_bound = element;
		QVERIFY(first_bound);
		QVERIFY(first_bound->isSelected());
		project.undoStack()->undo();
		QVERIFY(project.plcManager().placements.isEmpty());
	}

	void tableVisibilityToggle()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		auto *toggle = dock.findChild<QAction *>(
					QStringLiteral("plc_navigator_table_toggle"));
		QTableWidget *table = dock.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QTreeWidget *tree = dock.findChild<QTreeWidget *>(
					QStringLiteral("plc_navigator_tree"));
		QVERIFY(toggle && table && tree);
		QVERIFY(toggle->isCheckable());
		QVERIFY(toggle->isChecked());
		QVERIFY(!table->isHidden());
		QVERIFY(!tree->isHidden());

		toggle->trigger();
		QVERIFY(!toggle->isChecked());
		QVERIFY(table->isHidden());
		QVERIFY(!tree->isHidden());

		const PlcModule &cpu_di = project.plcManager().stations.first()
				.devices.first().modules.first();
		const QUuid channel_uuid = cpu_di.channels.first().uuid;
		QVERIFY(dock.selectModelObject(channel_uuid, false));
		QCOMPARE(dock.selectedModelUuid(), channel_uuid);
		QCOMPARE(table->rowCount(), 6);

		toggle->trigger();
		QVERIFY(toggle->isChecked());
		QVERIFY(!table->isHidden());
		QCOMPARE(table->rowCount(), 6);
		QVERIFY(!table->selectedItems().isEmpty());
		QCOMPARE(table->selectedItems().first()->row(), 0);
		QTRY_VERIFY(table->height() > 0);
	}

	void treeColumnConfigurableAndPersisted()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcManager manager = project.plcManager();
		PlcStation &station = manager.stations.first();
		station.plant = QStringLiteral("=A1");
		station.location = QStringLiteral("+L1");
		station.devices.first().label = QStringLiteral("K1");
		station.devices.first().modules.first().label = QStringLiteral("M1");
		project.setPlcManager(manager);

		PlcTreeColumnConfig config = PlcTreeColumnConfig::defaults();
		QVERIFY((config.fields(PlcTreeNodeKind::Station, false)
				 == QList<PlcTreeField>{PlcTreeField::Name}));
		QVERIFY((config.fields(PlcTreeNodeKind::Station, true)
				 == QList<PlcTreeField>{PlcTreeField::Plant, PlcTreeField::Location}));
		QVERIFY((config.fields(PlcTreeNodeKind::Device, false)
				 == QList<PlcTreeField>{PlcTreeField::Label}));
		QVERIFY((config.fields(PlcTreeNodeKind::Device, true)
				 == QList<PlcTreeField>{PlcTreeField::Name, PlcTreeField::Type,
										PlcTreeField::OrderNumber}));
		QVERIFY((config.fields(PlcTreeNodeKind::Module, false)
				 == QList<PlcTreeField>{PlcTreeField::Name}));
		QVERIFY((config.fields(PlcTreeNodeKind::Module, true)
				 == QList<PlcTreeField>{PlcTreeField::Position, PlcTreeField::Type,
										PlcTreeField::OrderNumber}));
		QVERIFY((config.fields(PlcTreeNodeKind::Channel, false)
				 == QList<PlcTreeField>{PlcTreeField::Address}));
		QVERIFY((config.fields(PlcTreeNodeKind::Channel, true)
				 == QList<PlcTreeField>{PlcTreeField::Tag, PlcTreeField::Function}));
		config.fieldsRef(PlcTreeNodeKind::Station, true) =
				{PlcTreeField::Plant, PlcTreeField::Location};
		config.fieldsRef(PlcTreeNodeKind::Device, false) = {PlcTreeField::Label};
		config.fieldsRef(PlcTreeNodeKind::Device, true) =
				{PlcTreeField::Name, PlcTreeField::Type};
		config.fieldsRef(PlcTreeNodeKind::Module, false) = {PlcTreeField::Name};
		config.fieldsRef(PlcTreeNodeKind::Module, true) =
				{PlcTreeField::Position, PlcTreeField::Type, PlcTreeField::Catalog};
		config.fieldsRef(PlcTreeNodeKind::Channel, false) =
				{PlcTreeField::Tag, PlcTreeField::Address};
		config.fieldsRef(PlcTreeNodeKind::Channel, true) =
				{PlcTreeField::Function, PlcTreeField::Number};

		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		dock.setTreeColumnConfig(config);
		QTreeWidget *tree = dock.findChild<QTreeWidget *>(
					QStringLiteral("plc_navigator_tree"));
		QVERIFY(tree);
		QTreeWidgetItem *station_item = tree->topLevelItem(0);
		QVERIFY(station_item && station_item->childCount() == 2);
		QCOMPARE(station_item->text(0), QStringLiteral("Station_1"));
		QCOMPARE(station_item->text(1), QStringLiteral("=A1 / +L1"));
		QTreeWidgetItem *device_item = station_item->child(0);
		QCOMPARE(device_item->text(0), QStringLiteral("K1"));
		QCOMPARE(device_item->text(1),
				 QStringLiteral("-K1 / SIMATIC S7-1500 CPU 1516-3 PN/DP"));
		QTreeWidgetItem *module_item = device_item->child(0);
		QCOMPARE(module_item->text(0), QStringLiteral("DI 16x24VDC"));
		QCOMPARE(module_item->text(1), QStringLiteral("1 / SM 521"));
		QTreeWidgetItem *channel_item = module_item->child(0);
		QCOMPARE(channel_item->text(0), QStringLiteral("Start_PB / %I0.0"));
		QCOMPARE(channel_item->text(1), QStringLiteral("Start-Taster / 0"));

		const PlcTreeColumnConfig loaded = PlcTreeColumnConfig::load();
		QVERIFY(loaded.fields(PlcTreeNodeKind::Station, true)
				== config.fields(PlcTreeNodeKind::Station, true));
		QVERIFY(loaded.fields(PlcTreeNodeKind::Device, false)
				== config.fields(PlcTreeNodeKind::Device, false));
		QVERIFY(loaded.fields(PlcTreeNodeKind::Module, true)
				== config.fields(PlcTreeNodeKind::Module, true));
		QVERIFY(loaded.fields(PlcTreeNodeKind::Channel, false)
				== config.fields(PlcTreeNodeKind::Channel, false));
		QVERIFY(loaded.fields(PlcTreeNodeKind::Channel, true)
				== config.fields(PlcTreeNodeKind::Channel, true));
		PlcNavigatorDockWidget restored;
		QVERIFY(restored.treeColumnConfig().fields(PlcTreeNodeKind::Channel, false)
				== config.fields(PlcTreeNodeKind::Channel, false));
		dock.setTreeColumnConfig(PlcTreeColumnConfig::defaults());
		QSettings settings;
		settings.remove(QStringLiteral("plc_navigator"));
		settings.sync();
	}

	void treeColumnWidthsShrinkStatusThenDetailsAndPersist()
	{
		const QList<int> preferred{220, 300, 100};
		QCOMPARE(PlcTreeColumnConfig::fitWidths(preferred, 800), preferred);
		QCOMPARE(PlcTreeColumnConfig::fitWidths(preferred, 620), preferred);
		QCOMPARE(PlcTreeColumnConfig::fitWidths(preferred, 500),
				 QList<int>({220, 220, 60}));
		QCOMPARE(PlcTreeColumnConfig::fitWidths(preferred, 400),
				 QList<int>({220, 120, 60}));
		QCOMPARE(PlcTreeColumnConfig::fitWidths(preferred, 300),
				 QList<int>({120, 120, 60}));
		QCOMPARE(PlcTreeColumnConfig::fitWidths(preferred, 200),
				 QList<int>({120, 120, 60}));

		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QSettings settings;
		settings.remove(QStringLiteral("plc_navigator/tree/column_widths"));
		settings.sync();
		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		QTreeWidget *tree = dock.findChild<QTreeWidget *>(
					QStringLiteral("plc_navigator_tree"));
		QVERIFY(tree);
		QHeaderView *header = tree->header();
		QCOMPARE(header->stretchLastSection(), false);
		for (int column = 0 ; column < 3 ; ++column)
			QCOMPARE(header->sectionResizeMode(column), QHeaderView::Interactive);
		header->resizeSection(0, 250);
		header->resizeSection(1, 280);
		header->resizeSection(2, 110);
		QCOMPARE(dock.treeColumnWidths(), QList<int>({250, 280, 110}));
		PlcNavigatorDockWidget restored;
		QCOMPARE(restored.treeColumnWidths(), QList<int>({250, 280, 110}));
		settings.remove(QStringLiteral("plc_navigator"));
		settings.sync();
	}

	void bmkPlantLocationInTreeAndTooltips()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcManager manager = project.plcManager();
		PlcStation &station = manager.stations.first();
		station.plant = QStringLiteral("=A1");
		station.location = QStringLiteral("+L1");
		station.higher_plant = QStringLiteral("A0");
		station.higher_location = QStringLiteral("S1");
		station.devices.first().label = QStringLiteral("K1");
		station.devices.first().modules.first().label = QStringLiteral("M1");
		project.setPlcManager(manager);

		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		QTreeWidget *tree = dock.findChild<QTreeWidget *>(
					QStringLiteral("plc_navigator_tree"));
		QTableWidget *table = dock.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QVERIFY(tree && table);
		QTreeWidgetItem *station_item = tree->topLevelItem(0);
		QTreeWidgetItem *device_item = station_item->child(0);
		QTreeWidgetItem *module_item = device_item->child(0);
		QTreeWidgetItem *channel_item = module_item->child(0);
		QCOMPARE(station_item->text(0), QStringLiteral("Station_1"));
		QCOMPARE(station_item->text(1), QStringLiteral("=A1 / +L1"));
		QCOMPARE(device_item->text(0), QStringLiteral("K1"));
		QCOMPARE(module_item->text(0), QStringLiteral("DI 16x24VDC"));
		QCOMPARE(channel_item->text(0), QStringLiteral("%I0.0"));

		const QString station_tip = station_item->toolTip(0);
		QVERIFY(hasTooltipRow(station_tip, QStringLiteral("Plant"),
							  QStringLiteral("=A1")));
		QVERIFY(hasTooltipRow(station_tip, QStringLiteral("Location"),
							  QStringLiteral("+L1")));
		QVERIFY(hasTooltipRow(station_tip, QStringLiteral("Higher plant"),
							  QStringLiteral("A0")));
		QVERIFY(hasTooltipRow(station_tip, QStringLiteral("Higher location"),
							  QStringLiteral("S1")));
		const QString device_tip = device_item->toolTip(0);
		QVERIFY(hasTooltipRow(device_tip, QStringLiteral("BMK"),
							  QStringLiteral("K1")));
		QVERIFY(hasTooltipRow(device_tip, QStringLiteral("Reference designation"),
							  QStringLiteral("==A0=A1++S1+L1-K1")));
		const QString module_tip = module_item->toolTip(0);
		QVERIFY(hasTooltipRow(module_tip, QStringLiteral("BMK"),
							  QStringLiteral("M1")));
		QVERIFY(hasTooltipRow(module_tip, QStringLiteral("Reference designation"),
							  QStringLiteral("==A0=A1++S1+L1-M1")));
		const QString channel_tip = channel_item->toolTip(0);
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("BMK"),
							  QStringLiteral("K1")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Plant"),
							  QStringLiteral("=A1")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Location"),
							  QStringLiteral("+L1")));
		QVERIFY(hasTooltipRow(channel_tip, QStringLiteral("Reference designation"),
							  QStringLiteral("==A0=A1++S1+L1-K1")));
		QCOMPARE(table->item(0, 0)->toolTip(), channel_tip);
		dock.setProject(nullptr);
	}

	void tableColumnsMovableAndPersisted()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		QSettings settings;
		settings.remove(QStringLiteral("plc_navigator/channel_table"));
		settings.sync();
		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		QTableWidget *table = dock.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QVERIFY(table);
		QHeaderView *header = table->horizontalHeader();
		QVERIFY(header->sectionsMovable());
		QCOMPARE(header->stretchLastSection(), false);
		for (int column = 0 ; column < 12 ; ++column)
			QCOMPARE(header->sectionResizeMode(column), QHeaderView::Interactive);
		header->moveSection(header->visualIndex(2), 0);
		header->resizeSection(1, 222);
		QCOMPARE(header->logicalIndex(0), 2);
		QCOMPARE(header->logicalIndex(1), 0);

		PlcNavigatorDockWidget restored;
		restored.setProject(&project);
		restored.reload();
		QTableWidget *table2 = restored.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QVERIFY(table2);
		QHeaderView *header2 = table2->horizontalHeader();
		QCOMPARE(header2->logicalIndex(0), 2);
		QCOMPARE(header2->logicalIndex(1), 0);
		QCOMPARE(header2->logicalIndex(2), 1);
		QCOMPARE(header2->sectionSize(1), 222);
		QCOMPARE(table2->item(0, 0)->text(), QStringLiteral("Start_PB"));

		QVariantList legacy_order;
		for (int column = 10 ; column >= 0 ; --column)
			legacy_order << column;
		QVariantList legacy_widths;
		for (int column = 0 ; column < 11 ; ++column)
			legacy_widths << 80 + column;
		settings.setValue(QStringLiteral("plc_navigator/channel_table/column_order"),
						  legacy_order);
		settings.setValue(QStringLiteral("plc_navigator/channel_table/column_widths"),
						  legacy_widths);
		settings.sync();
		PlcNavigatorDockWidget migrated;
		QTableWidget *migrated_table = migrated.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QVERIFY(migrated_table);
		QCOMPARE(migrated_table->horizontalHeader()->logicalIndex(0), 10);
		QCOMPARE(migrated_table->horizontalHeader()->logicalIndex(10), 0);
		QCOMPARE(migrated_table->horizontalHeader()->logicalIndex(11), 11);
		QCOMPARE(migrated_table->horizontalHeader()->sectionSize(0), 80);
		QCOMPARE(migrated_table->horizontalHeader()->sectionSize(11), 95);

		QVariantList bad_order;
		bad_order << 0 << 1;
		settings.setValue(QStringLiteral("plc_navigator/channel_table/column_order"),
						  bad_order);
		settings.setValue(QStringLiteral("plc_navigator/channel_table/column_widths"),
						  QVariantList{-1, 0});
		settings.sync();
		PlcNavigatorDockWidget fallback;
		QTableWidget *table3 = fallback.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QVERIFY(table3);
		for (int column = 0 ; column < 12 ; ++column) {
			QCOMPARE(table3->horizontalHeader()->logicalIndex(column), column);
			QVERIFY(table3->horizontalHeader()->sectionSize(column) > 0);
		}
		settings.remove(QStringLiteral("plc_navigator"));
		settings.sync();
	}

	void hardwareTerminalsInTreeTableAndTooltips()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcManager manager = project.plcManager();
		PlcDevice &device = manager.stations.first().devices.first();
		PlcTerminal power;
		power.uuid = QUuid::createUuid();
		power.connector = QStringLiteral("X80");
		power.number = QStringLiteral("1");
		power.name = QStringLiteral("L+");
		power.kind = QStringLiteral("power");
		device.terminals = {power};
		PlcModule &module = device.modules.first();
		PlcTerminal input;
		input.uuid = QUuid::createUuid();
		input.number = QStringLiteral("1");
		input.name = QStringLiteral("DI");
		input.kind = QStringLiteral("io");
		PlcTerminal reserve;
		reserve.uuid = QUuid::createUuid();
		reserve.number = QStringLiteral("2");
		reserve.name = QStringLiteral("Not used");
		reserve.kind = QStringLiteral("reserve");
		module.terminals = {input, reserve};
		module.channels.first().terminal_uuid = input.uuid;
		project.setPlcManager(manager);

		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		QTreeWidget *tree = dock.findChild<QTreeWidget *>(
					QStringLiteral("plc_navigator_tree"));
		QTableWidget *table = dock.findChild<QTableWidget *>(
					QStringLiteral("plc_navigator_channels"));
		QVERIFY(tree && table);
		QCOMPARE(table->columnCount(), 12);
		QCOMPARE(table->item(0, 11)->text(), QStringLiteral("1 (DI)"));
		QVERIFY(hasTooltipRow(table->item(0, 11)->toolTip(),
							  QStringLiteral("Terminal"), QStringLiteral("1 (DI)")));
		QTreeWidgetItem *device_item = tree->topLevelItem(0)->child(0);
		QTreeWidgetItem *module_item = device_item->child(0);
		QTreeWidgetItem *channel_item = module_item->child(0);
		QVERIFY(hasTooltipRow(device_item->toolTip(0), QStringLiteral("Terminals"),
							  QStringLiteral("X80.1 (L+)")));
		QVERIFY(hasTooltipRow(module_item->toolTip(0), QStringLiteral("Terminals"),
							  QStringLiteral("1 (DI), 2 (Not used)")));
		QVERIFY(hasTooltipRow(channel_item->toolTip(0), QStringLiteral("Terminal"),
							  QStringLiteral("1 (DI)")));

		PlcTreeColumnConfig config = PlcTreeColumnConfig::defaults();
		config.fieldsRef(PlcTreeNodeKind::Channel, false) = {PlcTreeField::Terminal};
		dock.setTreeColumnConfig(config);
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(0)->child(0)->text(0),
				 QStringLiteral("1 (DI)"));
		dock.setTreeColumnConfig(PlcTreeColumnConfig::defaults());
		QSettings settings;
		settings.remove(QStringLiteral("plc_navigator"));
		settings.sync();
	}

	void toolbarMenusGroupEditAndSettingsActions()
	{
		PlcNavigatorDockWidget dock;
		auto *edit_button = dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_edit_menu"));
		auto *settings_button = dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_settings_menu"));
		QVERIFY(edit_button && settings_button);
		QVERIFY(edit_button->menu());
		QVERIFY(settings_button->menu());
		QMenu *add_menu = dock.findChild<QMenu *>(
					QStringLiteral("plc_navigator_add_menu"));
		QVERIFY(add_menu);
		QVERIFY(edit_button->menu()->actions().contains(add_menu->menuAction()));
		const QStringList edit_actions{
			QStringLiteral("plc_navigator_edit"),
			QStringLiteral("plc_navigator_duplicate"),
			QStringLiteral("plc_navigator_delete"),
			QStringLiteral("plc_navigator_place"),
			QStringLiteral("plc_navigator_import")};
		for (const QString &name : edit_actions) {
			QAction *action = dock.findChild<QAction *>(name);
			QVERIFY2(action, qPrintable(name));
			QVERIFY(edit_button->menu()->actions().contains(action));
		}
		const QStringList settings_actions{
			QStringLiteral("plc_navigator_table_toggle"),
			QStringLiteral("plc_navigator_columns"),
			QStringLiteral("plc_navigator_templates"),
			QStringLiteral("plc_navigator_settings")};
		for (const QString &name : settings_actions) {
			QAction *action = dock.findChild<QAction *>(name);
			QVERIFY2(action, qPrintable(name));
			QVERIFY(settings_button->menu()->actions().contains(action));
		}
		QVERIFY(!dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_add")));
		QVERIFY(!dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_duplicate")));
		QVERIFY(!dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_delete")));
		QVERIFY(!dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_place")));
		QVERIFY(!dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_table_toggle")));
		QVERIFY(!dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_columns")));
		QVERIFY(!dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_templates")));
		QVERIFY(!dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_import")));
		QVERIFY(!dock.findChild<QToolButton *>(
					QStringLiteral("plc_navigator_settings")));
	}

	void editorHasDockInDisplayMenuOnly()
	{
		QETDiagramEditor *editor = QetAppTest::editor();
		QVERIFY(editor);
		auto *dock = editor->findChild<PlcNavigatorDockWidget *>(
					QStringLiteral("plc_navigator_dock"));
		QVERIFY(dock);
		QCOMPARE(dock->windowTitle(), QStringLiteral("PLC Navigator"));
		QAction *toggle = dock->toggleViewAction();
		QVERIFY(toggle);
		QCOMPARE(toggle->objectName(), QStringLiteral("plc_navigator_toggle"));
		QVERIFY(!editor->findChild<QMenu *>(QStringLiteral("plc_menu")));
		QMenu *display_menu = editor->findChild<QMenu *>(QStringLiteral("display_menu"));
		QVERIFY(display_menu);
		QVERIFY(display_menu->actions().contains(toggle));
	}
};

QET_APP_TEST_MAIN(tst_plcnavigator)
#include "tst_plcnavigator.moc"
