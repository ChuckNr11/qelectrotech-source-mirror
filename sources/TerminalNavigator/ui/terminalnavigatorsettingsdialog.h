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
#ifndef TERMINALNAVIGATORSETTINGSDIALOG_H
#define TERMINALNAVIGATORSETTINGSDIALOG_H

#include <QDialog>

class QETProject;
class TerminalNavigatorSettingsWidget;

/**
	@brief The TerminalNavigatorSettingsDialog class
	Opens the terminal navigator's settings widget in a dialog.
*/
class TerminalNavigatorSettingsDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit TerminalNavigatorSettingsDialog(QETProject *project,
												 QWidget *parent = nullptr);

		TerminalNavigatorSettingsWidget *settingsWidget() const { return m_widget; }

	private:
		TerminalNavigatorSettingsWidget *m_widget = nullptr;
};

#endif // TERMINALNAVIGATORSETTINGSDIALOG_H
