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
#include "PlcDistributeDialog.h"

#include "../PlcModel.h"
#include "../PlcSettings.h"
#include "diagram.h"
#include "qetproject.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QListWidget>
#include <QMessageBox>
#include <QSpinBox>
#include <QVBoxLayout>

PlcDistributeDialog::PlcDistributeDialog(QETProject *project,
										 const QUuid &module_uuid,
										 const QList<QUuid> &preselected_channels,
										 QWidget *parent) :
	QDialog(parent),
	m_project(project),
	m_module_uuid(module_uuid)
{
	setObjectName(QStringLiteral("plc_distribute_dialog"));
	setWindowTitle(tr("Distribute channels"));

	PlcDisplayTemplateLibrary library;
	library.reload();
	const QList<PlcDisplayTemplate> all_templates = library.allTemplates();
	for (const PlcDisplayTemplate &item : all_templates)
		if (item.kind == QLatin1String("channel_exploded"))
			m_templates << item;
	if (m_project)
		m_folios = m_project->folios();

	auto *layout = new QVBoxLayout(this);
	auto *intro = new QLabel(
				tr("Choose channels, folio and grid for the channel symbols."),
				this);
	intro->setWordWrap(true);
	layout->addWidget(intro);

	auto *form = new QFormLayout();
	m_channels = new QListWidget(this);
	m_channels->setObjectName(QStringLiteral("plc_distribute_channels"));
	m_channels->setMaximumHeight(160);
	const PlcModule *module = m_project
			? m_project->plcManager().module(module_uuid) : nullptr;
	if (module) {
		for (const PlcChannel &channel : module->channels) {
			QString label = tr("Channel %1").arg(channel.number);
			if (!channel.address.isEmpty())
				label += QStringLiteral(" – ") + channel.address;
			if (!channel.tag.isEmpty())
				label += QStringLiteral(" – ") + channel.tag;
			auto *item = new QListWidgetItem(label, m_channels);
			item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
			item->setData(Qt::UserRole, channel.uuid.toString());
			const bool checked = preselected_channels.isEmpty()
					|| preselected_channels.contains(channel.uuid);
			item->setCheckState(checked ? Qt::Checked : Qt::Unchecked);
		}
	}
	form->addRow(tr("Channels:"), m_channels);

	m_template_combo = new QComboBox(this);
	m_template_combo->setObjectName(QStringLiteral("plc_distribute_template"));
	for (const PlcDisplayTemplate &item : m_templates)
		m_template_combo->addItem(tr("%1 (%2)").arg(item.name, item.kind));
	{
		const QString preferred = PlcSettings::defaultTemplateId(
					m_project, QStringLiteral("channel_exploded"));
		for (int i = 0 ; i < m_templates.size() ; ++i)
			if (!preferred.isEmpty()
					&& m_templates.at(i).uuid.toString() == preferred) {
				m_template_combo->setCurrentIndex(i);
				break;
			}
	}
	form->addRow(tr("Template:"), m_template_combo);

	m_folio_combo = new QComboBox(this);
	m_folio_combo->setObjectName(QStringLiteral("plc_distribute_folio"));
	for (int i = 0 ; i < m_folios.size() ; ++i) {
		Diagram *folio = m_folios.at(i);
		const QString title = folio->title().trimmed();
		m_folio_combo->addItem(title.isEmpty()
				? tr("Folio %1").arg(i + 1)
				: tr("Folio %1 – %2").arg(i + 1).arg(title));
	}
	form->addRow(tr("Folio:"), m_folio_combo);

	m_x_spin = new QDoubleSpinBox(this);
	m_x_spin->setObjectName(QStringLiteral("plc_distribute_x"));
	m_x_spin->setRange(-100000.0, 100000.0);
	m_x_spin->setDecimals(1);
	m_x_spin->setSingleStep(10.0);
	m_x_spin->setValue(100.0);
	form->addRow(tr("Start X:"), m_x_spin);

	m_y_spin = new QDoubleSpinBox(this);
	m_y_spin->setObjectName(QStringLiteral("plc_distribute_y"));
	m_y_spin->setRange(-100000.0, 100000.0);
	m_y_spin->setDecimals(1);
	m_y_spin->setSingleStep(10.0);
	m_y_spin->setValue(100.0);
	form->addRow(tr("Start Y:"), m_y_spin);

	m_columns_spin = new QSpinBox(this);
	m_columns_spin->setObjectName(QStringLiteral("plc_distribute_columns"));
	m_columns_spin->setRange(1, 20);
	m_columns_spin->setValue(4);
	form->addRow(tr("Columns:"), m_columns_spin);

	m_dx_spin = new QDoubleSpinBox(this);
	m_dx_spin->setObjectName(QStringLiteral("plc_distribute_dx"));
	m_dx_spin->setRange(10.0, 10000.0);
	m_dx_spin->setDecimals(1);
	m_dx_spin->setSingleStep(10.0);
	m_dx_spin->setValue(220.0);
	form->addRow(tr("Horizontal spacing:"), m_dx_spin);

	m_dy_spin = new QDoubleSpinBox(this);
	m_dy_spin->setObjectName(QStringLiteral("plc_distribute_dy"));
	m_dy_spin->setRange(10.0, 10000.0);
	m_dy_spin->setDecimals(1);
	m_dy_spin->setSingleStep(10.0);
	m_dy_spin->setValue(110.0);
	form->addRow(tr("Vertical spacing:"), m_dy_spin);
	layout->addLayout(form);

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons, &QDialogButtonBox::accepted,
			this, &PlcDistributeDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected,
			this, &PlcDistributeDialog::reject);
	layout->addWidget(buttons);
}

