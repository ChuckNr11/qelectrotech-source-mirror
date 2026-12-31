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
#include "plcmanager/PlcChecks.h"
#include "plcmanager/PlcModel.h"
#include "projectcheck.h"
#include "projectcheck/checkfixes.h"
#include "qetapptest.h"
#include "qetproject.h"

#include <QtTest>

namespace {

PlcChannel makeChannel(int number, const QString &tag, const QString &address,
					   int offset = -1, int length = -1,
					   const QString &io = QStringLiteral("input"),
					   const QString &signal = QStringLiteral("digital"),
					   const QString &type = QStringLiteral("bool"))
{
	PlcChannel channel;
	channel.uuid = QUuid::createUuid();
	channel.number = number;
	channel.io_type = io;
	channel.signal_kind = signal;
	channel.data_type = type;
	channel.address = address;
	if (offset >= 0)
		channel.address_offset = offset;
	if (length >= 0)
		channel.address_length = length;
	channel.tag = tag;
	channel.function_text = QStringLiteral("Function ") + tag;
	return channel;
}

PlcManager makeManager()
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
	cpu.type = QStringLiteral("CPU 1516-3");
	PlcModule module;
	module.uuid = QUuid::createUuid();
	module.name = QStringLiteral("DI 16x24VDC");
	module.position = QStringLiteral("1");
	module.channels = {
		makeChannel(0, QStringLiteral("Start_PB"), QStringLiteral("%I0.0"), 0, 1),
		makeChannel(1, QStringLiteral("Start_PB"), QStringLiteral("%I0.1"), 99, 8),
		makeChannel(2, QStringLiteral("1bad"), QStringLiteral("%I0.0"), 0, 1,
					QStringLiteral("input"), QStringLiteral("analog"),
					QStringLiteral("real")),
		makeChannel(3, QStringLiteral("Spare"), QStringLiteral("NOT_AN_ADDRESS")),
		makeChannel(4, QString(), QString())
	};
	PlcModule empty_module;
	empty_module.uuid = QUuid::createUuid();
	empty_module.name = QStringLiteral("Empty module");
	empty_module.position = QStringLiteral("2");
	cpu.modules = {module, empty_module};
	station.devices = {cpu};
	manager.stations = {station};

	PlcPlacement first;
	first.uuid = QUuid::createUuid();
	first.model_uuid = module.channels.at(0).uuid;
	first.template_id = QStringLiteral("channel_exploded");
	first.role = QStringLiteral("channel_exploded");
	first.folio_uuid = QUuid::createUuid();
	first.element_uuid = QUuid::createUuid();
	PlcPlacement second = first;
	second.uuid = QUuid::createUuid();
	second.element_uuid = QUuid::createUuid();
	PlcPlacement orphan;
	orphan.uuid = QUuid::createUuid();
	orphan.model_uuid = QUuid::createUuid();
	orphan.role = QStringLiteral("module_card");
	orphan.template_id = QStringLiteral("module_card");
	orphan.folio_uuid = QUuid::createUuid();
	orphan.element_uuid = QUuid::createUuid();
	manager.placements = {first, second, orphan};
	return manager;
}

bool hasId(const QList<PlcChecks::Finding> &findings, const QString &prefix)
{
	for (const PlcChecks::Finding &finding : findings)
		if (finding.ids.join(QLatin1Char(' ')).contains(prefix))
			return true;
	return false;
}

} // namespace

