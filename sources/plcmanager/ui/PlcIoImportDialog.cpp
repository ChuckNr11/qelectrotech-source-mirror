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

#include "../PlcAmlImport.h"
#include "../PlcSettings.h"
#include "../PlcVendorImport.h"
#include "qetproject.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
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
	file_row->addWidget(new QLabel(tr("Sheet:"), this));
	m_sheet_combo = new QComboBox(this);
	m_sheet_combo->setObjectName(QStringLiteral("plc_io_import_sheet"));
	m_sheet_combo->setEnabled(false);
	file_row->addWidget(m_sheet_combo);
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

	auto *profile_row = new QHBoxLayout();
	profile_row->addWidget(new QLabel(tr("Profile:"), this));
	m_profile_combo = new QComboBox(this);
	m_profile_combo->setObjectName(QStringLiteral("plc_io_import_profile"));
	profile_row->addWidget(m_profile_combo);
	auto *save_profile_button = new QPushButton(tr("Save profile..."), this);
	save_profile_button->setObjectName(QStringLiteral("plc_io_import_save_profile"));
	profile_row->addWidget(save_profile_button);
	auto *delete_profile_button = new QPushButton(tr("Delete profile"), this);
	delete_profile_button->setObjectName(QStringLiteral("plc_io_import_delete_profile"));
	profile_row->addWidget(delete_profile_button);
	profile_row->addStretch(1);
	layout->addLayout(profile_row);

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
	{
		const int default_index = m_scheme_combo->findData(
					PlcSettings::defaultScheme(m_project));
		if (default_index >= 0)
			m_scheme_combo->setCurrentIndex(default_index);
	}
	options_row->addWidget(m_scheme_combo);
	m_create_missing = new QCheckBox(tr("Create missing station/device/module"), this);
	m_create_missing->setObjectName(QStringLiteral("plc_io_import_create_missing"));
	m_create_missing->setChecked(true);
	options_row->addWidget(m_create_missing);
	options_row->addStretch(1);
	layout->addLayout(options_row);

	m_table = new QTableWidget(this);
	m_table->setObjectName(QStringLiteral("plc_io_import_preview"));
	m_table->setColumnCount(16);
	m_table->setHorizontalHeaderLabels({
		tr("State"), tr("Row"), tr("Station"), tr("Plant / location"),
		tr("Device"), tr("Slot"), tr("Channel"), tr("Address"), tr("Tag"),
		tr("IO"), tr("Signal"), tr("Data type"), tr("Function"),
		tr("Status / unit"), tr("Field device"), tr("Messages")});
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
	connect(m_sheet_combo, &QComboBox::currentTextChanged,
			this, [this](const QString &sheet) {
		if (!m_current_path.isEmpty())
			loadFile(m_current_path, nullptr, sheet);
	});
	connect(save_profile_button, &QPushButton::clicked,
			this, &PlcIoImportDialog::saveProfileClicked);
	connect(delete_profile_button, &QPushButton::clicked,
			this, &PlcIoImportDialog::deleteProfileClicked);
	connect(m_profile_combo, qOverload<int>(&QComboBox::currentIndexChanged),
			this, [this](int index) {
		const QString name = m_profile_combo->itemData(index).toString();
		if (!name.isEmpty())
			loadProfile(name);
	});
	layout->addWidget(buttons);

	m_apply_button->setEnabled(false);
	refreshProfiles();
	if (!path.isEmpty())
		loadFile(path);
}

void PlcIoImportDialog::browse()
{
	const QString path = QFileDialog::getOpenFileName(
				this, tr("Import I/O list"), PlcIoImport::lastDirectory(),
				tr("I/O lists (*.csv *.xlsx *.l5x *.l5k *.xti *.xml *.esi);;"
				   "CSV files (*.csv);;Excel workbooks (*.xlsx);;"
				   "Rockwell Studio 5000 (*.l5x *.l5k);;"
				   "TwinCAT / EtherCAT (*.xti *.xml *.esi)"));
	if (!path.isEmpty())
		loadFile(path);
}

