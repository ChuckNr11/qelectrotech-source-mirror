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
#include "plcmanager/PlcAddressing.h"
#include "plcmanager/PlcEditService.h"
#include "plcmanager/ui/PlcAddressingDialog.h"
#include "qetproject.h"
#include "qetresult.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDomDocument>
#include <QPushButton>
#include <QTableWidget>
#include <QtTest>

class tst_plcaddressing : public QObject
{
	Q_OBJECT

private slots:
	void siemensAddressesParseAndFormat()
	{
		const auto parse = [](const QString &raw) {
			return PlcAddressing::parse(raw, QStringLiteral("siemens_s7"));
		};
		PlcStructuredAddress address = parse(QStringLiteral("%I0.0"));
		QVERIFY(address.valid);
		QVERIFY(address.interpreted);
		QCOMPARE(address.area, PlcAddressArea::Input);
		QCOMPARE(address.byte, 0);
		QCOMPARE(address.bit, 0);
		QCOMPARE(address.offset_bits, 0);
		QCOMPARE(address.length_bits, 1);
		QCOMPARE(PlcAddressing::format(address), QStringLiteral("%I0.0"));

		address = parse(QStringLiteral("q64.3"));
		QVERIFY(address.valid);
		QCOMPARE(address.area, PlcAddressArea::Output);
		QCOMPARE(address.offset_bits, 515);
		QCOMPARE(PlcAddressing::format(address), QStringLiteral("%Q64.3"));

		address = parse(QStringLiteral("%IW64"));
		QVERIFY(address.valid);
		QCOMPARE(address.area, PlcAddressArea::Input);
		QCOMPARE(address.length_bits, 16);
		QCOMPARE(address.offset_bits, 512);
		QCOMPARE(PlcAddressing::format(address), QStringLiteral("%IW64"));

		address = parse(QStringLiteral("%IB0"));
		QVERIFY(address.valid);
		QCOMPARE(address.length_bits, 8);
		QCOMPARE(address.offset_bits, 0);

		address = parse(QStringLiteral("%ID4"));
		QVERIFY(address.valid);
		QCOMPARE(address.length_bits, 32);
		QCOMPARE(address.offset_bits, 32);

		address = parse(QStringLiteral("%MW10"));
		QVERIFY(address.valid);
		QCOMPARE(address.area, PlcAddressArea::Memory);
		QCOMPARE(address.offset_bits, 80);
		QCOMPARE(address.length_bits, 16);

		address = parse(QStringLiteral("%PIW64"));
		QVERIFY(address.valid);
		QCOMPARE(address.area, PlcAddressArea::PeripheralInput);
		QCOMPARE(PlcAddressing::format(address), QStringLiteral("%PIW64"));

		address = parse(QStringLiteral("%PQD8"));
		QVERIFY(address.valid);
		QCOMPARE(address.area, PlcAddressArea::PeripheralOutput);
		QCOMPARE(address.offset_bits, 64);
		QCOMPARE(address.length_bits, 32);

		for (const QString &invalid : {
			 QString(), QStringLiteral("%"), QStringLiteral("%I"),
			 QStringLiteral("%IW65"), QStringLiteral("%I0.8"),
			 QStringLiteral("%I0"), QStringLiteral("%X0.0"),
			 QStringLiteral("%IW0.0"), QStringLiteral("%I1..0"),
			 QStringLiteral("%PI0.0"), QStringLiteral("%ID2")}) {
			const PlcStructuredAddress parsed = parse(invalid);
			QVERIFY2(!parsed.valid, qPrintable(invalid));
			QVERIFY(!parsed.interpreted);
		}

		PlcStructuredAddress built;
		QString error;
		QVERIFY2(PlcAddressing::fromBits(PlcAddressArea::Input, 3, 1,
										 QStringLiteral("siemens_s7"),
										 &built, &error),
				 qPrintable(error));
		QCOMPARE(built.raw, QStringLiteral("%I0.3"));
		QVERIFY(!PlcAddressing::fromBits(PlcAddressArea::Input, 2, 16,
										 QStringLiteral("siemens_s7"),
										 &built, &error));
		QVERIFY(!error.isEmpty());
	}

