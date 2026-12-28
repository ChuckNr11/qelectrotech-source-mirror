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
#include "PlcAddressingDialog.h"

#include "../PlcEditService.h"
#include "../PlcModel.h"
#include "../PlcSettings.h"
#include "qetproject.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QPushButton>
#include <QTableWidget>
#include <QVBoxLayout>

PlcAddressingDialog::PlcAddressingDialog(QETProject *project,
										 const QList<QUuid> &channel_uuids,
										 QWidget *parent) :
	QDialog(parent),
	m_project(project)
{
	setObjectName(QStringLiteral("plc_addressing_dialog"));
	setWindowTitle(tr("Auto-address channels"));

	if (channel_uuids.isEmpty() && m_project) {
		const PlcManager &manager = m_project->plcManager();
		for (const PlcStation &station : manager.stations)
			for (const PlcDevice &device : station.devices)
				for (const PlcModule &module : device.modules)
					for (const PlcChannel &channel : module.channels)
						m_channel_uuids << channel.uuid;
	} else {
		for (const QUuid &uuid : channel_uuids)
			if (!uuid.isNull() && !m_channel_uuids.contains(uuid))
				m_channel_uuids << uuid;
	}

	auto *layout = new QVBoxLayout(this);
	auto *options = new QHBoxLayout();
	m_only_empty = new QCheckBox(tr("Only fill empty fields"), this);
	m_only_empty->setObjectName(QStringLiteral("plc_addressing_only_empty"));
	m_only_empty->setChecked(true);
	options->addWidget(m_only_empty);
	options->addStretch(1);
	options->addWidget(new QLabel(tr("Scheme:"), this));
	m_scheme = new QComboBox(this);
	m_scheme->setObjectName(QStringLiteral("plc_addressing_scheme"));
	QString default_scheme = PlcSettings::defaultScheme(m_project);
	if (m_project && !m_channel_uuids.isEmpty()) {
		const PlcManager &manager = m_project->plcManager();
		QUuid device_uuid;
		bool found = false;
		for (const PlcStation &station : manager.stations) {
			for (const PlcDevice &device : station.devices) {
				for (const PlcModule &module : device.modules)
					for (const PlcChannel &channel : module.channels)
						if (!found && m_channel_uuids.contains(channel.uuid)) {
							device_uuid = device.uuid;
							found = true;
						}
			}
		}
		for (const PlcAddressSchemeConfig &scheme : manager.address_schemes)
			if (found && scheme.device_uuid == device_uuid
					&& PlcAddressing::isSupportedScheme(scheme.scheme_id))
				default_scheme = scheme.scheme_id.trimmed();
	}
	for (const QString &scheme_id : PlcAddressing::schemeIds()) {
		m_scheme->addItem(PlcAddressing::schemeDisplayName(scheme_id), scheme_id);
		if (scheme_id == default_scheme)
			m_scheme->setCurrentIndex(m_scheme->count() - 1);
	}
	options->addWidget(m_scheme);
	options->addWidget(new QLabel(tr("Address mode:"), this));
	m_mode = new QComboBox(this);
	m_mode->setObjectName(QStringLiteral("plc_addressing_mode"));
	m_mode->addItem(tr("First free"), int(PlcAddressAllocationMode::FirstFree));
	m_mode->addItem(tr("Append"), int(PlcAddressAllocationMode::Append));
	options->addWidget(m_mode);
	layout->addLayout(options);

	m_table = new QTableWidget(this);
	m_table->setObjectName(QStringLiteral("plc_addressing_preview"));
	m_table->setColumnCount(5);
	m_table->setHorizontalHeaderLabels({
		tr("Channel"), tr("Address"), tr("Proposed address"),
		tr("Tag"), tr("Proposed tag")});
	m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_table->setRowCount(m_channel_uuids.size());
	m_table->horizontalHeader()->setStretchLastSection(true);
	layout->addWidget(m_table, 1);

	m_status = new QLabel(this);
	m_status->setObjectName(QStringLiteral("plc_addressing_status"));
	m_status->setWordWrap(true);
	layout->addWidget(m_status);

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Cancel, this);
	m_apply_button = new QPushButton(tr("Apply"), this);
	m_apply_button->setObjectName(QStringLiteral("plc_addressing_apply"));
	buttons->addButton(m_apply_button, QDialogButtonBox::AcceptRole);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(m_apply_button, &QPushButton::clicked,
			this, &PlcAddressingDialog::apply);
	connect(m_only_empty, &QCheckBox::toggled,
			this, [this]() {refreshPreview();});
	connect(m_mode, qOverload<int>(&QComboBox::currentIndexChanged),
			this, [this](int) {refreshPreview();});
	connect(m_scheme, qOverload<int>(&QComboBox::currentIndexChanged),
			this, [this](int) {refreshPreview();});
	layout->addWidget(buttons);

	refreshPreview();
}

