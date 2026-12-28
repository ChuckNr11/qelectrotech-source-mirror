// SPDX-License-Identifier: GPL-2.0-or-later
/*
	Copyright 2006-2026 The QElectroTech Team
	This file is part of QElectroTech.

	QElectroTech is free software: you can redistribute it and/or modify
	it under the terms of the GNU General Public License as published by
	the Free Software Foundation, either version 3 of the License, or
	(at your option) any later version.

	QElectroTech is distributed in the hope that it will be useful,
	but WITHOUT ANY WARRANTY; without even the implied warranty of
	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
	GNU General Public License for more details.

	You should have received a copy of the GNU General Public License
	along with QElectroTech.  If not, see <http://www.gnu.org/licenses/>.
*/
#include "PlcMarshallingDialog.h"

#include "../PlcChecks.h"
#include "../PlcReports.h"
#include "qetproject.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

PlcMarshallingDialog::PlcMarshallingDialog(QETProject *project,
										   const QUuid &channel_uuid,
										   const QUuid &picked_element_uuid,
										   QWidget *parent) :
	QDialog(parent),
	m_project(project),
	m_channel_uuid(channel_uuid),
	m_picked_element_uuid(picked_element_uuid)
{
	setObjectName(QStringLiteral("plc_marshalling_dialog"));
	setWindowTitle(tr("PLC marshalling"));
	resize(760, 520);

	auto *layout = new QVBoxLayout(this);
	m_channel_label = new QLabel(this);
	m_channel_label->setObjectName(QStringLiteral("plc_marshalling_channel"));
	m_channel_label->setText(PlcMarshalling::channelLabel(m_project, m_channel_uuid));
	layout->addWidget(m_channel_label);

	m_refs_table = new QTableWidget(this);
	m_refs_table->setObjectName(QStringLiteral("plc_marshalling_refs"));
	m_refs_table->setColumnCount(5);
	m_refs_table->setHorizontalHeaderLabels({
		tr("Terminal strip"), tr("Terminal"), tr("Position"),
		tr("Role"), tr("Comment")});
	m_refs_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_refs_table->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_refs_table->setSelectionMode(QAbstractItemView::SingleSelection);
	m_refs_table->verticalHeader()->setVisible(false);
	m_refs_table->horizontalHeader()->setStretchLastSection(true);
	layout->addWidget(m_refs_table, 1);

	auto *form = new QFormLayout();
	m_terminal_combo = new QComboBox(this);
	m_terminal_combo->setObjectName(QStringLiteral("plc_marshalling_terminal"));
	form->addRow(tr("Terminal:"), m_terminal_combo);
	m_role_edit = new QLineEdit(this);
	m_role_edit->setObjectName(QStringLiteral("plc_marshalling_role"));
	m_role_edit->setPlaceholderText(QStringLiteral("marshalling"));
	form->addRow(tr("Role:"), m_role_edit);
	m_comment_edit = new QLineEdit(this);
	m_comment_edit->setObjectName(QStringLiteral("plc_marshalling_comment"));
	form->addRow(tr("Comment:"), m_comment_edit);
	layout->addLayout(form);

	m_status = new QLabel(this);
	m_status->setObjectName(QStringLiteral("plc_marshalling_status"));
	m_status->setWordWrap(true);
	layout->addWidget(m_status);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	m_assign_button = new QPushButton(tr("Assign"), this);
	m_assign_button->setObjectName(QStringLiteral("plc_marshalling_assign"));
	buttons->addButton(m_assign_button, QDialogButtonBox::ActionRole);
	m_remove_button = new QPushButton(tr("Remove selected"), this);
	m_remove_button->setObjectName(QStringLiteral("plc_marshalling_remove"));
	buttons->addButton(m_remove_button, QDialogButtonBox::ActionRole);
	layout->addWidget(buttons);

	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(m_assign_button, &QPushButton::clicked, this, [this]() { assign(); });
	connect(m_remove_button, &QPushButton::clicked,
			this, [this]() { removeSelectedRef(); });
	connect(m_refs_table, &QTableWidget::itemSelectionChanged,
			this, &PlcMarshallingDialog::onRefSelectionChanged);

	if (m_project) {
		m_terminals = PlcMarshalling::availableTerminals(m_project);
		fillTerminalCombo(!m_picked_element_uuid.isNull());
	}
	refresh();
}

int PlcMarshallingDialog::terminalCount() const
{
	return m_terminal_combo ? m_terminal_combo->count() : 0;
}

