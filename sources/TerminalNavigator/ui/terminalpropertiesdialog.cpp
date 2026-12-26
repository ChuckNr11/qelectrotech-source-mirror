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
#include "terminalpropertiesdialog.h"
#include "terminalnavigatorpropertieswidget.h"

#include <QDialogButtonBox>
#include <QVBoxLayout>

TerminalPropertiesDialog::TerminalPropertiesDialog(const ElementData &data,
												   bool label_editable,
												   QWidget *parent) :
	QDialog(parent),
	m_label_editable(label_editable)
{
	setWindowTitle(tr("Terminal properties"));
	m_widget = new TerminalNavigatorPropertiesWidget(this);
	m_widget->setLabelEditable(label_editable);
	m_widget->setData(data);

	auto *buttons_ = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
										  this);
	connect(buttons_, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *layout_ = new QVBoxLayout(this);
	layout_->addWidget(m_widget);
	layout_->addWidget(buttons_);
}

ElementData TerminalPropertiesDialog::applyTo(const ElementData &base) const
{
	return m_widget->apply(base, m_label_editable);
}
