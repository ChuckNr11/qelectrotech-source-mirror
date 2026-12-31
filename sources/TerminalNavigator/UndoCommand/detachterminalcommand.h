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
#ifndef DETACHTERMINALCOMMAND_H
#define DETACHTERMINALCOMMAND_H

#include <QPointer>
#include <QSharedPointer>
#include <QUndoCommand>
#include <QVector>

#include <TerminalStrip/physicalterminal.h>

class RealTerminal;
class TerminalStrip;

/**
	@brief The DetachTerminalCommand class
	Delete the drawings of a physical terminal from their folios while
	the terminal stays in its strip as reserve terminal(s), keeping its
	place, levels, stage and bridges. One undo puts symbols and the drawn
	terminals back.
*/
class DetachTerminalCommand : public QUndoCommand
{
	public:
		DetachTerminalCommand(TerminalStrip *strip,
							  const QSharedPointer<PhysicalTerminal> &block,
							  QUndoCommand *parent = nullptr);

		void undo() override;
		void redo() override;

	private:
		struct Level
		{
			QSharedPointer<RealTerminal> drawn;
			QSharedPointer<RealTerminal> spare;
		};

		QPointer<TerminalStrip> m_strip;
		QSharedPointer<PhysicalTerminal> m_block;
		QVector<Level> m_levels;
		QVector<PhysicalTerminal::JoinedDrawing> m_joined;
};

/**
	@brief The DetachDrawingCommand class
	Delete the symbol of one drawn level (one with no further drawing
	joined to it) from its folio; that level alone becomes a reserve
	terminal in the same physical terminal, keeping its place, stage and
	bridges. Other levels and further drawings stay as they are. A used
	for "Delete from drawing only" on a selection of symbols.
*/
class DetachDrawingCommand : public QUndoCommand
{
	public:
		DetachDrawingCommand(TerminalStrip *strip,
							 const QSharedPointer<RealTerminal> &drawn,
							 QUndoCommand *parent = nullptr);

		void undo() override;
		void redo() override;

	private:
		QPointer<TerminalStrip> m_strip;
		QSharedPointer<RealTerminal> m_drawn;
		QSharedPointer<RealTerminal> m_spare;
};

#endif // DETACHTERMINALCOMMAND_H