	void additionalSchemesAndTagScope()
	{
		QVERIFY(PlcAddressing::schemeIds().size() >= 4);
		for (const QString &id : PlcAddressing::schemeIds())
			QVERIFY(!PlcAddressing::schemeDisplayName(id).isEmpty());

		PlcStructuredAddress address =
				PlcAddressing::parse(QStringLiteral("%IX0.0"),
									 QStringLiteral("iec_61131"));
		QVERIFY(address.valid);
		QCOMPARE(address.area, PlcAddressArea::Input);
		QCOMPARE(address.offset_bits, 0);
		QCOMPARE(address.length_bits, 1);
		QCOMPARE(PlcAddressing::format(address), QStringLiteral("%IX0.0"));
		address = PlcAddressing::parse(QStringLiteral("%QW4"),
									   QStringLiteral("iec_61131"));
		QVERIFY(address.valid);
		QCOMPARE(address.area, PlcAddressArea::Output);
		QCOMPARE(address.offset_bits, 32);
		QCOMPARE(address.length_bits, 16);
		QCOMPARE(PlcAddressing::format(address), QStringLiteral("%QW4"));
		QVERIFY(!PlcAddressing::parse(QStringLiteral("%PIW0"),
									  QStringLiteral("iec_61131")).valid);

		address = PlcAddressing::parse(QStringLiteral("%I0.0"),
									   QStringLiteral("beckhoff_twincat"));
		QVERIFY(address.valid);
		QCOMPARE(PlcAddressing::format(address), QStringLiteral("%I0.0"));
		address = PlcAddressing::parse(QStringLiteral("%IW0"),
									   QStringLiteral("beckhoff_twincat"));
		QVERIFY(address.valid);
		QCOMPARE(address.length_bits, 16);

		QString rock_error;
		QVERIFY2(PlcAddressing::parse(QStringLiteral("Local:1:I.Data.0"),
									  QStringLiteral("rockwell_logix"),
									  &address, &rock_error),
				 qPrintable(rock_error));
		QCOMPARE(address.area, PlcAddressArea::Input);
		QCOMPARE(address.offset_bits, 32);
		QCOMPARE(address.length_bits, 1);
		QCOMPARE(PlcAddressing::format(address),
				 QStringLiteral("Local:1:I.Data.0"));
		address = PlcAddressing::parse(QStringLiteral("Local:2:O.Data.5"),
									   QStringLiteral("rockwell_logix"));
		QVERIFY(address.valid);
		QCOMPARE(address.area, PlcAddressArea::Output);
		QCOMPARE(address.offset_bits, 69);
		QCOMPARE(PlcAddressing::format(address),
				 QStringLiteral("Local:2:O.Data.5"));
		address = PlcAddressing::parse(QStringLiteral("Local:1:I.Data"),
									   QStringLiteral("rockwell_logix"));
		QVERIFY(address.valid);
		QCOMPARE(address.length_bits, 32);
		QCOMPARE(address.offset_bits, 32);
		QCOMPARE(PlcAddressing::format(address),
				 QStringLiteral("Local:1:I.Data"));
		for (const QString &invalid : {
			 QStringLiteral("Local:1:X.Data.0"),
			 QStringLiteral("Local:1:I.Data.32"),
			 QStringLiteral("Local:-1:I.Data.0"),
			 QStringLiteral("Local:1:I:Other")}) {
			QVERIFY(!PlcAddressing::parse(invalid,
										  QStringLiteral("rockwell_logix")).valid);
		}
		PlcStructuredAddress built;
		QString error;
		QVERIFY2(PlcAddressing::fromBits(
					 PlcAddressArea::Input, 37, 1,
					 QStringLiteral("rockwell_logix"), &built, &error),
				 qPrintable(error));
		QCOMPARE(built.raw, QStringLiteral("Local:1:I.Data.5"));
		QVERIFY2(PlcAddressing::fromBits(
					 PlcAddressArea::Output, 64, 32,
					 QStringLiteral("rockwell_logix"), &built, &error),
				 qPrintable(error));
		QCOMPARE(built.raw, QStringLiteral("Local:2:O.Data"));
		QVERIFY(!PlcAddressing::fromBits(
					PlcAddressArea::Input, 0, 16,
					QStringLiteral("rockwell_logix"), &built, &error));

		const PlcTagScope previous = PlcAddressing::tagScope();
		PlcAddressing::setTagScope(PlcTagScope::Project);
		QCOMPARE(PlcAddressing::tagScope(), PlcTagScope::Project);
		PlcAddressing::setTagScope(PlcTagScope::AddressOwner);
		QCOMPARE(PlcAddressing::tagScope(), PlcTagScope::AddressOwner);
		PlcAddressing::setTagScope(previous);
	}

