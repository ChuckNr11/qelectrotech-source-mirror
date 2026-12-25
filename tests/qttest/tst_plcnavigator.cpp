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
#include "plcmanager/PlcBoundElement.h"
#include "plcmanager/PlcDisplayRenderer.h"
#include "plcmanager/PlcNavigatorModel.h"
#include "plcmanager/ui/PlcNavigatorDockWidget.h"
#include "qetapptest.h"
#include "qetproject.h"

#include <QCoreApplication>
#include <QLabel>
#include <QMenu>
#include <QSignalSpy>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QToolButton>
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
		QCOMPARE(escaped_channel_item->text(0), QStringLiteral("<b>x&y"));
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
		QCOMPARE(table->columnCount(), 11);
		QCOMPARE(table->horizontalHeaderItem(10)->text(), QStringLiteral("Status"));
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
		QCOMPARE(first_channel_item->text(0), QStringLiteral("Start_PB"));
		QVERIFY(first_channel_item->text(1).contains(QStringLiteral("%I0.0")));
		QVERIFY(first_channel_item->text(1).contains(QStringLiteral("input")));
		QVERIFY(first_channel_item->text(1).contains(QStringLiteral("digital")));
		QVERIFY(first_channel_item->text(1).contains(QStringLiteral("bool")));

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
				 QStringLiteral("Tank_1_High"));
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(1)->childCount(), 2);
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(1)->child(0)->text(0),
				 QStringLiteral("Tank_1_Level"));
		QCOMPARE(tree->topLevelItem(0)->child(0)->child(1)->child(1)->text(0),
				 QStringLiteral("Tank_1_Temperature"));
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
		QCOMPARE(tree->currentItem()->text(0), QStringLiteral("Start_PB"));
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

	void tableVisibilityToggle()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		PlcNavigatorDockWidget dock;
		dock.show();
		dock.setProject(&project);
		dock.reload();
		auto *toggle = dock.findChild<QToolButton *>(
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

		toggle->click();
		QVERIFY(!toggle->isChecked());
		QVERIFY(table->isHidden());
		QVERIFY(!tree->isHidden());

		const PlcModule &cpu_di = project.plcManager().stations.first()
				.devices.first().modules.first();
		const QUuid channel_uuid = cpu_di.channels.first().uuid;
		QVERIFY(dock.selectModelObject(channel_uuid, false));
		QCOMPARE(dock.selectedModelUuid(), channel_uuid);
		QCOMPARE(table->rowCount(), 6);

		toggle->click();
		QVERIFY(toggle->isChecked());
		QVERIFY(!table->isHidden());
		QCOMPARE(table->rowCount(), 6);
		QVERIFY(!table->selectedItems().isEmpty());
		QCOMPARE(table->selectedItems().first()->row(), 0);
		QTRY_VERIFY(table->height() > 0);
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
