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
#ifndef PLCIOIMPORTDIALOG_H
#define PLCIOIMPORTDIALOG_H

#include "../PlcIoImport.h"

#include <QDialog>
#include <QHash>
#include <QString>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QETProject;

/**
	Import an I/O list from CSV or XLSX with column mapping, options,
	preview table and one undo step when applied.
*/
class PlcIoImportDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcIoImportDialog(QETProject *project,
								   const QString &path = QString(),
								   QWidget *parent = nullptr);

		bool loadFile(const QString &path, QString *error = nullptr,
					  const QString &sheet_name = QString());
		PlcIoImportOptions options() const;
		const PlcIoImportPreview &preview() const {return m_preview;}
		const PlcTableData &tableData() const {return m_data;}
		void updatePreview();
		bool saveProfile(const QString &name, QString *error = nullptr);
		bool loadProfile(const QString &name);
		void accept() override;

	private slots:
		void browse();
		void mappingChanged();
		void saveProfileClicked();
		void deleteProfileClicked();

	private:
		void fillMappingCombos();
		void refreshProfiles(const QString &selected = QString());

		QETProject *m_project = nullptr;
		PlcTableData m_data;
		PlcIoImportPreview m_preview;
		QLineEdit *m_file_edit = nullptr;
		QComboBox *m_sheet_combo = nullptr;
		QComboBox *m_profile_combo = nullptr;
		QString m_current_path;
		QHash<QString, QComboBox *> m_mapping_combos;
		QComboBox *m_match_combo = nullptr;
		QComboBox *m_policy_combo = nullptr;
		QComboBox *m_scheme_combo = nullptr;
		QCheckBox *m_create_missing = nullptr;
		QTableWidget *m_table = nullptr;
		QLabel *m_status = nullptr;
		QPushButton *m_apply_button = nullptr;
};

#endif // PLCIOIMPORTDIALOG_H