	void addressValidationChecksChannelData()
	{
		PlcChannel channel;
		channel.io_type = QStringLiteral("input");
		channel.signal_kind = QStringLiteral("digital");
		channel.data_type = QStringLiteral("bool");
		channel.address = QStringLiteral("%I0.0");
		channel.address_offset = 0;
		channel.address_length = 1;
		PlcAddressValidation validation =
				PlcAddressing::validateChannel(channel);
		QVERIFY(validation.ok);
		QVERIFY(validation.interpreted);
		QVERIFY(validation.errors.isEmpty());

		channel.signal_kind = QStringLiteral("analog");
		channel.data_type = QStringLiteral("int");
		channel.address = QStringLiteral("%IW64");
		channel.address_offset = 512;
		channel.address_length = 16;
		validation = PlcAddressing::validateChannel(channel);
		QVERIFY(validation.ok);
		QVERIFY(validation.interpreted);
		QVERIFY(validation.errors.isEmpty());

		PlcChannel broken = channel;
		broken.address_offset = 511;
		validation = PlcAddressing::validateChannel(broken);
		QVERIFY(!validation.ok);
		QVERIFY(!validation.errors.isEmpty());

		broken = channel;
		broken.address_length = 8;
		QVERIFY(!PlcAddressing::validateChannel(broken).ok);

		broken = channel;
		broken.io_type = QStringLiteral("output");
		QVERIFY(!PlcAddressing::validateChannel(broken).ok);

		broken = channel;
		broken.data_type = QStringLiteral("bool");
		QVERIFY(!PlcAddressing::validateChannel(broken).ok);

		broken = channel;
		broken.address = QStringLiteral("RAW_ADDRESS");
		broken.address_offset.reset();
		broken.address_length.reset();
		validation = PlcAddressing::validateChannel(broken);
		QVERIFY(validation.ok);
		QVERIFY(!validation.interpreted);
		QVERIFY(!validation.warnings.isEmpty());

		broken.address.clear();
		validation = PlcAddressing::validateChannel(broken);
		QVERIFY(!validation.ok);
		QVERIFY(!validation.errors.isEmpty());
	}

	void tagValidationAndSuggestions()
	{
		QString error;
		QVERIFY2(PlcAddressing::isValidTag(QStringLiteral("Start_PB"), &error),
				 qPrintable(error));
		QVERIFY(PlcAddressing::isValidTag(QStringLiteral("_Tag2")));
		for (const QString &invalid : {
			 QString(), QStringLiteral(" Start"), QStringLiteral("1Start"),
			 QStringLiteral("Start-PB"), QStringLiteral("Start PB"),
			 QStringLiteral("Start.PB"), QStringLiteral("Start\tPB")})
			QVERIFY2(!PlcAddressing::isValidTag(invalid), qPrintable(invalid));

		QSet<QString> used = {QStringLiteral("Tank_1_Level")};
		QCOMPARE(PlcAddressing::suggestTag(
					 QStringLiteral("Tank 1 Level!"),
					 QStringLiteral("Channel_0"), used),
				 QStringLiteral("Tank_1_Level_2"));
		used.insert(QStringLiteral("Tank_1_Level_2"));
		QCOMPARE(PlcAddressing::suggestTag(
					 QStringLiteral("Tank 1 Level"),
					 QStringLiteral("Channel_0"), used),
				 QStringLiteral("Tank_1_Level_3"));
		QCOMPARE(PlcAddressing::suggestTag(
					 QStringLiteral("1st Valve"), QStringLiteral("Channel_0"), {}),
				 QStringLiteral("T_1st_Valve"));
		QCOMPARE(PlcAddressing::suggestTag(
					 QStringLiteral(""), QStringLiteral("Pump Main"), {}),
				 QStringLiteral("Pump_Main"));
	}

	void addressingDialogPreviewsAndApplies()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		const QUuid uuid = module.channels.at(0).uuid;
		PlcManager manager = project.plcManager();
		for (PlcStation &station : manager.stations)
			for (PlcDevice &device : station.devices)
				for (PlcModule &candidate : device.modules)
					for (PlcChannel &channel : candidate.channels)
						if (channel.uuid == uuid) {
							channel.address.clear();
							channel.address_offset.reset();
							channel.address_length.reset();
							channel.tag.clear();
							channel.function_text = QStringLiteral("New Sensor");
						}
		project.setPlcManager(manager);
		project.undoStack()->clear();

