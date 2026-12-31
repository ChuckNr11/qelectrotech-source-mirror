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
#include "PlcPlacementDialog.h"

#include "../PlcModel.h"
#include "../PlcSettings.h"
#include "diagram.h"
#include "qetproject.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QLabel>
#include <QMessageBox>
#include <QVBoxLayout>

PlcPlacementDialog::PlcPlacementDialog(QETProject *project,
									   const QUuid &model_uuid,
									   QWidget *parent) :
	QDialog(parent),
	m_project(project),
	m_model_uuid(model_uuid)
{
	setObjectName(QStringLiteral("plc_placement_dialog"));
	setWindowTitle(tr("Place PLC display"));

	QStringList compatible_kinds;
	if (m_project) {
		const PlcManager &manager = m_project->plcManager();
		if (manager.channel(model_uuid))
			compatible_kinds << QStringLiteral("channel_exploded");
		else if (manager.module(model_uuid))
			compatible_kinds << QStringLiteral("module_card")
							 << QStringLiteral("table");
		else if (manager.device(model_uuid))
			compatible_kinds << QStringLiteral("rack_overview")
							 << QStringLiteral("summary");
		else if (manager.station(model_uuid))
			compatible_kinds << QStringLiteral("summary");
	}

	PlcDisplayTemplateLibrary library;
	library.reload();
	const QList<PlcDisplayTemplate> all_templates = library.allTemplates();
	for (const PlcDisplayTemplate &item : all_templates)
		if (compatible_kinds.contains(item.kind))
			m_templates << item;

	if (m_project)
		m_folios = m_project->folios();

	auto *layout = new QVBoxLayout(this);
	auto *form = new QFormLayout();
	auto *intro = new QLabel(
				tr("Choose the display template, target folio and position."),
				this);
	intro->setWordWrap(true);
	layout->addWidget(intro);

	m_template_combo = new QComboBox(this);
	m_template_combo->setObjectName(QStringLiteral("plc_placement_template"));
	for (const PlcDisplayTemplate &item : m_templates)
		m_template_combo->addItem(tr("%1 (%2)").arg(item.name, item.kind));
	for (int i = 0 ; i < m_templates.size() ; ++i) {
		const QString preferred = PlcSettings::defaultTemplateId(
					m_project, m_templates.at(i).kind);
		if (!preferred.isEmpty()
				&& m_templates.at(i).uuid.toString() == preferred) {
			m_template_combo->setCurrentIndex(i);
			break;
		}
	}
	form->addRow(tr("Template:"), m_template_combo);

	m_folio_combo = new QComboBox(this);
	m_folio_combo->setObjectName(QStringLiteral("plc_placement_folio"));
	for (int i = 0 ; i < m_folios.size() ; ++i) {
		Diagram *folio = m_folios.at(i);
		const QString title = folio->title().trimmed();
		m_folio_combo->addItem(title.isEmpty()
				? tr("Folio %1").arg(i + 1)
				: tr("Folio %1 – %2").arg(i + 1).arg(title));
	}
	form->addRow(tr("Folio:"), m_folio_combo);

	m_x_spin = new QDoubleSpinBox(this);
	m_x_spin->setObjectName(QStringLiteral("plc_placement_x"));
	m_x_spin->setRange(-100000.0, 100000.0);
	m_x_spin->setDecimals(1);
	m_x_spin->setSingleStep(10.0);
	m_x_spin->setValue(100.0);
	form->addRow(tr("X:"), m_x_spin);

	m_y_spin = new QDoubleSpinBox(this);
	m_y_spin->setObjectName(QStringLiteral("plc_placement_y"));
	m_y_spin->setRange(-100000.0, 100000.0);
	m_y_spin->setDecimals(1);
	m_y_spin->setSingleStep(10.0);
	m_y_spin->setValue(100.0);
	form->addRow(tr("Y:"), m_y_spin);
	layout->addLayout(form);

	if (m_project) {
		for (const PlcPlacement &placement : m_project->plcManager().placements)
			if (placement.model_uuid == m_model_uuid
					&& !placement.folio_uuid.isNull()) {
				const int folio_index =
						m_folios.indexOf(m_project->diagramByUuid(
												placement.folio_uuid));
				if (folio_index >= 0)
					m_folio_combo->setCurrentIndex(folio_index);
				m_x_spin->setValue(placement.x.value_or(100.0));
				m_y_spin->setValue(placement.y.value_or(100.0));
				break;
			}
	}

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons, &QDialogButtonBox::accepted, this, &PlcPlacementDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &PlcPlacementDialog::reject);
	layout->addWidget(buttons);
}

PlcDisplayTemplate PlcPlacementDialog::displayTemplate() const
{
	const int index = m_template_combo ? m_template_combo->currentIndex() : -1;
	return index >= 0 && index < m_templates.size()
			? m_templates.at(index) : PlcDisplayTemplate();
}

Diagram *PlcPlacementDialog::folio() const
{
	const int index = m_folio_combo ? m_folio_combo->currentIndex() : -1;
	return index >= 0 && index < m_folios.size() ? m_folios.at(index) : nullptr;
}

QPointF PlcPlacementDialog::position() const
{
	return QPointF(m_x_spin ? m_x_spin->value() : 0.0,
				   m_y_spin ? m_y_spin->value() : 0.0);
}

bool PlcPlacementDialog::validate(QString *error) const
{
	if (displayTemplate().isNull()) {
		if (error)
			*error = tr("No compatible display template is available.");
		return false;
	}
	if (!folio()) {
		if (error)
			*error = tr("Select a target folio.");
		return false;
	}
	return true;
}

void PlcPlacementDialog::accept()
{
	QString error;
	if (!validate(&error)) {
		QMessageBox::warning(this, windowTitle(), error);
		return;
	}
	QDialog::accept();
}
