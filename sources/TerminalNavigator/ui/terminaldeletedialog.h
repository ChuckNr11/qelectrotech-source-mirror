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
#ifndef TERMINALDELETEDIALOG_H
#define TERMINALDELETEDIALOG_H

#include <QString>

class QWidget;

/**
	@brief The DeleteTerminalDialog class
	Ask what deleting terminals on a sheet means: removing only their
	symbols (they stay in their group as reserve terminals), deleting the
	terminals completely, or cancelling.
*/
class DeleteTerminalDialog
{
	public:
		enum class Choice
		{
			Cancel,
			DrawingOnly,
			Complete
		};

		static Choice ask(QWidget *parent,
						  int terminal_count,
						  bool can_delete_from_drawing);
};

#endif // TERMINALDELETEDIALOG_H