int PlcMarshallingDialog::selectedTerminalIndex() const
{
	return m_terminal_combo ? m_terminal_combo->currentIndex() : -1;
}

QString PlcMarshallingDialog::statusText() const
{
	return m_status ? m_status->text() : QString();
}

void PlcMarshallingDialog::fillTerminalCombo(bool prefer_picked)
{
	if (!m_terminal_combo)
		return;
	const QSignalBlocker blocker(m_terminal_combo);
	m_terminal_combo->clear();
	for (const PlcExternalTerminal &terminal : m_terminals)
		m_terminal_combo->addItem(terminal.displayText());
	int selected = -1;
	if (!m_picked_element_uuid.isNull()) {
		for (int i = 0 ; i < m_terminals.size() ; ++i) {
			if (m_terminals.at(i).element_uuid == m_picked_element_uuid) {
				selected = i;
				break;
			}
		}
		if (selected < 0) {
			PlcExternalTerminal picked;
			picked.element_uuid = m_picked_element_uuid;
			picked.terminal_uuid = m_picked_element_uuid;
			picked.label = QStringLiteral("%1 (%2)").arg(
						tr("Selected symbol"),
						m_picked_element_uuid.toString(QUuid::WithoutBraces));
			picked.xref = QStringLiteral("picked");
			m_terminals << picked;
			m_terminal_combo->addItem(picked.displayText());
			selected = m_terminal_combo->count() - 1;
		}
	}
	if (prefer_picked && selected >= 0)
		m_terminal_combo->setCurrentIndex(selected);
	else if (m_terminal_combo->count() > 0)
		m_terminal_combo->setCurrentIndex(0);
}

void PlcMarshallingDialog::setExternalTerminal(int index)
{
	if (!m_terminal_combo || index < 0 || index >= m_terminal_combo->count())
		return;
	m_terminal_combo->setCurrentIndex(index);
}

void PlcMarshallingDialog::setRole(const QString &role)
{
	if (m_role_edit)
		m_role_edit->setText(role);
}

void PlcMarshallingDialog::setComment(const QString &comment)
{
	if (m_comment_edit)
		m_comment_edit->setText(comment);
}

void PlcMarshallingDialog::selectRefRow(int row)
{
	if (!m_refs_table || row < 0 || row >= m_refs_table->rowCount())
		return;
	m_refs_table->selectRow(row);
	onRefSelectionChanged();
}

void PlcMarshallingDialog::updateAssignButton()
{
	if (!m_assign_button)
		return;
	m_assign_button->setText(m_editing_ref_uuid.isNull() ? tr("Assign")
														 : tr("Update"));
	m_remove_button->setEnabled(!m_editing_ref_uuid.isNull());
}

QString PlcMarshallingDialog::terminalLabel(const PlcTerminalRef &ref) const
{
	for (const PlcExternalTerminal &terminal : m_terminals) {
		if (!ref.element_uuid.isNull()
				&& terminal.element_uuid == ref.element_uuid)
			return terminal.label;
		if (!ref.terminal_uuid.isNull()
				&& terminal.terminal_uuid == ref.terminal_uuid
				&& terminal.strip_uuid == ref.strip_uuid)
			return terminal.label;
	}
	return ref.comment;
}

void PlcMarshallingDialog::onRefSelectionChanged()
{
	if (!m_refs_table)
		return;
	const int row = m_refs_table->currentRow();
	if (row < 0 || row >= m_refs.size()) {
		m_editing_ref_uuid = QUuid();
		updateAssignButton();
		return;
	}
	const PlcTerminalRef &ref = m_refs.at(row);
	m_editing_ref_uuid = ref.uuid;
	if (m_role_edit)
		m_role_edit->setText(ref.role);
	if (m_comment_edit)
		m_comment_edit->setText(ref.comment);
	if (m_terminal_combo) {
		int match = -1;
		for (int i = 0 ; i < m_terminals.size() ; ++i) {
			const PlcExternalTerminal &terminal = m_terminals.at(i);
			if ((!ref.element_uuid.isNull()
				 && terminal.element_uuid == ref.element_uuid)
					|| (!ref.terminal_uuid.isNull()
						&& terminal.terminal_uuid == ref.terminal_uuid
						&& terminal.strip_uuid == ref.strip_uuid)) {
				match = i;
				break;
			}
		}
		if (match >= 0 && match < m_terminal_combo->count())
			m_terminal_combo->setCurrentIndex(match);
	}
	updateAssignButton();
}

