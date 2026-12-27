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
#ifndef TERMINALNAVIGATORSETTINGSWIDGET_H
#define TERMINALNAVIGATORSETTINGSWIDGET_H

#include <QPointer>
#include <QWidget>

class QComboBox;
class QETProject;
class QPushButton;

/**
	@brief The TerminalNavigatorSettingsWidget class
	Settings pages for the terminal navigator, to grow page by page. It
	currently holds the choice of the terminal element the navigator uses
	when placing terminals.
*/
class TerminalNavigatorSettingsWidget : public QWidget
{
	Q_OBJECT

	public:
		explicit TerminalNavigatorSettingsWidget(QWidget *parent = nullptr);

		void setProject(QETProject *project);

	private slots:
		void terminalElementActivated(int index);
		void chooseTerminalElement();

	private:
		void reloadTerminalElements();

		QPointer<QETProject> m_project;
		QComboBox *m_terminal_element_cb = nullptr;
		QPushButton *m_choose_button = nullptr;
};

#endif // TERMINALNAVIGATORSETTINGSWIDGET_H
