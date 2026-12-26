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
#include <QObject>
#include "createterminalcommand.h"
#include <TerminalStrip/UndoCommand/addterminalstripcommand.h>
#include <TerminalStrip/UndoCommand/addterminaltostripcommand.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>
#include <qetproject.h>

CreateTerminalCommand::CreateTerminalCommand(
		QETProject *project,
		const QString &installation,
		const QString &location,
		const QString &group_name,
		const QVector<QSharedPointer<RealTerminal>> &spares,
		TerminalStrip *existing_strip,
		QUndoCommand *parent) :
	QUndoCommand(parent),
	m_project(project)
{
	if (existing_strip) {
		m_strip = existing_strip;
	} else if (project) {
		auto *strip_ = new TerminalStrip(installation, location, group_name, project);
		m_strip = strip_;
		new AddTerminalStripCommand(strip_, project, this);
	}
	if (m_strip) {
		new AddSpareTerminalsCommand(m_strip, -1, spares, this);
	}
	const auto count_ = spares.size();
	setText(group_name.isEmpty()
			? QObject::tr("Create %n terminal(s)", "", count_)
			: QObject::tr("Create %n terminal(s) in terminal group %1", "", count_)
				  .arg(group_name));
}
