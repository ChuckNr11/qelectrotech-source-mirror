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
#include "plcmanager/PlcAddressing.h"
#include "plcmanager/PlcCatalog.h"
#include "plcmanager/PlcDisplayTemplate.h"
#include "plcmanager/PlcIoImport.h"
#include "plcmanager/PlcSettings.h"
#include "plcmanager/ui/PlcCatalogDialog.h"
#include "plcmanager/ui/PlcIoImportDialog.h"
#include "plcmanager/ui/PlcSettingsDialog.h"
#include "qetapptest.h"
#include "qetproject.h"

#include <QComboBox>
#include <QFile>
#include <QLineEdit>
#include <QTableWidget>
#include <QTemporaryDir>
#include <QtTest>

class tst_plcsettings : public QObject
{
	Q_OBJECT

private slots:
	void applicationSettingsDialogSavesValues()
	{
		QCOMPARE(PlcSettings::defaultScheme(nullptr), QStringLiteral("siemens_s7"));
		QCOMPARE(PlcSettings::tagScope(), PlcTagScope::AddressOwner);
		QCOMPARE(PlcSettings::defaultStationName(nullptr), QStringLiteral("Station_1"));

		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		const QString catalog_dir = dir.filePath(QStringLiteral("catalogs"));
		const QString template_dir = dir.filePath(QStringLiteral("templates"));
		PlcSettingsDialog dialog;
		auto *scope = dialog.findChild<QComboBox *>(QStringLiteral("plc_settings_tag_scope"));
		auto *scheme = dialog.findChild<QComboBox *>(QStringLiteral("plc_settings_scheme"));
		auto *station = dialog.findChild<QLineEdit *>(QStringLiteral("plc_settings_station"));
		auto *device = dialog.findChild<QLineEdit *>(QStringLiteral("plc_settings_device"));
		auto *module = dialog.findChild<QLineEdit *>(QStringLiteral("plc_settings_module"));
		auto *language = dialog.findChild<QComboBox *>(QStringLiteral("plc_settings_language"));
		auto *catalog = dialog.findChild<QLineEdit *>(QStringLiteral("plc_settings_catalog_dir"));
		auto *templates = dialog.findChild<QLineEdit *>(QStringLiteral("plc_settings_template_dir"));
		QVERIFY(scope && scheme && station && device && module && language && catalog && templates);
		scope->setCurrentIndex(scope->findData(int(PlcTagScope::Project)));
		scheme->setCurrentIndex(scheme->findData(QStringLiteral("rockwell_logix")));
		station->setText(QStringLiteral("Line_1"));
		device->setText(QStringLiteral("CPU_A"));
		module->setText(QStringLiteral("Card"));
		language->setCurrentText(QStringLiteral("de"));
		catalog->setText(catalog_dir);
		templates->setText(template_dir);
		dialog.accept();

		QCOMPARE(PlcSettings::tagScope(), PlcTagScope::Project);
		QCOMPARE(PlcSettings::defaultScheme(nullptr), QStringLiteral("rockwell_logix"));
		QCOMPARE(PlcAddressing::defaultSchemeId(), QStringLiteral("rockwell_logix"));
		QCOMPARE(PlcSettings::defaultStationName(nullptr), QStringLiteral("Line_1"));
		QCOMPARE(PlcSettings::defaultDeviceName(nullptr), QStringLiteral("CPU_A"));
		QCOMPARE(PlcSettings::defaultModuleName(nullptr), QStringLiteral("Card"));
		QCOMPARE(PlcSettings::functionTextLanguage(nullptr), QStringLiteral("de"));
		QCOMPARE(PlcSettings::catalogDirectory(), catalog_dir);
		QCOMPARE(PlcSettings::templateDirectory(), template_dir);
		QCOMPARE(PlcCatalogLibrary::defaultDirectory(), catalog_dir);
		QCOMPARE(PlcDisplayTemplateLibrary::defaultDirectory(), template_dir);
		PlcSettings::setTagScope(PlcTagScope::AddressOwner);
	}

