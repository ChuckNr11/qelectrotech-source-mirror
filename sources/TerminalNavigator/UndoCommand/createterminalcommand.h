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
#ifndef CREATETERMINALCOMMAND_H
#define CREATETERMINALCOMMAND_H

#include <QPointer>
#include <QSharedPointer>
#include <QUndoCommand>
#include <QVector>

class QETProject;
class RealTerminal;
class TerminalStrip;

/**
	@brief The CreateTerminalCommand class
	Create reserve terminals in a terminal strip as one undoable step.
	When no existing strip is given, a new group is created first.
*/
class CreateTerminalCommand : public QUndoCommand
{
	public:
		CreateTerminalCommand(QETProject *project,
							  const QString &installation,
							  const QString &location,
							  const QString &group_name,
							  const QVector<QSharedPointer<RealTerminal>> &spares,
							  TerminalStrip *existing_strip = nullptr,
							  QUndoCommand *parent = nullptr);

		TerminalStrip *terminalStrip() const { return m_strip; }

	private:
		QPointer<QETProject> m_project;
		QPointer<TerminalStrip> m_strip;
};

#endif // CREATETERMINALCOMMAND_H
