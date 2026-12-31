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
#ifndef PLCSETTINGSDIALOG_H
#define PLCSETTINGSDIALOG_H

#include <QDialog>
#include <QHash>
#include <QString>

class QComboBox;
class QLabel;
class QLineEdit;
class QETProject;

/**
	Settings for the PLC Navigator: application defaults (tag scope,
	default address scheme, default names, language, library folders and
	example catalog installation) and, when a project is open, optional
	project-specific overrides for scheme/names/language and preferred
	display templates per kind.
*/
class PlcSettingsDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcSettingsDialog(QETProject *project = nullptr,
								   QWidget *parent = nullptr);

		void accept() override;

	private slots:
		void browseCatalogDirectory();
		void browseTemplateDirectory();
		void installExampleCatalog();

	private:
		QComboBox *makeSchemeCombo(const QString &object_name, bool with_default);
		void loadValues();

		QETProject *m_project = nullptr;
		QComboBox *m_tag_scope = nullptr;
		QComboBox *m_app_scheme = nullptr;
		QLineEdit *m_app_station = nullptr;
		QLineEdit *m_app_device = nullptr;
		QLineEdit *m_app_module = nullptr;
		QComboBox *m_app_language = nullptr;
		QLineEdit *m_catalog_directory = nullptr;
		QLineEdit *m_template_directory = nullptr;
		QLabel *m_status = nullptr;

		QComboBox *m_project_scheme = nullptr;
		QLineEdit *m_project_station = nullptr;
		QLineEdit *m_project_device = nullptr;
		QLineEdit *m_project_module = nullptr;
		QComboBox *m_project_language = nullptr;
		QHash<QString, QComboBox *> m_project_templates;
};

#endif // PLCSETTINGSDIALOG_H
