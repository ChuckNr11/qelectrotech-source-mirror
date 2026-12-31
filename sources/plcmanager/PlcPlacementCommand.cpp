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
#include "PlcPlacementCommand.h"

#include "PlcBoundElement.h"
#include "diagram.h"
#include "qetproject.h"

PlcPlacementCommand::PlcPlacementCommand(
		QETProject *project, Diagram *diagram, PlcBoundElement *element,
		const QPointF &position_before, const QPointF &position_after,
		const PlcManager &before, const PlcManager &after,
		const QString &text, bool element_present_before,
		bool element_present_after,
		QUndoCommand *parent) :
	QUndoCommand(text, parent),
	m_project(project),
	m_diagram(diagram),
	m_element(element),
	m_position_before(position_before),
	m_position_after(position_after),
	m_before(before),
	m_after(after),
	m_element_present_before(element_present_before),
	m_element_present_after(element_present_after)
{
	if (m_diagram && m_element)
		m_diagram->qgiManager().manage(m_element);
}

PlcPlacementCommand::~PlcPlacementCommand()
{
	if (m_diagram && m_element)
		m_diagram->qgiManager().release(m_element);
}

void PlcPlacementCommand::redo()
{
	if (m_project)
		m_project->setPlcManager(m_after);
	if (m_diagram && m_element) {
		if (m_element_present_after) {
			if (m_element->scene() != m_diagram)
				m_diagram->addItem(m_element);
			m_element->setPos(m_position_after);
		} else if (m_element->scene() == m_diagram) {
			m_diagram->removeItem(m_element);
		}
	}
	if (m_project)
		PlcBoundElement::updateProjectXrefs(m_project);
	QUndoCommand::redo();
}

void PlcPlacementCommand::undo()
{
	if (m_diagram && m_element) {
		if (m_element_present_before) {
			if (m_element->scene() != m_diagram)
				m_diagram->addItem(m_element);
			m_element->setPos(m_position_before);
		} else if (m_element->scene() == m_diagram) {
			m_diagram->removeItem(m_element);
		}
	}
	if (m_project)
		m_project->setPlcManager(m_before);
	if (m_project)
		PlcBoundElement::updateProjectXrefs(m_project);
	QUndoCommand::undo();
}
