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
#ifndef PLCTREECOLUMNSDIALOG_H
#define PLCTREECOLUMNSDIALOG_H

#include "../PlcNavigatorModel.h"

#include <QDialog>

class QComboBox;
class QListWidget;

/**
	Dialog to choose and order the fields shown in the PLC Navigator tree's
	"PLC structure" and "Details" columns for each node kind.
*/
class PlcTreeColumnsDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcTreeColumnsDialog(const PlcTreeColumnConfig &config,
									  QWidget *parent = nullptr);
		PlcTreeColumnConfig config() const {return m_config;}

	private slots:
		void nodeChanged(int index);
		void resetDefaults();

	private:
		void commitCurrent();
		void loadNode(PlcTreeNodeKind kind);
		void fillList(QListWidget *list, const QList<PlcTreeField> &selected,
					  PlcTreeNodeKind kind);
		QList<PlcTreeField> selectedFields(const QListWidget *list) const;

		PlcTreeColumnConfig m_config;
		PlcTreeNodeKind m_current = PlcTreeNodeKind::Station;
		QComboBox *m_node_combo = nullptr;
		QListWidget *m_structure = nullptr;
		QListWidget *m_details = nullptr;
};

#endif // PLCTREECOLUMNSDIALOG_H
