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
#ifndef PLCDISTRIBUTEDIALOG_H
#define PLCDISTRIBUTEDIALOG_H

#include "../PlcDisplayTemplate.h"

#include <QDialog>
#include <QList>
#include <QPointF>
#include <QString>
#include <QUuid>

class Diagram;
class QComboBox;
class QDoubleSpinBox;
class QListWidget;
class QSpinBox;
class QETProject;

/**
	Choose channels of one module and a grid layout for distributing their
	channel symbols on a folio. The result is placed as one undo step.
*/
class PlcDistributeDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcDistributeDialog(QETProject *project,
									 const QUuid &module_uuid,
									 const QList<QUuid> &preselected_channels = {},
									 QWidget *parent = nullptr);

		QList<QUuid> selectedChannelUuids() const;
		PlcDisplayTemplate displayTemplate() const;
		Diagram *folio() const;
		QPointF startPosition() const;
		int columns() const;
		QPointF spacing() const;
		bool validate(QString *error = nullptr) const;
		void accept() override;

	private:
		QETProject *m_project = nullptr;
		QUuid m_module_uuid;
		QList<PlcDisplayTemplate> m_templates;
		QList<Diagram *> m_folios;
		QListWidget *m_channels = nullptr;
		QComboBox *m_template_combo = nullptr;
		QComboBox *m_folio_combo = nullptr;
		QDoubleSpinBox *m_x_spin = nullptr;
		QDoubleSpinBox *m_y_spin = nullptr;
		QSpinBox *m_columns_spin = nullptr;
		QDoubleSpinBox *m_dx_spin = nullptr;
		QDoubleSpinBox *m_dy_spin = nullptr;
};

#endif // PLCDISTRIBUTEDIALOG_H
