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
#ifndef PLCPLACEMENTCOMMAND_H
#define PLCPLACEMENTCOMMAND_H

#include "PlcModel.h"

#include <QPointF>
#include <QPointer>
#include <QUndoCommand>

class Diagram;
class PlcBoundElement;
class QETProject;

/**
	Undo step that changes one placement in the PLC model and adds,
	removes or moves its bound QElectroTech element on a folio together.
*/
class PlcPlacementCommand : public QUndoCommand
{
	public:
		PlcPlacementCommand(QETProject *project, Diagram *diagram,
							PlcBoundElement *element,
							const QPointF &position_before,
							const QPointF &position_after,
							const PlcManager &before, const PlcManager &after,
							const QString &text,
							bool element_present_before,
							bool element_present_after,
							QUndoCommand *parent = nullptr);
		~PlcPlacementCommand() override;

		void undo() override;
		void redo() override;

	private:
		QPointer<QETProject> m_project;
		QPointer<Diagram> m_diagram;
		QPointer<PlcBoundElement> m_element;
		QPointF m_position_before;
		QPointF m_position_after;
		PlcManager m_before;
		PlcManager m_after;
		bool m_element_present_before = true;
		bool m_element_present_after = true;
};

#endif // PLCPLACEMENTCOMMAND_H
