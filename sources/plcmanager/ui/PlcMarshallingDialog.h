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
#ifndef PLCMARSHALLINGDIALOG_H
#define PLCMARSHALLINGDIALOG_H

#include "../PlcMarshalling.h"

#include <QDialog>
#include <QList>
#include <QString>
#include <QUuid>

class QComboBox;
class QLabel;
class QLineEdit;
class QPushButton;
class QTableWidget;
class QETProject;

/**
	Assigns one PLC channel to terminals of the project's terminal strips
	(marshalling). Existing assignments are listed, can be changed or
	removed; every change is one undo step.
*/
class PlcMarshallingDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcMarshallingDialog(QETProject *project,
									  const QUuid &channel_uuid,
									  const QUuid &picked_element_uuid = QUuid(),
									  QWidget *parent = nullptr);

		QList<PlcTerminalRef> refs() const {return m_refs;}
		int terminalCount() const;
		int selectedTerminalIndex() const;
		void setExternalTerminal(int index);
		void setRole(const QString &role);
		void setComment(const QString &comment);
		void selectRefRow(int row);
		bool assign();
		bool removeSelectedRef();
		QString statusText() const;

	private:
		void refresh();
		void fillTerminalCombo(bool prefer_picked);
		void onRefSelectionChanged();
		void updateAssignButton();
		QString terminalLabel(const PlcTerminalRef &ref) const;

		QETProject *m_project = nullptr;
		QUuid m_channel_uuid;
		QUuid m_picked_element_uuid;
		QUuid m_editing_ref_uuid;
		QList<PlcExternalTerminal> m_terminals;
		QList<PlcTerminalRef> m_refs;
		QLabel *m_channel_label = nullptr;
		QTableWidget *m_refs_table = nullptr;
		QComboBox *m_terminal_combo = nullptr;
		QLineEdit *m_role_edit = nullptr;
		QLineEdit *m_comment_edit = nullptr;
		QLabel *m_status = nullptr;
		QPushButton *m_assign_button = nullptr;
		QPushButton *m_remove_button = nullptr;
};

#endif // PLCMARSHALLINGDIALOG_H