void PlcMarshallingDialog::refresh()
{
	m_refs = PlcMarshalling::refsForChannel(m_project, m_channel_uuid);
	if (m_refs_table) {
		m_refs_table->setRowCount(0);
		m_refs_table->setRowCount(m_refs.size());
		for (int row = 0 ; row < m_refs.size() ; ++row) {
			const PlcTerminalRef &ref = m_refs.at(row);
			QString strip_name;
			QString label;
			QString xref;
			for (const PlcExternalTerminal &terminal : m_terminals) {
				if ((!ref.element_uuid.isNull()
					 && terminal.element_uuid == ref.element_uuid)
						|| (!ref.terminal_uuid.isNull()
							&& terminal.terminal_uuid == ref.terminal_uuid
							&& terminal.strip_uuid == ref.strip_uuid)) {
					strip_name = terminal.strip_name;
					label = terminal.label;
					xref = terminal.xref;
					break;
				}
			}
			const QStringList cells{
				strip_name,
				label.isEmpty() ? (ref.comment.isEmpty()
								   ? ref.terminal_uuid.toString(QUuid::WithoutBraces)
								   : ref.comment) : label,
				xref,
				ref.role,
				ref.comment};
			for (int column = 0 ; column < cells.size() ; ++column) {
				auto *item = new QTableWidgetItem(cells.at(column));
				m_refs_table->setItem(row, column, item);
			}
		}
		m_refs_table->resizeColumnsToContents();
	}
	if (m_editing_ref_uuid.isNull())
		updateAssignButton();
}

bool PlcMarshallingDialog::assign()
{
	if (!m_project) {
		if (m_status)
			m_status->setText(tr("No project."));
		return false;
	}
	const int terminal_index = m_terminal_combo
			? m_terminal_combo->currentIndex() : -1;
	PlcTerminalRef ref;
	bool editing = false;
	if (!m_editing_ref_uuid.isNull()) {
		for (const PlcTerminalRef &existing : m_refs)
			if (existing.uuid == m_editing_ref_uuid) {
				ref = existing;
				editing = true;
				break;
			}
	}
	if (ref.uuid.isNull()) {
		ref.uuid = QUuid::createUuid();
		ref.channel_uuid = m_channel_uuid;
	}
	if (terminal_index >= 0 && terminal_index < m_terminals.size()) {
		const PlcExternalTerminal &terminal = m_terminals.at(terminal_index);
		ref.strip_uuid = terminal.strip_uuid;
		ref.terminal_uuid = terminal.terminal_uuid;
		ref.element_uuid = terminal.element_uuid;
	} else if (!editing) {
		if (m_status)
			m_status->setText(tr("Select a terminal first."));
		return false;
	}
	if (m_role_edit)
		ref.role = m_role_edit->text().trimmed();
	if (ref.role.isEmpty())
		ref.role = QStringLiteral("marshalling");
	if (m_comment_edit)
		ref.comment = m_comment_edit->text().trimmed();
	QString error;
	const bool ok = editing
			? PlcMarshalling::updateRef(m_project, ref, &error)
			: !PlcMarshalling::addRef(m_project, ref, &error).isNull();
	if (!ok) {
		if (m_status)
			m_status->setText(error.isEmpty() ? tr("Cannot assign the terminal.") : error);
		return false;
	}
	m_editing_ref_uuid = QUuid();
	if (m_refs_table)
		m_refs_table->clearSelection();
	if (m_comment_edit)
		m_comment_edit->clear();
	refresh();
	if (m_status)
		m_status->setText(tr("Terminal assignment saved."));
	return true;
}

bool PlcMarshallingDialog::removeSelectedRef()
{
	QUuid ref_uuid = m_editing_ref_uuid;
	if (m_refs_table && m_refs_table->currentRow() >= 0
			&& m_refs_table->currentRow() < m_refs.size())
		ref_uuid = m_refs.at(m_refs_table->currentRow()).uuid;
	if (ref_uuid.isNull()) {
		if (m_status)
			m_status->setText(tr("Select an assignment first."));
		return false;
	}
	QString error;
	if (!PlcMarshalling::removeRef(m_project, ref_uuid, &error)) {
		if (m_status)
			m_status->setText(error);
		return false;
	}
	m_editing_ref_uuid = QUuid();
	if (m_refs_table)
		m_refs_table->clearSelection();
	if (m_role_edit)
		m_role_edit->clear();
	if (m_comment_edit)
		m_comment_edit->clear();
	refresh();
	if (m_status)
		m_status->setText(tr("Terminal assignment removed."));
	return true;
}