		PlcAddressingDialog dialog(&project, {uuid});
		auto *table = dialog.findChild<QTableWidget *>(
					QStringLiteral("plc_addressing_preview"));
		auto *only_empty = dialog.findChild<QCheckBox *>(
					QStringLiteral("plc_addressing_only_empty"));
		auto *mode = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_addressing_mode"));
		auto *apply = dialog.findChild<QPushButton *>(
					QStringLiteral("plc_addressing_apply"));
		auto *scheme = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_addressing_scheme"));
		QVERIFY(table && only_empty && mode && apply && scheme);
		QCOMPARE(scheme->count(), PlcAddressing::schemeIds().size());
		QVERIFY(only_empty->isChecked());
		QCOMPARE(dialog.mode(), PlcAddressAllocationMode::FirstFree);
		QCOMPARE(table->rowCount(), 1);
		QCOMPARE(table->item(0, 2)->text(), QStringLiteral("%I0.0"));
		QCOMPARE(table->item(0, 4)->text(), QStringLiteral("New_Sensor"));
		QVERIFY(apply->isEnabled());

		mode->setCurrentIndex(1);
		QCOMPARE(dialog.mode(), PlcAddressAllocationMode::Append);
		QCOMPARE(table->item(0, 2)->text(), QStringLiteral("%I72.0"));
		mode->setCurrentIndex(0);
		scheme->setCurrentIndex(1);
		QCOMPARE(dialog.schemeId(), QStringLiteral("iec_61131"));
		QCOMPARE(table->item(0, 2)->text(), QStringLiteral("%IX0.0"));
		scheme->setCurrentIndex(0);
		QCOMPARE(dialog.schemeId(), QStringLiteral("siemens_s7"));
		QCOMPARE(table->item(0, 2)->text(), QStringLiteral("%I0.0"));

