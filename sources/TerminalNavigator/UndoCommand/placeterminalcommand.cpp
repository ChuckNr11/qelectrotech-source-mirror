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
#include "placeterminalcommand.h"
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>

PlaceTerminalCommand::PlaceTerminalCommand(TerminalStrip *strip,
										   const QSharedPointer<RealTerminal> &spare,
										   const QSharedPointer<RealTerminal> &drawn,
										   QUndoCommand *parent) :
	QUndoCommand(parent),
	m_strip(strip),
	m_spare(spare),
	m_drawn(drawn)
{
	const auto label_ = spare ? spare->label() : QString();
	setText(label_.isEmpty()
			? QObject::tr("Place a terminal")
			: QObject::tr("Place terminal %1").arg(label_));
}

void PlaceTerminalCommand::undo()
{
	if (m_strip) {
		m_strip->replaceRealTerminal(m_drawn, m_spare);
	}
}

void PlaceTerminalCommand::redo()
{
	if (m_strip) {
		m_strip->replaceRealTerminal(m_spare, m_drawn);
	}
}
