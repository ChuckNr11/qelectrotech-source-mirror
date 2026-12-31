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
#include "removeterminalcommand.h"
#include <TerminalNavigator/terminalnavigator.h>
#include <TerminalStrip/UndoCommand/addterminaltostripcommand.h>
#include <TerminalStrip/physicalterminal.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>

RemoveTerminalCommand::RemoveTerminalCommand(TerminalStrip *strip,
											 const QSharedPointer<PhysicalTerminal> &block,
											 QUndoCommand *parent) :
	QUndoCommand(parent),
	m_strip(strip),
	m_block(block)
{
	const auto elements_ = TerminalNavigator::drawingsOf(block);
		//First the terminal leaves its group, then its symbols go
	if (strip && block) {
		new RemoveTerminalFromStripCommand(block, strip, this);
	}
	TerminalNavigator::deleteElementCommands(elements_, this);

	const auto count_ = block ? block->realTerminalCount() : 0;
	setText(count_ > 1
			? QObject::tr("Delete %n terminals", "", count_)
			: QObject::tr("Delete the terminal"));
}