		QTest::mouseClick(apply, Qt::LeftButton);
		QCOMPARE(dialog.result(), int(QDialog::Accepted));
		const PlcChannel *updated = project.plcManager().channel(uuid);
		QVERIFY(updated);
		QCOMPARE(updated->address, QStringLiteral("%I0.0"));
		QCOMPARE(updated->tag, QStringLiteral("New_Sensor"));
		QCOMPARE(project.undoStack()->undoText(),
				 QStringLiteral("Auto-address and tag channels"));
		project.undoStack()->undo();
		updated = project.plcManager().channel(uuid);
		QVERIFY(updated->address.isEmpty());
		QVERIFY(updated->tag.isEmpty());
		project.undoStack()->redo();
		updated = project.plcManager().channel(uuid);
		QCOMPARE(updated->address, QStringLiteral("%I0.0"));
		QCOMPARE(updated->tag, QStringLiteral("New_Sensor"));
	}

	void autoAddressFillsGapsAndAppends()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		const QUuid channel_uuid = module.channels.at(2).uuid;
		PlcManager manager = project.plcManager();
		PlcChannel *channel = nullptr;
		for (PlcStation &station : manager.stations)
			for (PlcDevice &device : station.devices)
				for (PlcModule &candidate : device.modules)
					for (PlcChannel &item : candidate.channels)
						if (item.uuid == channel_uuid)
							channel = &item;
		QVERIFY(channel);
		channel->address.clear();
		channel->address_offset.reset();
		channel->address_length.reset();
		project.setPlcManager(manager);
		project.undoStack()->clear();

		QString error;
		QList<PlcAddressProposal> proposals =
				PlcEditService::previewAutoAddress(
					&project, {channel_uuid}, true,
					PlcAddressAllocationMode::FirstFree, &error);
		QVERIFY2(proposals.size() == 1, qPrintable(error));
		QCOMPARE(proposals.first().channel_uuid, channel_uuid);
		QCOMPARE(proposals.first().address, QStringLiteral("%I0.2"));
		QCOMPARE(proposals.first().address_offset, 2);
		QCOMPARE(proposals.first().address_length, 1);

		proposals = PlcEditService::previewAutoAddress(
					&project, {channel_uuid}, true,
					PlcAddressAllocationMode::Append, &error);
		QVERIFY2(proposals.size() == 1, qPrintable(error));
		QCOMPARE(proposals.first().address, QStringLiteral("%I72.0"));
		QCOMPARE(PlcEditService::previewAutoAddress(
					&project, {}, true,
					PlcAddressAllocationMode::FirstFree, &error).size(), 1);

		QVERIFY(PlcEditService::autoAddressChannels(
					&project, {channel_uuid}, true,
					PlcAddressAllocationMode::FirstFree, &error));
		QCOMPARE(project.undoStack()->undoText(),
				 QStringLiteral("Auto-address channels"));
		const PlcChannel *updated = project.plcManager().channel(channel_uuid);
		QVERIFY(updated);
		QCOMPARE(updated->address, QStringLiteral("%I0.2"));
		QVERIFY(updated->address_offset.has_value());
		QCOMPARE(*updated->address_offset, 2);
		QVERIFY(updated->address_length.has_value());
		QCOMPARE(*updated->address_length, 1);
		QVERIFY(PlcAddressing::validateChannel(*updated).ok);
		project.undoStack()->undo();
		QVERIFY(project.plcManager().channel(channel_uuid)->address.isEmpty());
		project.undoStack()->redo();
		QCOMPARE(project.plcManager().channel(channel_uuid)->address,
				 QStringLiteral("%I0.2"));
	}

	void tagGenerationPreviewsAndApplies()
	{
		QETProject project(QStringLiteral(QET_FIXTURES_DIR "/plc-demo.qet"));
		QCOMPARE(project.state(), QETProject::Ok);
		const PlcModule &module = project.plcManager().stations.first()
				.devices.first().modules.first();
		const QUuid first_uuid = module.channels.at(0).uuid;
		const QUuid second_uuid = module.channels.at(1).uuid;
		PlcManager manager = project.plcManager();
		for (PlcStation &station : manager.stations)
			for (PlcDevice &device : station.devices)
				for (PlcModule &candidate : device.modules)
					for (PlcChannel &item : candidate.channels) {
						if (item.uuid == first_uuid) {
							item.tag.clear();
							item.function_text = QStringLiteral("Tank 1 Level!");
						} else if (item.uuid == second_uuid) {
							item.tag.clear();
							item.function_text = QStringLiteral("1st Valve");
						}
					}
		project.setPlcManager(manager);
		project.undoStack()->clear();

		QString error;
		const QList<PlcTagProposal> proposals =
				PlcEditService::previewTags(
					&project, {first_uuid, second_uuid}, false, &error);
		QVERIFY2(proposals.size() == 2, qPrintable(error));
		QCOMPARE(proposals.at(0).channel_uuid, first_uuid);
		QCOMPARE(proposals.at(0).proposed_tag,
				 QStringLiteral("Tank_1_Level_2"));
		QCOMPARE(proposals.at(1).channel_uuid, second_uuid);
		QCOMPARE(proposals.at(1).proposed_tag,
				 QStringLiteral("T_1st_Valve"));
		QVERIFY(PlcEditService::previewTags(
					&project, {module.channels.at(3).uuid}, false, &error).isEmpty());

		QVERIFY(PlcEditService::generateTags(
					&project, {first_uuid, second_uuid}, false, &error));
		QCOMPARE(project.undoStack()->undoText(), QStringLiteral("Generate tags"));
		QCOMPARE(project.plcManager().channel(first_uuid)->tag,
				 QStringLiteral("Tank_1_Level_2"));
		QCOMPARE(project.plcManager().channel(second_uuid)->tag,
				 QStringLiteral("T_1st_Valve"));
		project.undoStack()->undo();
		QVERIFY(project.plcManager().channel(first_uuid)->tag.isEmpty());
		QVERIFY(project.plcManager().channel(second_uuid)->tag.isEmpty());
		project.undoStack()->redo();
		QCOMPARE(project.plcManager().channel(first_uuid)->tag,
				 QStringLiteral("Tank_1_Level_2"));

		const QList<PlcTagProposal> overwrite =
				PlcEditService::previewTags(
					&project, {first_uuid}, true, &error);
		QCOMPARE(overwrite.size(), 1);
		QCOMPARE(overwrite.first().current_tag,
				 QStringLiteral("Tank_1_Level_2"));
		QCOMPARE(overwrite.first().proposed_tag,
				 QStringLiteral("Tank_1_Level_2"));
	}
};

QET_APP_TEST_MAIN(tst_plcaddressing)
#include "tst_plcaddressing.moc"
