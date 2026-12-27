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
#ifndef NEWTERMINALDIALOG_H
#define NEWTERMINALDIALOG_H

#include <QDialog>
#include <QPointer>
#include <QSharedPointer>
#include <QVector>

class QCheckBox;
class QComboBox;
class QETProject;
class QLabel;
class QLineEdit;
class QPushButton;
class QSpinBox;
class RealTerminal;
class TerminalNavigatorPropertiesWidget;
class TerminalStrip;

/**
	@brief The NewTerminalDialog class
	Create one or more reserve terminals in an existing or new terminal
	group of an installation and a location. Numbering and properties are
	chosen here; the caller pushes the CreateTerminalCommand.
*/
class NewTerminalDialog : public QDialog
{
	Q_OBJECT

	public:
		explicit NewTerminalDialog(QETProject *project,
								   QWidget *parent = nullptr,
								   const QString &installation = QString(),
								   const QString &location = QString(),
								   TerminalStrip *strip = nullptr);

		QString installation() const { return m_installation; }
		QString location() const { return m_location; }
		QString groupName() const { return m_group_name; }
		TerminalStrip *existingStrip() const { return m_existing_strip; }
		QVector<QSharedPointer<RealTerminal>> terminals() const { return m_terminals; }

	public slots:
		void accept() override;

	private slots:
		void updatePreview();
		void updateFirstNumber();
		void groupActivated(int index);
		void terminalElementActivated(int index);
		void chooseTerminalElement();

	private:
		void reloadTerminalElements();

		QPointer<QETProject> m_project;
		QPointer<TerminalStrip> m_existing_strip;
		QComboBox *m_terminal_element_cb = nullptr;
		QPushButton *m_terminal_element_button = nullptr;
		QComboBox *m_installation_cb = nullptr;
		QComboBox *m_location_cb = nullptr;
		QComboBox *m_group_cb = nullptr;
		QSpinBox *m_count_sb = nullptr;
		QCheckBox *m_number_cb = nullptr;
		QLineEdit *m_prefix_edit = nullptr;
		QSpinBox *m_start_sb = nullptr;
		QSpinBox *m_step_sb = nullptr;
		QSpinBox *m_digits_sb = nullptr;
		QLabel *m_preview_label = nullptr;
		TerminalNavigatorPropertiesWidget *m_properties = nullptr;

		QString m_installation;
		QString m_location;
		QString m_group_name;
		QVector<QSharedPointer<RealTerminal>> m_terminals;
};

#endif // NEWTERMINALDIALOG_H
