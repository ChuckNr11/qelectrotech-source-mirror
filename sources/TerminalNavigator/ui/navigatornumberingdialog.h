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
#ifndef NAVIGATORNUMBERINGDIALOG_H
#define NAVIGATORNUMBERINGDIALOG_H

#include <QDialog>
#include <QPointer>
#include <QSharedPointer>
#include <QVector>

#include <TerminalNavigator/terminalnumbering.h>

class QCheckBox;
class QComboBox;
class QETProject;
class QLineEdit;
class QPushButton;
class QSpinBox;
class QTreeWidget;
class RealTerminal;
class TerminalStrip;

/**
	@brief The NavigatorNumberingDialog class
	Define and apply a numbering rule (scope, order, prefix, start, step,
	digits, letter suffixes) to terminals of the project, reserve ones
	included. The rule is not stored in the project; the last values
	are remembered in the application settings.
*/
class NavigatorNumberingDialog : public QDialog
{
	Q_OBJECT

	public:
		NavigatorNumberingDialog(QETProject *project,
								 const QVector<QSharedPointer<RealTerminal>> &selected,
								 TerminalStrip *strip = nullptr,
								 QWidget *parent = nullptr);

	private slots:
		void updatePreview();
		void accept() override;

	private:
		QVector<QSharedPointer<RealTerminal>> scopeTargets() const;
		TerminalNumbering::Options options() const;
		QVector<TerminalNumbering::Entry> preview() const;
		QVector<TerminalNumbering::LabelConflict> labelConflicts() const;

	private:
		QPointer<QETProject> m_project;
		QVector<QSharedPointer<RealTerminal>> m_selected;
		QPointer<TerminalStrip> m_strip;
		QComboBox *m_scope_cb = nullptr;
		QComboBox *m_order_cb = nullptr;
		QLineEdit *m_prefix_edit = nullptr;
		QSpinBox *m_start_sb = nullptr;
		QSpinBox *m_step_sb = nullptr;
		QSpinBox *m_digits_sb = nullptr;
		QCheckBox *m_letters_cb = nullptr;
		QTreeWidget *m_preview_tree = nullptr;
		QPushButton *m_ok_button = nullptr;
};

#endif // NAVIGATORNUMBERINGDIALOG_H
