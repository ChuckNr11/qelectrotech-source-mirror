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
#ifndef PLACETERMINALCOMMAND_H
#define PLACETERMINALCOMMAND_H

#include <QPointer>
#include <QSharedPointer>
#include <QUndoCommand>

class RealTerminal;
class TerminalStrip;

/**
	@brief The PlaceTerminalCommand class
	Bind a drawn terminal symbol to a reserve terminal of a strip: the
	drawn RealTerminal takes the place of the reserve one in its physical
	terminal, keeping its stage and its bridges. Undo puts the reserve
	terminal back.
*/
class PlaceTerminalCommand : public QUndoCommand
{
	public:
		PlaceTerminalCommand(TerminalStrip *strip,
							 const QSharedPointer<RealTerminal> &spare,
							 const QSharedPointer<RealTerminal> &drawn,
							 QUndoCommand *parent = nullptr);

		void undo() override;
		void redo() override;

	private:
		QPointer<TerminalStrip> m_strip;
		QSharedPointer<RealTerminal> m_spare;
		QSharedPointer<RealTerminal> m_drawn;
};

#endif // PLACETERMINALCOMMAND_H
