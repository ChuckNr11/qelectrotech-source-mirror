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
#ifndef PLCDISPLAYTEMPLATELIBRARYDIALOG_H
#define PLCDISPLAYTEMPLATELIBRARYDIALOG_H

#include "../PlcDisplayRenderer.h"
#include "../PlcDisplayTemplate.h"

#include <QDialog>

class QLabel;
class QPushButton;
class QTreeWidget;

/**
	Manager for the built-in and user PLC display templates: list them,
	duplicate, edit with live preview, delete user templates and import or
	export .qetplcdisp files.
*/
class PlcDisplayTemplateLibraryDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcDisplayTemplateLibraryDialog(
				PlcDisplayTemplateLibrary *library,
				const PlcDisplayModule &sample_module,
				const PlcDisplayRack &sample_rack = PlcDisplayRack(),
				QWidget *parent = nullptr);

		QUuid selectedTemplateUuid() const;

	private slots:
		void duplicateSelected();
		void editSelected();
		void deleteSelected();
		void importTemplate();
		void exportTemplate();
		void updateButtons();

	private:
		void refreshList(const QUuid &select_uuid = QUuid());
		bool isBuiltIn(const QUuid &uuid) const;
		QString uniqueId(const QString &base) const;
		void showError(const QString &error);

		PlcDisplayTemplateLibrary *m_library = nullptr;
		PlcDisplayModule m_module;
		PlcDisplayRack m_rack;
		QTreeWidget *m_list = nullptr;
		QLabel *m_status = nullptr;
		QPushButton *m_duplicate_button = nullptr;
		QPushButton *m_edit_button = nullptr;
		QPushButton *m_delete_button = nullptr;
		QPushButton *m_import_button = nullptr;
		QPushButton *m_export_button = nullptr;
};

#endif // PLCDISPLAYTEMPLATELIBRARYDIALOG_H
