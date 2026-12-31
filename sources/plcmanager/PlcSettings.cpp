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
#include "PlcSettings.h"

#include "PlcCatalog.h"
#include "qetapp.h"
#include "qetproject.h"

#include <QDir>
#include <QSettings>

namespace {

const char *const ProjectPrefix = "plc_";

QString projectKey(const QString &name)
{
	return QLatin1String(ProjectPrefix) + name;
}

QString projectValue(QETProject *project, const QString &key)
{
	if (!project)
		return QString();
	return project->projectProperties().value(projectKey(key)).toString().trimmed();
}

void setProjectValue(QETProject *project, const QString &key, const QString &value)
{
	if (!project || project->isReadOnly())
		return;
	DiagramContext properties = project->projectProperties();
	const QString full_key = projectKey(key);
	if (properties.value(full_key).toString() == value)
		return;
	if (value.isEmpty())
		properties.remove(full_key);
	else
		properties.addValue(full_key, value);
	project->setUnshownProjectProperties(properties);
	project->setModified(true);
}

QString stringSetting(const QString &key, const QString &fallback)
{
	const QString value = QSettings().value(key).toString().trimmed();
	return value.isEmpty() ? fallback : value;
}

void setStringSetting(const QString &key, const QString &value)
{
	QSettings settings;
	if (value.trimmed().isEmpty())
		settings.remove(key);
	else
		settings.setValue(key, value.trimmed());
	settings.sync();
}

} // namespace

QString PlcSettings::defaultScheme(QETProject *project)
{
	const QString project_scheme = projectValue(
				project, QStringLiteral("default_address_scheme"));
	if (PlcAddressing::isSupportedScheme(project_scheme)
			&& !project_scheme.isEmpty())
		return project_scheme;
	return PlcAddressing::defaultSchemeId();
}

void PlcSettings::setDefaultScheme(const QString &scheme_id, QETProject *project)
{
	const QString id = scheme_id.trimmed();
	const QString value = PlcAddressing::isSupportedScheme(id) ? id : QString();
	if (project)
		setProjectValue(project, QStringLiteral("default_address_scheme"), value);
	else
		setStringSetting(QStringLiteral("plc_navigator/default_address_scheme"), value);
}

QString PlcSettings::defaultStationName(QETProject *project)
{
	const QString value = projectValue(project, QStringLiteral("default_station_name"));
	return value.isEmpty() ? stringSetting(QStringLiteral("plc_navigator/default_station_name"),
										   QStringLiteral("Station_1")) : value;
}

void PlcSettings::setDefaultStationName(const QString &name, QETProject *project)
{
	if (project)
		setProjectValue(project, QStringLiteral("default_station_name"), name.trimmed());
	else
		setStringSetting(QStringLiteral("plc_navigator/default_station_name"), name);
}

QString PlcSettings::defaultDeviceName(QETProject *project)
{
	const QString value = projectValue(project, QStringLiteral("default_device_name"));
	return value.isEmpty() ? stringSetting(QStringLiteral("plc_navigator/default_device_name"),
										   QStringLiteral("Device_1")) : value;
}

void PlcSettings::setDefaultDeviceName(const QString &name, QETProject *project)
{
	if (project)
		setProjectValue(project, QStringLiteral("default_device_name"), name.trimmed());
	else
		setStringSetting(QStringLiteral("plc_navigator/default_device_name"), name);
}

QString PlcSettings::defaultModuleName(QETProject *project)
{
	const QString value = projectValue(project, QStringLiteral("default_module_name"));
	return value.isEmpty() ? stringSetting(QStringLiteral("plc_navigator/default_module_name"),
										   QStringLiteral("Module")) : value;
}

void PlcSettings::setDefaultModuleName(const QString &name, QETProject *project)
{
	if (project)
		setProjectValue(project, QStringLiteral("default_module_name"), name.trimmed());
	else
		setStringSetting(QStringLiteral("plc_navigator/default_module_name"), name);
}

QString PlcSettings::functionTextLanguage(QETProject *project)
{
	const QString value = projectValue(project, QStringLiteral("function_text_language"));
	return value.isEmpty() ? stringSetting(QStringLiteral("plc_navigator/function_text_language"),
										   QStringLiteral("en")) : value;
}

void PlcSettings::setFunctionTextLanguage(const QString &language, QETProject *project)
{
	if (project)
		setProjectValue(project, QStringLiteral("function_text_language"),
						language.trimmed());
	else
		setStringSetting(QStringLiteral("plc_navigator/function_text_language"), language);
}

QString PlcSettings::catalogDirectory()
{
	const QString configured = QSettings().value(
				QStringLiteral("plc_navigator/catalog_directory")).toString().trimmed();
	return configured.isEmpty()
			? QDir(QETApp::configDir()).filePath(QStringLiteral("plccatalogs"))
			: QDir(configured).absolutePath();
}

void PlcSettings::setCatalogDirectory(const QString &directory)
{
	setStringSetting(QStringLiteral("plc_navigator/catalog_directory"), directory);
}

QString PlcSettings::templateDirectory()
{
	const QString configured = QSettings().value(
				QStringLiteral("plc_navigator/template_directory")).toString().trimmed();
	return configured.isEmpty()
			? QDir(QETApp::configDir()).filePath(QStringLiteral("plcdisplays"))
			: QDir(configured).absolutePath();
}

void PlcSettings::setTemplateDirectory(const QString &directory)
{
	setStringSetting(QStringLiteral("plc_navigator/template_directory"), directory);
}

PlcTagScope PlcSettings::tagScope()
{
	return PlcAddressing::tagScope();
}

void PlcSettings::setTagScope(PlcTagScope scope)
{
	PlcAddressing::setTagScope(scope);
}

QString PlcSettings::defaultTemplateId(QETProject *project,
									   const QString &display_kind)
{
	const QString key = QStringLiteral("default_template_") + display_kind;
	const QString value = projectValue(project, key);
	return value.isEmpty()
			? QSettings().value(QStringLiteral("plc_navigator/") + key).toString().trimmed()
			: value;
}

void PlcSettings::setDefaultTemplateId(QETProject *project,
									   const QString &display_kind,
									   const QString &template_id)
{
	const QString key = QStringLiteral("default_template_") + display_kind;
	if (project)
		setProjectValue(project, key, template_id.trimmed());
	else
		setStringSetting(QStringLiteral("plc_navigator/") + key, template_id);
}

bool PlcSettings::installExampleCatalog(QString *error)
{
	PlcCatalogLibrary library;
	return library.saveCatalog(PlcCatalog::siemensS7Example(), error);
}
