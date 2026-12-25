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
#include "PlcManagerCommand.h"

#include "qetproject.h"

PlcManagerCommand::PlcManagerCommand(QETProject *project, const PlcManager &before,
									 const PlcManager &after, const QString &text,
									 QUndoCommand *parent, bool mergeable) :
	QUndoCommand(text, parent),
	m_project(project),
	m_before(before),
	m_after(after),
	m_mergeable(mergeable)
{
}

void PlcManagerCommand::undo()
{
	if (m_project)
		m_project->setPlcManager(m_before);
}

void PlcManagerCommand::redo()
{
	if (m_project)
		m_project->setPlcManager(m_after);
}

bool PlcManagerCommand::mergeWith(const QUndoCommand *other)
{
	const auto *next = dynamic_cast<const PlcManagerCommand *>(other);
	if (!next || !m_mergeable || !next->m_mergeable)
		return false;
	if (next->m_project != m_project || !m_project)
		return false;
	if (text() != next->text())
		return false;
	if (next->m_before != m_after || next->m_after == m_after)
		return false;
	m_after = next->m_after;
	return true;
}
