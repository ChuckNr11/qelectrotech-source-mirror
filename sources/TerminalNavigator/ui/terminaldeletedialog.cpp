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
#include "terminaldeletedialog.h"

#include <QAbstractButton>
#include <QMessageBox>
#include <QPushButton>

DeleteTerminalDialog::Choice DeleteTerminalDialog::ask(
		QWidget *parent, int terminal_count, bool can_delete_from_drawing)
{
	const QString text_ = (terminal_count > 1
		? QObject::tr("The selection contains %n terminals.", "", terminal_count)
		: QObject::tr("The selection contains one terminal."))
		+ QStringLiteral("\n\n")
		+ QObject::tr("Delete from drawing only removes the symbol from the sheet; "
					  "the terminal stays in its terminal group as a reserve terminal. "
					  "Delete terminal removes the terminal completely, with every "
					  "drawing on every folio.");

	QMessageBox box_(QMessageBox::Question, QObject::tr("Delete terminal"),
					 text_, QMessageBox::NoButton, parent);
	auto *drawing_button_ = box_.addButton(QObject::tr("Delete from drawing only"),
										   QMessageBox::AcceptRole);
	auto *complete_button_ = box_.addButton(QObject::tr("Delete terminal"),
											QMessageBox::DestructiveRole);
	auto *cancel_button_ = box_.addButton(QMessageBox::Cancel);
	drawing_button_->setEnabled(can_delete_from_drawing);
	if (!can_delete_from_drawing) {
		drawing_button_->setToolTip(
			QObject::tr("Only terminals belonging to a terminal group can stay "
						"in their group as reserve terminals."));
	}
	box_.setDefaultButton(cancel_button_);
	box_.setEscapeButton(cancel_button_);
	box_.exec();

	const auto *clicked_ = box_.clickedButton();
	if (clicked_ == drawing_button_) {
		return Choice::DrawingOnly;
	}
	if (clicked_ == complete_button_) {
		return Choice::Complete;
	}
	return Choice::Cancel;
}
