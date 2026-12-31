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
#ifndef TERMINALICONS_H
#define TERMINALICONS_H

#include <QColor>
#include <QIcon>
#include <QSharedPointer>

class RealTerminal;

/**
	@brief The TerminalIcons namespace
	Icons painted at run time instead of taken from a theme: the terminal
	symbols carry the colour of the terminal, reserve terminals get a
	hollow variant of the same size, and the buttons of the navigator have
	clear icons whether or not a theme provides them.
*/
namespace TerminalIcons
{
		///Terminal symbol of @p real: filled when drawn, hollow when reserve
	QIcon terminal(const QSharedPointer<RealTerminal> &real);
		///The same from a colour and stripe colour (two-tone terminals)
	QIcon terminal(const QColor &main, const QColor &stripe, bool reserve);
	QIcon newTerminal();
	QIcon numbering();
	QIcon expand();
	QIcon collapse();
	QIcon settings();
}

#endif // TERMINALICONS_H
