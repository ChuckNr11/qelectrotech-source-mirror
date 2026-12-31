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
#ifndef TERMINALPROPERTIESDIALOG_H
#define TERMINALPROPERTIESDIALOG_H

#include <QDialog>
#include <properties/elementdata.h>

class TerminalNavigatorPropertiesWidget;

/**
	@brief The TerminalPropertiesDialog class
	Edit the properties of one or more terminals with the same widget the
	new terminal dialog uses.
*/
class TerminalPropertiesDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit TerminalPropertiesDialog(const ElementData &data,
										  bool label_editable,
										  QWidget *parent = nullptr);

		ElementData applyTo(const ElementData &base) const;

	private:
		TerminalNavigatorPropertiesWidget *m_widget = nullptr;
		bool m_label_editable = true;
};

#endif // TERMINALPROPERTIESDIALOG_H
