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
#ifndef TERMINALSTRIPEDITDIALOG_H
#define TERMINALSTRIPEDITDIALOG_H

#include <QDialog>
#include <TerminalStrip/terminalstripdata.h>

class QLineEdit;
class QPlainTextEdit;

/**
	@brief The TerminalStripEditDialog class
	Edit the identifying fields of a terminal strip from the terminal
	navigator: name, installation, location, comment and description.
*/
class TerminalStripEditDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit TerminalStripEditDialog(const TerminalStripData &data,
										 QWidget *parent = nullptr);

		TerminalStripData applyTo(const TerminalStripData &base) const;

	private:
		QLineEdit *m_name_edit = nullptr;
		QLineEdit *m_installation_edit = nullptr;
		QLineEdit *m_location_edit = nullptr;
		QLineEdit *m_comment_edit = nullptr;
		QPlainTextEdit *m_description_edit = nullptr;
};

#endif // TERMINALSTRIPEDITDIALOG_H
