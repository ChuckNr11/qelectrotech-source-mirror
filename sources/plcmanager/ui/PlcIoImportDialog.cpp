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
#include "PlcIoImportDialog.h"

#include "qetproject.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSignalBlocker>
#include <QTableWidget>
#include <QVBoxLayout>

PlcIoImportDialog::PlcIoImportDialog(QETProject *project,
									 const QString &path,
									 QWidget *parent) :
	QDialog(parent),
	m_project(project)
{
	setObjectName(QStringLiteral("plc_io_import_dialog"));
	setWindowTitle(tr("Import I/O list"));
	resize(1000, 680);

	auto *layout = new QVBoxLayout(this);
	auto *file_row = new QHBoxLayout();
	m_file_edit = new QLineEdit(this);
	m_file_edit->setObjectName(QStringLiteral("plc_io_import_file"));
	m_file_edit->setReadOnly(true);
	file_row->addWidget(m_file_edit, 1);
	auto *browse_button = new QPushButton(tr("Browse..."), this);
	browse_button->setObjectName(QStringLiteral("plc_io_import_browse"));
	file_row->addWidget(browse_button);
	layout->addLayout(file_row);

	auto *mapping_group = new QGridLayout();
	const QStringList fields = PlcIoImport::targetFields();
	for (int i = 0 ; i < fields.size() ; ++i) {
		const QString key = fields.at(i);
		auto *label = new QLabel(PlcIoImport::targetFieldLabel(key) + QLatin1Char(':'), this);
		auto *combo = new QComboBox(this);
		combo->setObjectName(QStringLiteral("plc_io_import_mapping_") + key);
		combo->addItem(tr("(not mapped)"), -1);
		connect(combo, qOverload<int>(&QComboBox::currentIndexChanged),
				this, &PlcIoImportDialog::mappingChanged);
		m_mapping_combos.insert(key, combo);
		const int row = i / 3;
		const int col = (i % 3) * 2;
		mapping_group->addWidget(label, row, col);
		mapping_group->addWidget(combo, row, col + 1);
	}
	layout->addLayout(mapping_group);

	auto *options_row = new QHBoxLayout();
	options_row->addWidget(new QLabel(tr("Match by:"), this));
	m_match_combo = new QComboBox(this);
	m_match_combo->setObjectName(QStringLiteral("plc_io_import_match"));
	m_match_combo->addItem(tr("Station / device / slot / channel"),
						   int(PlcIoMatchKey::SlotChannel));
	m_match_combo->addItem(tr("Tag"), int(PlcIoMatchKey::Tag));
	m_match_combo->addItem(tr("Address"), int(PlcIoMatchKey::Address));
	options_row->addWidget(m_match_combo);
	options_row->addWidget(new QLabel(tr("Existing channel:"), this));
	m_policy_combo = new QComboBox(this);
	m_policy_combo->setObjectName(QStringLiteral("plc_io_import_policy"));
	m_policy_combo->addItem(tr("Update existing"),
							int(PlcIoConflictPolicy::UpdateExisting));
	m_policy_combo->addItem(tr("Fill empty fields only"),
							int(PlcIoConflictPolicy::FillEmptyOnly));
	m_policy_combo->addItem(tr("Skip existing"),
							int(PlcIoConflictPolicy::SkipExisting));
	options_row->addWidget(m_policy_combo);
	options_row->addWidget(new QLabel(tr("Scheme:"), this));
	m_scheme_combo = new QComboBox(this);
	m_scheme_combo->setObjectName(QStringLiteral("plc_io_import_scheme"));
	for (const QString &id : PlcAddressing::schemeIds())
		m_scheme_combo->addItem(PlcAddressing::schemeDisplayName(id), id);
	options_row->addWidget(m_scheme_combo);
	m_create_missing = new QCheckBox(tr("Create missing station/device/module"), this);
	m_create_missing->setObjectName(QStringLiteral("plc_io_import_create_missing"));
	m_create_missing->setChecked(true);
	options_row->addWidget(m_create_missing);
	options_row->addStretch(1);
	layout->addLayout(options_row);

	m_table = new QTableWidget(this);
	m_table->setObjectName(QStringLiteral("plc_io_import_preview"));
	m_table->setColumnCount(13);
	m_table->setHorizontalHeaderLabels({
		tr("State"), tr("Row"), tr("Station"), tr("Device"), tr("Slot"),
		tr("Channel"), tr("Address"), tr("Tag"), tr("IO"), tr("Signal"),
		tr("Data type"), tr("Function"), tr("Messages")});
	m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_table->horizontalHeader()->setStretchLastSection(true);
	layout->addWidget(m_table, 1);

	m_status = new QLabel(this);
	m_status->setObjectName(QStringLiteral("plc_io_import_status"));
	m_status->setWordWrap(true);
	layout->addWidget(m_status);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Cancel, this);
	m_apply_button = new QPushButton(tr("Apply"), this);
	m_apply_button->setObjectName(QStringLiteral("plc_io_import_apply"));
	buttons->addButton(m_apply_button, QDialogButtonBox::AcceptRole);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(browse_button, &QPushButton::clicked,
			this, &PlcIoImportDialog::browse);
	connect(m_apply_button, &QPushButton::clicked,
			this, &PlcIoImportDialog::accept);
	connect(m_match_combo, qOverload<int>(&QComboBox::currentIndexChanged),
			this, [this](int) {updatePreview();});
	connect(m_policy_combo, qOverload<int>(&QComboBox::currentIndexChanged),
			this, [this](int) {updatePreview();});
	connect(m_scheme_combo, qOverload<int>(&QComboBox::currentIndexChanged),
			this, [this](int) {updatePreview();});
	connect(m_create_missing, &QCheckBox::toggled,
			this, [this](bool) {updatePreview();});
	layout->addWidget(buttons);

	m_apply_button->setEnabled(false);
	if (!path.isEmpty())
		loadFile(path);
}

