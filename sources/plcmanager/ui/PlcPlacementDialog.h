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
#ifndef PLCPLACEMENTDIALOG_H
#define PLCPLACEMENTDIALOG_H

#include "../PlcDisplayTemplate.h"

#include <QDialog>
#include <QList>
#include <QPointF>
#include <QString>
#include <QUuid>

class Diagram;
class QComboBox;
class QDoubleSpinBox;
class QETProject;

/**
	Choose the display template, target folio and position for a new PLC
	placement. The template list only offers kinds that fit the selected
	model object (station, device, module or channel).
*/
class PlcPlacementDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit PlcPlacementDialog(QETProject *project,
									const QUuid &model_uuid,
									QWidget *parent = nullptr);

		PlcDisplayTemplate displayTemplate() const;
		Diagram *folio() const;
		QPointF position() const;
		bool validate(QString *error = nullptr) const;
		void accept() override;

	private:
		QETProject *m_project = nullptr;
		QUuid m_model_uuid;
		QList<PlcDisplayTemplate> m_templates;
		QList<Diagram *> m_folios;
		QComboBox *m_template_combo = nullptr;
		QComboBox *m_folio_combo = nullptr;
		QDoubleSpinBox *m_x_spin = nullptr;
		QDoubleSpinBox *m_y_spin = nullptr;
};

#endif // PLCPLACEMENTDIALOG_H