QList<QUuid> PlcDistributeDialog::selectedChannelUuids() const
{
	QList<QUuid> uuids;
	if (!m_channels)
		return uuids;
	for (int i = 0 ; i < m_channels->count() ; ++i) {
		const QListWidgetItem *item = m_channels->item(i);
		if (item && item->checkState() == Qt::Checked)
			uuids << QUuid(item->data(Qt::UserRole).toString());
	}
	return uuids;
}

PlcDisplayTemplate PlcDistributeDialog::displayTemplate() const
{
	const int index = m_template_combo ? m_template_combo->currentIndex() : -1;
	return index >= 0 && index < m_templates.size()
			? m_templates.at(index) : PlcDisplayTemplate();
}

Diagram *PlcDistributeDialog::folio() const
{
	const int index = m_folio_combo ? m_folio_combo->currentIndex() : -1;
	return index >= 0 && index < m_folios.size() ? m_folios.at(index) : nullptr;
}

QPointF PlcDistributeDialog::startPosition() const
{
	return QPointF(m_x_spin ? m_x_spin->value() : 0.0,
				   m_y_spin ? m_y_spin->value() : 0.0);
}

int PlcDistributeDialog::columns() const
{
	return m_columns_spin ? m_columns_spin->value() : 1;
}

QPointF PlcDistributeDialog::spacing() const
{
	return QPointF(m_dx_spin ? m_dx_spin->value() : 0.0,
				   m_dy_spin ? m_dy_spin->value() : 0.0);
}

bool PlcDistributeDialog::validate(QString *error) const
{
	if (selectedChannelUuids().isEmpty()) {
		if (error)
			*error = tr("Select at least one channel.");
		return false;
	}
	if (displayTemplate().isNull()) {
		if (error)
			*error = tr("No channel display template is available.");
		return false;
	}
	if (!folio()) {
		if (error)
			*error = tr("Select a target folio.");
		return false;
	}
	if (spacing().x() <= 0.0 || spacing().y() <= 0.0) {
		if (error)
			*error = tr("The spacing must be greater than zero.");
		return false;
	}
	return true;
}

void PlcDistributeDialog::accept()
{
	QString error;
	if (!validate(&error)) {
		QMessageBox::warning(this, windowTitle(), error);
		return;
	}
	QDialog::accept();
}
