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
#ifndef REMOVETERMINALCOMMAND_H
#define REMOVETERMINALCOMMAND_H

#include <QPointer>
#include <QSharedPointer>
#include <QUndoCommand>

class PhysicalTerminal;
class TerminalStrip;

/**
	@brief The RemoveTerminalCommand class
	Delete a physical terminal completely: every symbol of it on every
	folio goes, and the terminal leaves its group. One undo restores
	both, the symbols and the place of the terminal in the group.
*/
class RemoveTerminalCommand : public QUndoCommand
{
	public:
		RemoveTerminalCommand(TerminalStrip *strip,
							  const QSharedPointer<PhysicalTerminal> &block,
							  QUndoCommand *parent = nullptr);

	private:
		QPointer<TerminalStrip> m_strip;
		QSharedPointer<PhysicalTerminal> m_block;
};

#endif // REMOVETERMINALCOMMAND_H
