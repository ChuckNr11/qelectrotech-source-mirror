// SPDX-License-Identifier: GPL-2.0-or-later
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
#include "PlcTreeColumnsDialog.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QListWidget>
#include <QPushButton>
#include <QSignalBlocker>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>

namespace {

QWidget *listWithOrderButtons(QListWidget *list, QWidget *parent)
{
	auto *box = new QWidget(parent);
	auto *layout = new QVBoxLayout(box);
	layout->setContentsMargins(0, 0, 0, 0);
	layout->setSpacing(2);
	layout->addWidget(list, 1);
	auto *buttons = new QHBoxLayout();
	auto *up = new QToolButton(box);
	up->setText(QCoreApplication::translate("PlcTreeColumnsDialog", "Up"));
	auto *down = new QToolButton(box);
	down->setText(QCoreApplication::translate("PlcTreeColumnsDialog", "Down"));
	buttons->addWidget(up);
	buttons->addWidget(down);
	buttons->addStretch(1);
	layout->addLayout(buttons);
	const auto move = [list](int delta) {
		const int row = list->currentRow();
		const int target = row + delta;
		if (row < 0 || target < 0 || target >= list->count())
			return;
		QListWidgetItem *item = list->takeItem(row);
		list->insertItem(target, item);
		list->setCurrentRow(target);
	};
	QObject::connect(up, &QToolButton::clicked, list, [move]() {move(-1);});
	QObject::connect(down, &QToolButton::clicked, list, [move]() {move(1);});
	return box;
}

} // namespace

PlcTreeColumnsDialog::PlcTreeColumnsDialog(const PlcTreeColumnConfig &config,
										   QWidget *parent) :
	QDialog(parent),
	m_config(config)
{
	setModal(true);
	setWindowTitle(tr("PLC Navigator Columns"));
	setMinimumWidth(560);

	auto *layout = new QVBoxLayout(this);
	auto *form = new QFormLayout();
	m_node_combo = new QComboBox(this);
	m_node_combo->setObjectName(QStringLiteral("plc_columns_node_kind"));
	m_node_combo->addItem(tr("Station"), int(PlcTreeNodeKind::Station));
	m_node_combo->addItem(tr("Device"), int(PlcTreeNodeKind::Device));
	m_node_combo->addItem(tr("Module"), int(PlcTreeNodeKind::Module));
	m_node_combo->addItem(tr("Channel"), int(PlcTreeNodeKind::Channel));
	form->addRow(tr("Node kind"), m_node_combo);
	layout->addLayout(form);

	auto *columns = new QHBoxLayout();
	auto *structure_group = new QGroupBox(tr("PLC structure"), this);
	auto *structure_layout = new QVBoxLayout(structure_group);
	m_structure = new QListWidget(structure_group);
	m_structure->setObjectName(QStringLiteral("plc_columns_structure"));
	structure_layout->addWidget(listWithOrderButtons(m_structure, structure_group));
	columns->addWidget(structure_group, 1);

	auto *details_group = new QGroupBox(tr("Details"), this);
	auto *details_layout = new QVBoxLayout(details_group);
	m_details = new QListWidget(details_group);
	m_details->setObjectName(QStringLiteral("plc_columns_details"));
	details_layout->addWidget(listWithOrderButtons(m_details, details_group));
	columns->addWidget(details_group, 1);
	layout->addLayout(columns, 1);

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	auto *reset = new QPushButton(tr("Reset defaults"), this);
	buttons->addButton(reset, QDialogButtonBox::ResetRole);
	connect(reset, &QPushButton::clicked,
			this, &PlcTreeColumnsDialog::resetDefaults);
	connect(buttons, &QDialogButtonBox::accepted, this, [this]() {
		commitCurrent();
		accept();
	});
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	layout->addWidget(buttons);

	connect(m_node_combo, qOverload<int>(&QComboBox::currentIndexChanged),
			this, &PlcTreeColumnsDialog::nodeChanged);
	loadNode(PlcTreeNodeKind::Station);
}

void PlcTreeColumnsDialog::nodeChanged(int index)
{
	if (index < 0 || !m_node_combo) return;
	commitCurrent();
	m_current = static_cast<PlcTreeNodeKind>(m_node_combo->itemData(index).toInt());
	loadNode(m_current);
}

void PlcTreeColumnsDialog::resetDefaults()
{
	m_config = PlcTreeColumnConfig::defaults();
	loadNode(m_current);
}

void PlcTreeColumnsDialog::commitCurrent()
{
	if (!m_structure || !m_details) return;
	m_config.fieldsRef(m_current, false) = selectedFields(m_structure);
	m_config.fieldsRef(m_current, true) = selectedFields(m_details);
}

void PlcTreeColumnsDialog::loadNode(PlcTreeNodeKind kind)
{
	if (m_node_combo) {
		const QSignalBlocker blocker(m_node_combo);
		const int index = m_node_combo->findData(int(kind));
		if (index >= 0) m_node_combo->setCurrentIndex(index);
	}
	fillList(m_structure, m_config.fields(kind, false), kind);
	fillList(m_details, m_config.fields(kind, true), kind);
}

void PlcTreeColumnsDialog::fillList(QListWidget *list,
									const QList<PlcTreeField> &selected,
									PlcTreeNodeKind kind)
{
	list->clear();
	const QList<PlcTreeField> available =
			PlcTreeColumnConfig::availableFields(kind);
	for (const PlcTreeField field : selected) {
		if (!available.contains(field)) continue;
		auto *item = new QListWidgetItem(
					PlcTreeColumnConfig::fieldLabel(field), list);
		item->setData(Qt::UserRole, int(field));
		item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
		item->setCheckState(Qt::Checked);
	}
	for (const PlcTreeField field : available) {
		if (selected.contains(field)) continue;
		auto *item = new QListWidgetItem(
					PlcTreeColumnConfig::fieldLabel(field), list);
		item->setData(Qt::UserRole, int(field));
		item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
		item->setCheckState(Qt::Unchecked);
	}
}

QList<PlcTreeField> PlcTreeColumnsDialog::selectedFields(
		const QListWidget *list) const
{
	QList<PlcTreeField> fields;
	for (int i = 0 ; i < list->count() ; ++i) {
		const QListWidgetItem *item = list->item(i);
		if (item->checkState() != Qt::Checked) continue;
		fields.append(static_cast<PlcTreeField>(item->data(Qt::UserRole).toInt()));
	}
	return fields;
}
