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
#include "PlcSettingsDialog.h"

#include "../PlcAddressing.h"
#include "../PlcDisplayTemplate.h"
#include "../PlcSettings.h"
#include "qetproject.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTabWidget>
#include <QVBoxLayout>

PlcSettingsDialog::PlcSettingsDialog(QETProject *project, QWidget *parent) :
	QDialog(parent),
	m_project(project)
{
	setObjectName(QStringLiteral("plc_settings_dialog"));
	setWindowTitle(tr("PLC Navigator Settings"));
	resize(680, 560);

	auto *layout = new QVBoxLayout(this);
	auto *tabs = new QTabWidget(this);
	layout->addWidget(tabs, 1);

	auto *app_page = new QWidget(tabs);
	auto *app_layout = new QVBoxLayout(app_page);
	auto *app_form = new QFormLayout();
	m_tag_scope = new QComboBox(app_page);
	m_tag_scope->setObjectName(QStringLiteral("plc_settings_tag_scope"));
	m_tag_scope->addItem(tr("Per address owner (CPU)"),
						 int(PlcTagScope::AddressOwner));
	m_tag_scope->addItem(tr("Whole project"), int(PlcTagScope::Project));
	app_form->addRow(tr("Tag scope:"), m_tag_scope);
	m_app_scheme = makeSchemeCombo(QStringLiteral("plc_settings_scheme"), false);
	app_form->addRow(tr("Default address scheme:"), m_app_scheme);
	m_app_station = new QLineEdit(app_page);
	m_app_station->setObjectName(QStringLiteral("plc_settings_station"));
	app_form->addRow(tr("Default station name:"), m_app_station);
	m_app_device = new QLineEdit(app_page);
	m_app_device->setObjectName(QStringLiteral("plc_settings_device"));
	app_form->addRow(tr("Default device name:"), m_app_device);
	m_app_module = new QLineEdit(app_page);
	m_app_module->setObjectName(QStringLiteral("plc_settings_module"));
	app_form->addRow(tr("Default module name:"), m_app_module);
	m_app_language = new QComboBox(app_page);
	m_app_language->setObjectName(QStringLiteral("plc_settings_language"));
	m_app_language->setEditable(true);
	m_app_language->addItems({QStringLiteral("en"), QStringLiteral("de"),
							  QStringLiteral("fr"), QStringLiteral("es")});
	app_form->addRow(tr("Function text language:"), m_app_language);
	app_layout->addLayout(app_form);

	auto *catalog_row = new QHBoxLayout();
	m_catalog_directory = new QLineEdit(app_page);
	m_catalog_directory->setObjectName(QStringLiteral("plc_settings_catalog_dir"));
	catalog_row->addWidget(m_catalog_directory, 1);
	auto *catalog_browse = new QPushButton(tr("Browse..."), app_page);
	catalog_browse->setObjectName(QStringLiteral("plc_settings_catalog_browse"));
	catalog_row->addWidget(catalog_browse);
	app_layout->addWidget(new QLabel(tr("Catalog folder:"), app_page));
	app_layout->addLayout(catalog_row);

	auto *template_row = new QHBoxLayout();
	m_template_directory = new QLineEdit(app_page);
	m_template_directory->setObjectName(QStringLiteral("plc_settings_template_dir"));
	template_row->addWidget(m_template_directory, 1);
	auto *template_browse = new QPushButton(tr("Browse..."), app_page);
	template_browse->setObjectName(QStringLiteral("plc_settings_template_browse"));
	template_row->addWidget(template_browse);
	app_layout->addWidget(new QLabel(tr("Display template folder:"), app_page));
	app_layout->addLayout(template_row);

	auto *example_row = new QHBoxLayout();
	auto *example_button = new QPushButton(tr("Install example catalog"), app_page);
	example_button->setObjectName(QStringLiteral("plc_settings_install_example"));
	example_row->addWidget(example_button);
	example_row->addStretch(1);
	app_layout->addLayout(example_row);
	app_layout->addStretch(1);
	tabs->addTab(app_page, tr("Application"));

	if (m_project) {
		auto *project_page = new QWidget(tabs);
		auto *project_layout = new QVBoxLayout(project_page);
		auto *hint = new QLabel(tr(
				"Empty fields use the application defaults. Project settings "
				"override them for this project only."), project_page);
		hint->setWordWrap(true);
		project_layout->addWidget(hint);
		auto *project_form = new QFormLayout();
		m_project_scheme = makeSchemeCombo(
					QStringLiteral("plc_settings_project_scheme"), true);
		project_form->addRow(tr("Address scheme:"), m_project_scheme);
		m_project_station = new QLineEdit(project_page);
		m_project_station->setObjectName(QStringLiteral("plc_settings_project_station"));
		project_form->addRow(tr("Station name:"), m_project_station);
		m_project_device = new QLineEdit(project_page);
		m_project_device->setObjectName(QStringLiteral("plc_settings_project_device"));
		project_form->addRow(tr("Device name:"), m_project_device);
		m_project_module = new QLineEdit(project_page);
		m_project_module->setObjectName(QStringLiteral("plc_settings_project_module"));
		project_form->addRow(tr("Module name:"), m_project_module);
		m_project_language = new QComboBox(project_page);
		m_project_language->setObjectName(QStringLiteral("plc_settings_project_language"));
		m_project_language->setEditable(true);
		m_project_language->addItems({QStringLiteral("en"), QStringLiteral("de"),
									  QStringLiteral("fr"), QStringLiteral("es")});
		project_form->addRow(tr("Function text language:"), m_project_language);
		project_layout->addLayout(project_form);

		auto *templates_group = new QGroupBox(tr("Default display templates"), project_page);
		auto *templates_form = new QFormLayout(templates_group);
		PlcDisplayTemplateLibrary library;
		library.reload();
		const QList<PlcDisplayTemplate> all_templates = library.allTemplates();
		for (const QString &kind : PlcDisplayTemplate::kinds()) {
			auto *combo = new QComboBox(templates_group);
			combo->setObjectName(QStringLiteral("plc_settings_template_") + kind);
			combo->addItem(tr("(application default)"), QString());
			for (const PlcDisplayTemplate &display_template : all_templates) {
				if (display_template.kind != kind)
					continue;
				combo->addItem(tr("%1 (%2)").arg(display_template.name,
												  display_template.id),
							   display_template.uuid.toString());
			}
			templates_form->addRow(kind, combo);
			m_project_templates.insert(kind, combo);
		}
		project_layout->addWidget(templates_group);
		project_layout->addStretch(1);
		tabs->addTab(project_page, tr("Project"));
	}

	m_status = new QLabel(this);
	m_status->setObjectName(QStringLiteral("plc_settings_status"));
	m_status->setWordWrap(true);
	layout->addWidget(m_status);

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	layout->addWidget(buttons);

	connect(buttons, &QDialogButtonBox::accepted, this, &PlcSettingsDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(catalog_browse, &QPushButton::clicked,
			this, &PlcSettingsDialog::browseCatalogDirectory);
	connect(template_browse, &QPushButton::clicked,
			this, &PlcSettingsDialog::browseTemplateDirectory);
	connect(example_button, &QPushButton::clicked,
			this, &PlcSettingsDialog::installExampleCatalog);

	loadValues();
}

QComboBox *PlcSettingsDialog::makeSchemeCombo(const QString &object_name,
											  bool with_default)
{
	auto *combo = new QComboBox(this);
	combo->setObjectName(object_name);
	if (with_default)
		combo->addItem(tr("(application default)"), QString());
	for (const QString &scheme_id : PlcAddressing::schemeIds())
		combo->addItem(PlcAddressing::schemeDisplayName(scheme_id), scheme_id);
	return combo;
}

void PlcSettingsDialog::loadValues()
{
	{
		const QSignalBlocker blocker(m_tag_scope);
		const int index = m_tag_scope->findData(int(PlcSettings::tagScope()));
		m_tag_scope->setCurrentIndex(index < 0 ? 0 : index);
	}
	auto set_combo = [](QComboBox *combo, const QString &value) {
		const QSignalBlocker blocker(combo);
		const int index = combo->findData(value);
		if (index >= 0)
			combo->setCurrentIndex(index);
		else
			combo->setCurrentIndex(0);
	};
	set_combo(m_app_scheme, PlcSettings::defaultScheme(nullptr));
	m_app_station->setText(PlcSettings::defaultStationName(nullptr));
	m_app_device->setText(PlcSettings::defaultDeviceName(nullptr));
	m_app_module->setText(PlcSettings::defaultModuleName(nullptr));
	m_app_language->setCurrentText(PlcSettings::functionTextLanguage(nullptr));
	m_catalog_directory->setText(PlcSettings::catalogDirectory());
	m_template_directory->setText(PlcSettings::templateDirectory());

	if (!m_project)
		return;
	const DiagramContext properties = m_project->projectProperties();
	const auto property = [&properties](const QString &key) {
		return properties.value(QStringLiteral("plc_") + key).toString().trimmed();
	};
	set_combo(m_project_scheme, property(QStringLiteral("default_address_scheme")));
	m_project_station->setText(property(QStringLiteral("default_station_name")));
	m_project_station->setPlaceholderText(PlcSettings::defaultStationName(nullptr));
	m_project_device->setText(property(QStringLiteral("default_device_name")));
	m_project_device->setPlaceholderText(PlcSettings::defaultDeviceName(nullptr));
	m_project_module->setText(property(QStringLiteral("default_module_name")));
	m_project_module->setPlaceholderText(PlcSettings::defaultModuleName(nullptr));
	m_project_language->setCurrentText(property(QStringLiteral("function_text_language")));
	m_project_language->lineEdit()->setPlaceholderText(
				PlcSettings::functionTextLanguage(nullptr));
	for (auto it = m_project_templates.cbegin() ;
		 it != m_project_templates.cend() ; ++it)
		set_combo(it.value(), property(QStringLiteral("default_template_") + it.key()));
}

void PlcSettingsDialog::browseCatalogDirectory()
{
	const QString path = QFileDialog::getExistingDirectory(
				this, tr("Catalog folder"), m_catalog_directory->text());
	if (!path.isEmpty())
		m_catalog_directory->setText(path);
}

void PlcSettingsDialog::browseTemplateDirectory()
{
	const QString path = QFileDialog::getExistingDirectory(
				this, tr("Display template folder"), m_template_directory->text());
	if (!path.isEmpty())
		m_template_directory->setText(path);
}

void PlcSettingsDialog::installExampleCatalog()
{
	QString error;
	if (!PlcSettings::installExampleCatalog(&error)) {
		m_status->setText(error.isEmpty() ? tr("Could not install the example catalog.")
										  : error);
		return;
	}
	m_status->setText(tr("Example catalog installed in %1.")
					  .arg(PlcSettings::catalogDirectory()));
}

void PlcSettingsDialog::accept()
{
	PlcSettings::setTagScope(static_cast<PlcTagScope>(
								 m_tag_scope->currentData().toInt()));
	PlcSettings::setDefaultScheme(m_app_scheme->currentData().toString(), nullptr);
	PlcSettings::setDefaultStationName(m_app_station->text(), nullptr);
	PlcSettings::setDefaultDeviceName(m_app_device->text(), nullptr);
	PlcSettings::setDefaultModuleName(m_app_module->text(), nullptr);
	PlcSettings::setFunctionTextLanguage(m_app_language->currentText(), nullptr);
	if (m_catalog_directory->text().trimmed()
			!= PlcSettings::catalogDirectory())
		PlcSettings::setCatalogDirectory(m_catalog_directory->text());
	if (m_template_directory->text().trimmed()
			!= PlcSettings::templateDirectory())
		PlcSettings::setTemplateDirectory(m_template_directory->text());
	if (m_project) {
		PlcSettings::setDefaultScheme(m_project_scheme->currentData().toString(),
									  m_project);
		PlcSettings::setDefaultStationName(m_project_station->text(), m_project);
		PlcSettings::setDefaultDeviceName(m_project_device->text(), m_project);
		PlcSettings::setDefaultModuleName(m_project_module->text(), m_project);
		PlcSettings::setFunctionTextLanguage(m_project_language->currentText(),
											 m_project);
		for (auto it = m_project_templates.cbegin() ;
			 it != m_project_templates.cend() ; ++it)
			PlcSettings::setDefaultTemplateId(m_project, it.key(),
											  it.value()->currentData().toString());
	}
	QDialog::accept();
}
