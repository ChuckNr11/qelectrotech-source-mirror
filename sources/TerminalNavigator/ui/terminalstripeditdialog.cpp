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
#include "terminalstripeditdialog.h"

#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QVBoxLayout>

TerminalStripEditDialog::TerminalStripEditDialog(
		const TerminalStripData &data, QWidget *parent) :
	QDialog(parent)
{
	setWindowTitle(tr("Edit terminal group"));
	setMinimumWidth(420);

	m_name_edit = new QLineEdit(data.name(), this);
	m_name_edit->setObjectName(QStringLiteral("strip_name"));
	m_installation_edit = new QLineEdit(data.installation(), this);
	m_installation_edit->setObjectName(QStringLiteral("strip_installation"));
	m_location_edit = new QLineEdit(data.location(), this);
	m_location_edit->setObjectName(QStringLiteral("strip_location"));
	m_comment_edit = new QLineEdit(data.comment(), this);
	m_comment_edit->setObjectName(QStringLiteral("strip_comment"));
	m_description_edit = new QPlainTextEdit(data.description(), this);
	m_description_edit->setObjectName(QStringLiteral("strip_description"));
	m_description_edit->setMaximumHeight(100);

	auto *form_ = new QFormLayout();
	form_->addRow(tr("Name :"), m_name_edit);
	form_->addRow(tr("Installation :"), m_installation_edit);
	form_->addRow(tr("Location :"), m_location_edit);
	form_->addRow(tr("Comment :"), m_comment_edit);
	form_->addRow(tr("Description :"), m_description_edit);

	auto *buttons_ = new QDialogButtonBox(
		QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons_, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *layout_ = new QVBoxLayout(this);
	layout_->addLayout(form_);
	layout_->addWidget(buttons_);
}

TerminalStripData TerminalStripEditDialog::applyTo(
		const TerminalStripData &base) const
{
	TerminalStripData data_ = base;
	data_.setName(m_name_edit->text().trimmed());
	data_.setInstallation(m_installation_edit->text().trimmed());
	data_.setLocation(m_location_edit->text().trimmed());
	data_.setComment(m_comment_edit->text().trimmed());
	data_.setDescription(m_description_edit->toPlainText().trimmed());
	return data_;
}