class tst_plcchecks : public QObject
{
	Q_OBJECT

private slots:
	void modelChecksFindTheDefinedErrors()
	{
		QETProject project;
		const PlcManager manager = makeManager();
		project.setPlcManager(manager);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();

		const PlcChecks::Result duplicates = PlcChecks::run(
					&project, PlcChecks::Kind::DuplicateAddress);
		QCOMPARE(duplicates.findings.size(), 1);
		QVERIFY(duplicates.findings.first().text.contains(QStringLiteral("%I0.0")));
		QCOMPARE(duplicates.findings.first().ids.size(), 2);
		QVERIFY(duplicates.findings.first().places.size() >= 2);

		const PlcChecks::Result tags = PlcChecks::run(
					&project, PlcChecks::Kind::DuplicateTag);
		QCOMPARE(tags.findings.size(), 1);
		QVERIFY(tags.findings.first().text.contains(QStringLiteral("Start_PB")));

		const PlcChecks::Result invalid_address = PlcChecks::run(
					&project, PlcChecks::Kind::InvalidAddress);
		QVERIFY2(invalid_address.findings.size() >= 2,
				 qPrintable(QStringLiteral("findings: %1").arg(invalid_address.findings.size())));
		QVERIFY(hasId(invalid_address.findings, QStringLiteral("plc_channel:")));
		bool found_not_interpreted = false;
		bool found_offset = false;
		for (const PlcChecks::Finding &finding : invalid_address.findings) {
			if (finding.text.contains(QStringLiteral("NOT_AN_ADDRESS")))
				found_not_interpreted = true;
			if (finding.text.contains(QStringLiteral("offset 99")))
				found_offset = true;
		}
		QVERIFY(found_not_interpreted);
		QVERIFY(found_offset);

		const PlcChecks::Result invalid_tag = PlcChecks::run(
					&project, PlcChecks::Kind::InvalidTag);
		QCOMPARE(invalid_tag.findings.size(), 1);
		QVERIFY(invalid_tag.findings.first().text.contains(QStringLiteral("1bad")));

		const PlcChecks::Result data_types = PlcChecks::run(
					&project, PlcChecks::Kind::DataTypeMismatch);
		QVERIFY(!data_types.findings.isEmpty());
		bool found_width_mismatch = false;
		for (const PlcChecks::Finding &finding : data_types.findings)
			if (finding.text.contains(QStringLiteral("data type real needs 32 bits")))
				found_width_mismatch = true;
		QVERIFY(found_width_mismatch);

		const PlcChecks::Result modules = PlcChecks::run(
					&project, PlcChecks::Kind::Modules);
		QCOMPARE(modules.findings.size(), 4); // 2 modules x catalog + order number
		QVERIFY(hasId(modules.findings, QStringLiteral("plc_module:")));

		const PlcChecks::Result placements = PlcChecks::run(
					&project, PlcChecks::Kind::Placements);
		bool found_twice = false, found_overview = false, found_orphan = false;
		for (const PlcChecks::Finding &finding : placements.findings) {
			if (finding.text.contains(QStringLiteral("placed 2 times")))
				found_twice = true;
			if (finding.text.contains(QStringLiteral("Overview missing")))
				found_overview = true;
			if (finding.text.contains(QStringLiteral("Orphaned")))
				found_orphan = true;
		}
		QVERIFY(found_twice);
		QVERIFY(found_overview);
		QVERIFY(found_orphan);
		QVERIFY(hasId(placements.findings, QStringLiteral("plc_placement:")));
		Q_UNUSED(module)

		const PlcChecks::Result unused = PlcChecks::run(
					&project, PlcChecks::Kind::UnusedChannels);
		QCOMPARE(unused.findings.size(), 2); // free channel + module without channels
		QVERIFY(hasId(unused.findings, QStringLiteral("plc_channel:")));
		QVERIFY(hasId(unused.findings, QStringLiteral("plc_module:")));
		QVERIFY(PlcChecks::offByDefault(PlcChecks::Kind::UnusedChannels));

		const PlcChecks::Result structure = PlcChecks::run(
					&project, PlcChecks::Kind::Structure);
		QCOMPARE(structure.findings.size(), 0);
	}

	void referenceConflictsAndModelChecksIntegrateWithProjectCheck()
	{
		QETProject project;
		PlcManager manager = makeManager();
		const PlcChannel &first = manager.stations.first().devices.first()
				.modules.first().channels.at(0);
		const PlcChannel &second = manager.stations.first().devices.first()
				.modules.first().channels.at(1);
		PlcTerminalRef missing_channel;
		missing_channel.uuid = QUuid::createUuid();
		missing_channel.channel_uuid = QUuid::createUuid();
		missing_channel.element_uuid = QUuid::createUuid();
		PlcTerminalRef first_terminal;
		first_terminal.uuid = QUuid::createUuid();
		first_terminal.channel_uuid = first.uuid;
		first_terminal.element_uuid = QUuid::createUuid();
		PlcTerminalRef second_terminal = first_terminal;
		second_terminal.uuid = QUuid::createUuid();
		second_terminal.channel_uuid = second.uuid;
		PlcTargetRef missing_target;
		missing_target.uuid = QUuid::createUuid();
		missing_target.channel_uuid = QUuid::createUuid();
		PlcTargetRef target_a;
		target_a.uuid = QUuid::createUuid();
		target_a.channel_uuid = first.uuid;
		target_a.role = QStringLiteral("field_device");
		target_a.comment = QStringLiteral("Motor_M1");
		PlcTargetRef target_b = target_a;
		target_b.uuid = QUuid::createUuid();
		target_b.comment = QStringLiteral("Motor_M2");
		manager.terminal_refs = {missing_channel, first_terminal, second_terminal};
		manager.target_refs = {missing_target, target_a, target_b};
		project.setPlcManager(manager);

		const PlcChecks::Result refs = PlcChecks::run(
					&project, PlcChecks::Kind::References);
		QVERIFY2(refs.findings.size() >= 4,
				 qPrintable(QStringLiteral("findings: %1").arg(refs.findings.size())));
		bool missing_ref = false, conflict_device = false, conflict_terminal = false;
		for (const PlcChecks::Finding &finding : refs.findings) {
			if (finding.text.contains(QStringLiteral("missing PLC channel")))
				missing_ref = true;
			if (finding.text.contains(QStringLiteral("conflicting field device")))
				conflict_device = true;
			if (finding.text.contains(QStringLiteral("assigned more than once")))
				conflict_terminal = true;
		}
		QVERIFY(missing_ref);
		QVERIFY(conflict_device);
		QVERIFY(conflict_terminal);

		// Every new check is exposed by the central ProjectCheck API.
		for (const PlcChecks::Kind kind : PlcChecks::kinds())
			QVERIFY(!PlcChecks::title(kind).isEmpty());
		const ProjectCheck::Result integrated = ProjectCheck::run(
					&project, ProjectCheck::Kind::PlcModelReferences);
		QCOMPARE(integrated.kind, ProjectCheck::Kind::PlcModelReferences);
		QCOMPARE(integrated.findings.size(), refs.findings.size());
		QVERIFY(!integrated.findings.first().ids.isEmpty());
		QVERIFY(!integrated.findings.first().places.isEmpty());
		QCOMPARE(ProjectCheck::title(ProjectCheck::Kind::PlcModelUnusedChannels),
				 PlcChecks::title(PlcChecks::Kind::UnusedChannels));
		QVERIFY(ProjectCheck::offByDefault(
					ProjectCheck::Kind::PlcModelUnusedChannels));
	}