bool PlcIoImportDialog::loadFile(const QString &path, QString *error,
								 const QString &sheet_name)
{
	QString load_error;
	m_current_path = path;
	const bool is_aml = path.endsWith(QStringLiteral(".aml"), Qt::CaseInsensitive)
			|| path.endsWith(QStringLiteral(".amlx"), Qt::CaseInsensitive);
	const bool is_vendor = PlcVendorImport::isVendorPath(path);
	bool loaded = false;
	if (is_aml) {
		const QSignalBlocker blocker(m_sheet_combo);
		m_sheet_combo->clear();
		m_sheet_combo->setEnabled(false);
		loaded = PlcAmlImport::readFile(path, &m_data, &load_error);
	} else if (is_vendor) {
		const QSignalBlocker blocker(m_sheet_combo);
		m_sheet_combo->clear();
		m_sheet_combo->setEnabled(false);
		loaded = PlcVendorImport::readFile(path, QString(), QString(),
											 &m_data, &load_error);
	} else {
		if (path.endsWith(QStringLiteral(".xlsx"), Qt::CaseInsensitive)) {
			QStringList sheets;
			if (!PlcIoImport::xlsxSheetNames(path, &sheets, &load_error)) {
				if (error)
					*error = load_error;
				m_status->setText(load_error);
				m_apply_button->setEnabled(false);
				return false;
			}
			const QSignalBlocker blocker(m_sheet_combo);
			m_sheet_combo->clear();
			m_sheet_combo->addItems(sheets);
			m_sheet_combo->setEnabled(true);
			if (!sheet_name.isEmpty() && sheets.contains(sheet_name))
				m_sheet_combo->setCurrentText(sheet_name);
		} else {
			const QSignalBlocker blocker(m_sheet_combo);
			m_sheet_combo->clear();
			m_sheet_combo->setEnabled(false);
		}
		QString chosen = sheet_name;
		if (chosen.isEmpty() && m_sheet_combo->isEnabled())
			chosen = m_sheet_combo->currentText();
		loaded = PlcIoImport::readFile(path, chosen, QString(), &m_data,
									  &load_error);
		if (loaded) {
			bool recognized = false;
			QString convert_error;
			PlcTableData converted;
			if (PlcVendorImport::convertTiaTable(m_data, &converted,
												 &recognized, &convert_error)) {
				m_data = converted;
			} else if (recognized && !convert_error.isEmpty()) {
				loaded = false;
				load_error = convert_error;
			}
		}
	}
	if (!loaded) {
		if (error)
			*error = load_error;
		m_status->setText(load_error);
		m_apply_button->setEnabled(false);
		return false;
	}
	m_file_edit->setText(path);
	PlcIoImport::setLastDirectory(QFileInfo(path).absolutePath());
	fillMappingCombos();
	updatePreview();
	if (error)
		error->clear();
	return true;
}

void PlcIoImportDialog::refreshProfiles(const QString &selected)
{
	if (!m_profile_combo)
		return;
	const QSignalBlocker blocker(m_profile_combo);
	m_profile_combo->clear();
	m_profile_combo->addItem(tr("(no profile)"), QString());
	const QStringList names = PlcIoImport::profileNames();
	for (const QString &name : names)
		m_profile_combo->addItem(name, name);
	if (!selected.isEmpty()) {
		const int index = m_profile_combo->findData(selected);
		if (index >= 0)
			m_profile_combo->setCurrentIndex(index);
	}
}

bool PlcIoImportDialog::saveProfile(const QString &name, QString *error)
{
	if (!PlcIoImport::saveProfile(name, options(), error))
		return false;
	refreshProfiles(name);
	return true;
}

bool PlcIoImportDialog::loadProfile(const QString &name)
{
	PlcIoImportOptions saved;
	QString error;
	if (!PlcIoImport::loadProfile(name, &saved, &error)) {
		m_status->setText(error);
		return false;
	}
	for (auto it = m_mapping_combos.begin() ; it != m_mapping_combos.end() ; ++it) {
		QComboBox *combo = it.value();
		const QSignalBlocker blocker(combo);
		const int column = saved.column_map.value(it.key(), -1);
		const int index = combo->findData(column);
		combo->setCurrentIndex(index >= 0 ? index : 0);
	}
	const auto set_combo = [](QComboBox *combo, int value) {
		const QSignalBlocker blocker(combo);
		const int index = combo->findData(value);
		if (index >= 0)
			combo->setCurrentIndex(index);
	};
	set_combo(m_match_combo, int(saved.match_key));
	set_combo(m_policy_combo, int(saved.conflict_policy));
	{
		const QSignalBlocker blocker(m_scheme_combo);
		const int index = m_scheme_combo->findData(saved.address_scheme);
		if (index >= 0)
			m_scheme_combo->setCurrentIndex(index);
	}
	m_create_missing->setChecked(saved.create_missing);
	updatePreview();
	return true;
}

void PlcIoImportDialog::saveProfileClicked()
{
	bool ok = false;
	const QString name = QInputDialog::getText(
				this, tr("Save import profile"), tr("Profile name:"),
				QLineEdit::Normal, QString(), &ok).trimmed();
	if (!ok || name.isEmpty())
		return;
	QString error;
	if (!saveProfile(name, &error))
		QMessageBox::warning(this, tr("Save import profile"), error);
}

void PlcIoImportDialog::deleteProfileClicked()
{
	const QString name = m_profile_combo->currentData().toString();
	if (name.isEmpty())
		return;
	if (QMessageBox::question(this, tr("Delete import profile"),
							  tr("Delete profile '%1'?").arg(name))
			!= QMessageBox::Yes)
		return;
	QString error;
	if (!PlcIoImport::removeProfile(name, &error)) {
		m_status->setText(error);
		return;
	}
	refreshProfiles();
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
	result.default_station = PlcSettings::defaultStationName(m_project);
	result.default_device = PlcSettings::defaultDeviceName(m_project);
	result.default_module = PlcSettings::defaultModuleName(m_project);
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
		QString plant_location = row.plant;
		if (!row.location.isEmpty())
			plant_location += (plant_location.isEmpty() ? QString()
												 : QStringLiteral(" / ")) + row.location;
		QString status_unit = row.channel.status;
		if (!row.channel.unit.isEmpty())
			status_unit += (status_unit.isEmpty() ? QString()
										  : QStringLiteral(" / ")) + row.channel.unit;
		const QStringList cells = {
			PlcIoImport::stateLabel(row.state),
			QString::number(row.source_row),
			row.station_name, plant_location, row.device_name,
			row.module_position, QString::number(row.channel.number),
			row.channel.address, row.channel.tag, row.channel.io_type,
			row.channel.signal_kind, row.channel.data_type,
			row.channel.function_text, status_unit, row.field_device,
			row.messages.join(QStringLiteral("; "))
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