	void projectOverridesAndDialogsUseThem()
	{
		PlcSettings::setDefaultScheme(QStringLiteral("siemens_s7"), nullptr);
		PlcSettings::setDefaultStationName(QStringLiteral("AppStation"), nullptr);
		QETProject project;
		PlcSettingsDialog dialog(&project);
		auto *scheme = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_settings_project_scheme"));
		auto *station = dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_settings_project_station"));
		auto *language = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_settings_project_language"));
		QVERIFY(scheme && station && language);
		scheme->setCurrentIndex(scheme->findData(QStringLiteral("iec_61131")));
		station->setText(QStringLiteral("ProjectStation"));
		language->setCurrentText(QStringLiteral("fr"));
		auto *templates = dialog.findChild<QComboBox *>(
					QStringLiteral("plc_settings_template_channel_exploded"));
		QVERIFY(templates);
		QVERIFY(templates->count() > 1);
		templates->setCurrentIndex(1);
		const QString template_uuid = templates->currentData().toString();
		dialog.accept();

		QCOMPARE(PlcSettings::defaultScheme(&project), QStringLiteral("iec_61131"));
		QCOMPARE(PlcSettings::defaultScheme(nullptr), QStringLiteral("siemens_s7"));
		QCOMPARE(PlcSettings::defaultStationName(&project), QStringLiteral("ProjectStation"));
		QCOMPARE(PlcSettings::functionTextLanguage(&project), QStringLiteral("fr"));
		QCOMPARE(PlcSettings::defaultTemplateId(&project, QStringLiteral("channel_exploded")),
				 template_uuid);

		PlcIoImportDialog import_dialog(&project);
		auto *import_scheme = import_dialog.findChild<QComboBox *>(
					QStringLiteral("plc_io_import_scheme"));
		QVERIFY(import_scheme);
		QCOMPARE(import_scheme->currentData().toString(), QStringLiteral("iec_61131"));
		QCOMPARE(import_dialog.options().default_station, QStringLiteral("ProjectStation"));
	}