	void fixesRemoveOrphansAndRepairAddressMetadata()
	{
		QETProject project;
		project.setPlcManager(makeManager());
		const PlcManager &manager = project.plcManager();
		QUuid orphan_uuid;
		for (const PlcPlacement &placement : manager.placements)
			if (!manager.channel(placement.model_uuid)) {
				orphan_uuid = placement.uuid;
				break;
			}
		QVERIFY(!orphan_uuid.isNull());

		const ProjectCheck::Result orphan_result = ProjectCheck::run(
					&project, ProjectCheck::Kind::PlcModelPlacements);
		const ProjectCheck::Finding *orphan_finding = nullptr;
		for (const ProjectCheck::Finding &finding : orphan_result.findings)
			if (finding.text.contains(QStringLiteral("Orphaned")))
				orphan_finding = &finding;
		QVERIFY(orphan_finding);
		const QString orphan_label = CheckFixes::label(
					&project, ProjectCheck::Kind::PlcModelPlacements, *orphan_finding);
		QVERIFY(!orphan_label.isEmpty());
		QVERIFY(!CheckFixes::apply(&project, ProjectCheck::Kind::PlcModelPlacements,
								   *orphan_finding).isEmpty());
		QVERIFY(!project.plcManager().placement(orphan_uuid));
		project.undoStack()->undo();
		QVERIFY(project.plcManager().placement(orphan_uuid));

		const QUuid bad_channel_uuid = project.plcManager().stations.first()
				.devices.first().modules.first().channels.at(1).uuid;
		const ProjectCheck::Result address_result = ProjectCheck::run(
					&project, ProjectCheck::Kind::PlcModelInvalidAddress);
		const ProjectCheck::Finding *address_finding = nullptr;
		for (const ProjectCheck::Finding &finding : address_result.findings)
			if (finding.text.contains(QStringLiteral("offset 99")))
				address_finding = &finding;
		QVERIFY(address_finding);
		const QString address_label = CheckFixes::label(
					&project, ProjectCheck::Kind::PlcModelInvalidAddress, *address_finding);
		QVERIFY(!address_label.isEmpty());
		QVERIFY(!CheckFixes::apply(&project, ProjectCheck::Kind::PlcModelInvalidAddress,
								   *address_finding).isEmpty());
		const PlcChannel *fixed = project.plcManager().channel(bad_channel_uuid);
		QVERIFY(fixed);
		QCOMPARE(fixed->address_offset.value_or(-1), 1);
		QCOMPARE(fixed->address_length.value_or(-1), 1);
		project.undoStack()->undo();
		fixed = project.plcManager().channel(bad_channel_uuid);
		QVERIFY(fixed);
		QCOMPARE(fixed->address_offset.value_or(-1), 99);
		QCOMPARE(fixed->address_length.value_or(-1), 8);

		// Orphaned terminal references can be removed too.
		QETProject ref_project;
		PlcManager ref_manager = makeManager();
		PlcTerminalRef orphan_ref;
		orphan_ref.uuid = QUuid::createUuid();
		orphan_ref.channel_uuid = QUuid::createUuid();
		orphan_ref.element_uuid = QUuid::createUuid();
		ref_manager.terminal_refs << orphan_ref;
		ref_project.setPlcManager(ref_manager);
		const ProjectCheck::Result ref_result = ProjectCheck::run(
					&ref_project, ProjectCheck::Kind::PlcModelReferences);
		const ProjectCheck::Finding *ref_finding = nullptr;
		for (const ProjectCheck::Finding &finding : ref_result.findings)
			if (finding.text.contains(QStringLiteral("Terminal reference points")))
				ref_finding = &finding;
		QVERIFY(ref_finding);
		QVERIFY(!CheckFixes::label(&ref_project,
						ProjectCheck::Kind::PlcModelReferences, *ref_finding).isEmpty());
		QVERIFY(!CheckFixes::apply(&ref_project,
						ProjectCheck::Kind::PlcModelReferences, *ref_finding).isEmpty());
		QVERIFY(!ref_project.plcManager().terminalRef(orphan_ref.uuid));
	}
};

QET_APP_TEST_MAIN(tst_plcchecks)
#include "tst_plcchecks.moc"