bool PlcAddressingDialog::onlyEmpty() const
{
	return m_only_empty ? m_only_empty->isChecked() : true;
}

PlcAddressAllocationMode PlcAddressingDialog::mode() const
{
	return m_mode
			? static_cast<PlcAddressAllocationMode>(m_mode->currentData().toInt())
			: PlcAddressAllocationMode::FirstFree;
}

QString PlcAddressingDialog::schemeId() const
{
	return m_scheme ? m_scheme->currentData().toString()
					: PlcAddressing::defaultSchemeId();
}

QString PlcAddressingDialog::errorText() const
{
	return m_status ? m_status->text() : QString();
}

QString PlcAddressingDialog::channelLabel(const QUuid &channel_uuid) const
{
	if (!m_project)
		return channel_uuid.toString();
	const PlcManager &manager = m_project->plcManager();
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			for (const PlcModule &module : device.modules) {
				for (const PlcChannel &channel : module.channels) {
					if (channel.uuid != channel_uuid)
						continue;
					QStringList parts;
					parts << device.effectiveLabel();
					if (!module.name.trimmed().isEmpty())
						parts << module.name.trimmed();
					parts << tr("Channel %1").arg(channel.number);
					return parts.join(QStringLiteral(" / "));
				}
			}
		}
	}
	return channel_uuid.toString();
}

void PlcAddressingDialog::refreshPreview()
{
	if (!m_table || !m_project || !m_apply_button)
		return;
	QString error;
	const QList<PlcAddressProposal> addresses =
			PlcEditService::previewAutoAddress(
				m_project, m_channel_uuids, onlyEmpty(), mode(), &error,
				schemeId());
	QHash<QUuid, PlcAddressProposal> address_by_channel;
	if (error.isEmpty())
		for (const PlcAddressProposal &proposal : addresses)
			address_by_channel.insert(proposal.channel_uuid, proposal);

	QList<PlcTagProposal> tags;
	if (error.isEmpty()) {
		tags = PlcEditService::previewTags(
					m_project, m_channel_uuids, !onlyEmpty(), &error);
	}
	QHash<QUuid, PlcTagProposal> tag_by_channel;
	if (error.isEmpty())
		for (const PlcTagProposal &proposal : tags)
			tag_by_channel.insert(proposal.channel_uuid, proposal);

	const PlcManager &manager = m_project->plcManager();
	QHash<QUuid, const PlcChannel *> channels;
	for (const PlcStation &station : manager.stations)
		for (const PlcDevice &device : station.devices)
			for (const PlcModule &module : device.modules)
				for (const PlcChannel &channel : module.channels)
					channels.insert(channel.uuid, &channel);

	int row = 0;
	for (const QUuid &uuid : m_channel_uuids) {
		const PlcChannel *channel = channels.value(uuid, nullptr);
		if (!channel)
			continue;
		if (row >= m_table->rowCount())
			m_table->insertRow(row);
		const auto set_cell = [this, row](int column, const QString &text) {
			auto *item = new QTableWidgetItem(text);
			m_table->setItem(row, column, item);
			return item;
		};
		set_cell(0, channelLabel(uuid));
		set_cell(1, channel->address);
		const auto address_it = address_by_channel.constFind(uuid);
		set_cell(2, address_it != address_by_channel.cend()
				 ? address_it->address : QStringLiteral("—"));
		set_cell(3, channel->tag);
		const auto tag_it = tag_by_channel.constFind(uuid);
		set_cell(4, tag_it != tag_by_channel.cend()
				 ? tag_it->proposed_tag : QStringLiteral("—"));
		++row;
	}
	while (row < m_table->rowCount())
		m_table->removeRow(row);

	if (!error.isEmpty()) {
		m_status->setText(error);
		m_apply_button->setEnabled(false);
	} else if (addresses.isEmpty() && tags.isEmpty()) {
		m_status->setText(tr("No changes to apply."));
		m_apply_button->setEnabled(false);
	} else {
		m_status->setText(tr("%1 address and %2 tag proposals.")
						  .arg(addresses.size()).arg(tags.size()));
		m_apply_button->setEnabled(true);
	}
}

void PlcAddressingDialog::apply()
{
	QString error;
	if (!PlcEditService::applyAddressing(
				m_project, m_channel_uuids, onlyEmpty(), mode(), true,
				&error, schemeId())) {
		m_status->setText(error.isEmpty() ? tr("No changes to apply.") : error);
		return;
	}
	QDialog::accept();
}