	void catalogDialogCreatesEditsSavesImportsAndExports()
	{
		QTemporaryDir dir;
		QVERIFY(dir.isValid());
		PlcCatalogDialog dialog(nullptr, dir.path());
		QVERIFY(dialog.catalogs().isEmpty());
		const QUuid catalog_uuid = dialog.addCatalog(QStringLiteral("Test Catalog"));
		QVERIFY(!catalog_uuid.isNull());
		QCOMPARE(dialog.selectedCatalogUuid(), catalog_uuid);
		auto *manufacturer = dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_catalog_catalog_manufacturer"));
		auto *series = dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_catalog_catalog_series"));
		QVERIFY(manufacturer && series);
		manufacturer->setText(QStringLiteral("ACME"));
		series->setText(QStringLiteral("Series X"));

		const QUuid module_uuid = dialog.addModule(catalog_uuid);
		QVERIFY(!module_uuid.isNull());
		QCOMPARE(dialog.selectedObjectKind(), QStringLiteral("module"));
		auto *module_name = dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_catalog_object_name"));
		auto *module_type = dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_catalog_object_type"));
		auto *module_order = dialog.findChild<QLineEdit *>(
					QStringLiteral("plc_catalog_object_order"));
		QVERIFY(module_name && module_type && module_order);
		module_name->setText(QStringLiteral("DI 8x24VDC"));
		module_type->setText(QStringLiteral("SM 521"));
		module_order->setText(QStringLiteral("6ES7 521"));
		auto *channels = dialog.findChild<QTableWidget *>(
					QStringLiteral("plc_catalog_channels"));
		QVERIFY(channels);
		QMetaObject::invokeMethod(&dialog, "addChannelRow");
		QCOMPARE(channels->rowCount(), 1);
		channels->item(0, 0)->setText(QStringLiteral("0"));
		channels->item(0, 1)->setText(QStringLiteral("input"));
		channels->item(0, 2)->setText(QStringLiteral("digital"));
		channels->item(0, 3)->setText(QStringLiteral("bool"));
		channels->item(0, 4)->setText(QStringLiteral("1"));
		channels->item(0, 5)->setText(QStringLiteral("X1"));
		channels->item(0, 6)->setText(QStringLiteral("Input 0"));
		QString error;
		QVERIFY2(dialog.saveAll(&error), qPrintable(error));
		QVERIFY(!QDir(dir.path()).entryList({QStringLiteral("*.qetplc")}).isEmpty());

		// The same catalog is loaded again, including the edited channel.
		PlcCatalogDialog reopened(nullptr, dir.path());
		QCOMPARE(reopened.catalogs().size(), 1);
		const PlcCatalog &loaded = reopened.catalogs().first();
		QCOMPARE(loaded.name, QStringLiteral("Test Catalog"));
		QCOMPARE(loaded.manufacturer, QStringLiteral("ACME"));
		QCOMPARE(loaded.modules.size(), 1);
		QCOMPARE(loaded.modules.first().name, QStringLiteral("DI 8x24VDC"));
		QCOMPARE(loaded.modules.first().channels.size(), 1);
		QCOMPARE(loaded.modules.first().channels.first().terminal, QStringLiteral("X1"));
		QCOMPARE(loaded.modules.first().channels.first().comment, QStringLiteral("Input 0"));

		reopened.selectModule(catalog_uuid, module_uuid);
		QCOMPARE(reopened.selectedObjectUuid(), module_uuid);
		QVERIFY(reopened.duplicateSelected());
		QCOMPARE(reopened.catalogs().first().modules.size(), 2);
		QVERIFY(reopened.deleteSelected());
		QCOMPARE(reopened.catalogs().first().modules.size(), 1);

		const QString export_path = dir.filePath(QStringLiteral("exported.qetplc"));
		reopened.selectCatalog(catalog_uuid);
		QVERIFY2(reopened.exportSelectedCatalog(export_path, &error),
				 qPrintable(error));
		QVERIFY(QFileInfo::exists(export_path));

		QTemporaryDir other_dir;
		QVERIFY(other_dir.isValid());
		PlcCatalogDialog other(nullptr, other_dir.path());
		QVERIFY2(other.importCatalogFile(export_path, &error), qPrintable(error));
		QCOMPARE(other.catalogs().size(), 1);
		QVERIFY2(other.saveAll(&error), qPrintable(error));
		QVERIFY(!QDir(other_dir.path()).entryList({QStringLiteral("*.qetplc")}).isEmpty());

		const QString csv_path = other_dir.filePath(QStringLiteral("table.csv"));
		QFile csv(csv_path);
		QVERIFY(csv.open(QIODevice::WriteOnly));
		QVERIFY(csv.write(
			"Catalog;Manufacturer;Series;Device;Device type;Device order number;"
			"Module;Module type;Order number;Module comment;Channel;IO;Signal;"
			"DataType;Address width;Terminal;Comment\n"
			"TableCat;ACME;T1;CPU1;CPU;CPU-1;DO 8;SM 522;ORD-522;Outputs;"
			"0;DO;digital;bool;;X2;Lamp\n") > 0);
		csv.close();
		QVERIFY2(other.importTableFile(csv_path, QStringLiteral("TableCat"), &error), qPrintable(error));
		const PlcCatalog &imported = other.catalogs().last();
		QCOMPARE(imported.name, QStringLiteral("TableCat"));
		QCOMPARE(imported.modules.size(), 1);
		QCOMPARE(imported.modules.first().channels.first().terminal, QStringLiteral("X2"));

		QVERIFY2(other.installExampleCatalog(&error), qPrintable(error));
		bool has_example = false;
		for (const PlcCatalog &candidate : other.catalogs())
			if (candidate.name == QStringLiteral("Siemens S7-1500 / ET 200SP"))
				has_example = true;
		QVERIFY(has_example);
		QVERIFY(other.saveAll(&error));
		QVERIFY(QDir(other_dir.path()).entryList({QStringLiteral("*.qetplc")}).size() >= 3);
	}
};

QET_APP_TEST_MAIN(tst_plcsettings)
#include "tst_plcsettings.moc"