void PlcIoImportDialog::browse()
{
	const QString path = QFileDialog::getOpenFileName(
				this, tr("Import I/O list"), QString(),
				tr("I/O lists (*.csv *.xlsx);;CSV files (*.csv);;"
				   "Excel workbooks (*.xlsx)"));
	if (!path.isEmpty())
		loadFile(path);
}

bool PlcIoImportDialog::loadFile(const QString &path, QString *error)
{
	QString load_error;
	if (!PlcIoImport::readFile(path, QString(), QString(), &m_data, &load_error)) {
		if (error)
			*error = load_error;
		m_status->setText(load_error);
		m_apply_button->setEnabled(false);
		return false;
	}
	m_file_edit->setText(path);
	fillMappingCombos();
	updatePreview();
	if (error)
		error->clear();
	return true;
}

void PlcIoImportDialog::fillMappingCombos()
{
	const QHash<QString, int> detected =
			PlcIoImport::detectColumnMapping(m_data.headers);
	for (auto it = m_mapping_combos.begin() ; it != m_mapping_combos.end() ; ++it) {
		QComboBox *combo = it.value();
		const QSignalBlocker blocker(combo);
		combo->clear();
		combo->addItem(tr("(not mapped)"), -1);
		for (int i = 0 ; i < m_data.headers.size() ; ++i)
			combo->addItem(tr("%1: %2").arg(i + 1).arg(m_data.headers.at(i)), i);
		const int column = detected.value(it.key(), -1);
		combo->setCurrentIndex(column >= 0 ? column + 1 : 0);
	}
}

void PlcIoImportDialog::mappingChanged()
{
	updatePreview();
}

PlcIoImportOptions PlcIoImportDialog::options() const
{
	PlcIoImportOptions result;
	for (auto it = m_mapping_combos.cbegin() ; it != m_mapping_combos.cend() ; ++it) {
		const int column = it.value()->currentData().toInt();
		if (column >= 0)
			result.column_map.insert(it.key(), column);
	}
	result.match_key = static_cast<PlcIoMatchKey>(
				m_match_combo->currentData().toInt());
	result.conflict_policy = static_cast<PlcIoConflictPolicy>(
				m_policy_combo->currentData().toInt());
	result.address_scheme = m_scheme_combo->currentData().toString();
	result.create_missing = m_create_missing->isChecked();
	return result;
}

void PlcIoImportDialog::updatePreview()
{
	if (!m_table || !m_apply_button)
		return;
	m_preview = PlcIoImportPreview();
	if (!m_project) {
		m_table->setRowCount(0);
		m_status->setText(tr("No project."));
		m_apply_button->setEnabled(false);
		return;
	}
	if (m_data.rows.isEmpty()) {
		m_table->setRowCount(0);
		m_status->setText(tr("No data rows loaded."));
		m_apply_button->setEnabled(false);
		return;
	}
	m_preview = PlcIoImport::preview(
				m_project->plcManager(), m_data, options());
	m_table->setRowCount(m_preview.rows.size());
	for (int i = 0 ; i < m_preview.rows.size() ; ++i) {
		const PlcIoImportRow &row = m_preview.rows.at(i);
		const QStringList cells = {
			PlcIoImport::stateLabel(row.state),
			QString::number(row.source_row),
			row.station_name, row.device_name, row.module_position,
			QString::number(row.channel.number),
			row.channel.address, row.channel.tag, row.channel.io_type,
			row.channel.signal_kind, row.channel.data_type,
			row.channel.function_text, row.messages.join(QStringLiteral("; "))
		};
		for (int column = 0 ; column < cells.size() ; ++column)
			m_table->setItem(i, column, new QTableWidgetItem(cells.at(column)));
	}
	m_table->resizeColumnsToContents();
	const int actionable = m_preview.create_count + m_preview.update_count;
	m_status->setText(tr("%1 new, %2 changed, %3 unchanged, %4 conflicts, %5 errors%6")
					  .arg(m_preview.create_count)
					  .arg(m_preview.update_count)
					  .arg(m_preview.unchanged_count)
					  .arg(m_preview.conflict_count)
					  .arg(m_preview.error_count)
					  .arg(m_data.warnings.isEmpty()
						   ? QString()
						   : QLatin1Char(' ') + m_data.warnings.join(QStringLiteral("; "))));
	m_apply_button->setEnabled(actionable > 0);
}

void PlcIoImportDialog::accept()
{
	if (!m_project)
		return;
	QString error;
	if (!PlcIoImport::apply(m_project, m_preview, &error)) {
		m_status->setText(error);
		return;
	}
	QDialog::accept();
}
