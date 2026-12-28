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
#ifndef PLCSETTINGS_H
#define PLCSETTINGS_H

#include "PlcAddressing.h"

#include <QCoreApplication>
#include <QString>

class QETProject;

/**
	User (QSettings) and project (project properties) defaults for the
	PLC Navigator: address scheme, default names for new objects, function
	text language, library directories, tag scope and preferred display
	templates. Project values override application values; empty project
	values fall back to the application default.
*/
class PlcSettings
{
	Q_DECLARE_TR_FUNCTIONS(PlcSettings)

	public:
		static QString defaultScheme(QETProject *project = nullptr);
		static void setDefaultScheme(const QString &scheme_id,
									 QETProject *project = nullptr);

		static QString defaultStationName(QETProject *project = nullptr);
		static void setDefaultStationName(const QString &name,
										  QETProject *project = nullptr);
		static QString defaultDeviceName(QETProject *project = nullptr);
		static void setDefaultDeviceName(const QString &name,
										 QETProject *project = nullptr);
		static QString defaultModuleName(QETProject *project = nullptr);
		static void setDefaultModuleName(const QString &name,
										 QETProject *project = nullptr);

		static QString functionTextLanguage(QETProject *project = nullptr);
		static void setFunctionTextLanguage(const QString &language,
											QETProject *project = nullptr);

		static QString catalogDirectory();
		static void setCatalogDirectory(const QString &directory);
		static QString templateDirectory();
		static void setTemplateDirectory(const QString &directory);

		static PlcTagScope tagScope();
		static void setTagScope(PlcTagScope scope);

		static QString defaultTemplateId(QETProject *project,
										 const QString &display_kind);
		static void setDefaultTemplateId(QETProject *project,
										 const QString &display_kind,
										 const QString &template_id);

		static bool installExampleCatalog(QString *error = nullptr);
};

#endif // PLCSETTINGS_H
