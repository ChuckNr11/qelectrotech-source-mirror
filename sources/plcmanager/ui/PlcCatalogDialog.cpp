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
#include "PlcCatalogDialog.h"

#include "../PlcIoImport.h"

#include <QDialogButtonBox>
#include <QFileDialog>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSet>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

enum TreeRole {
	KindRole = Qt::UserRole,
	CatalogRole = Qt::UserRole + 1,
	ObjectRole = Qt::UserRole + 2
};

QString cellText(const QTableWidget *table, int row, int column)
{
	const QTableWidgetItem *item = table ? table->item(row, column) : nullptr;
	return item ? item->text().trimmed() : QString();
}

void setRowUuid(QTableWidget *table, int row, const QUuid &uuid)
{
	if (!table || row < 0)
		return;
	QTableWidgetItem *item = table->item(row, 0);
	if (!item) {
		item = new QTableWidgetItem();
		table->setItem(row, 0, item);
	}
	item->setData(Qt::UserRole, uuid.toString());
}

QUuid rowUuid(const QTableWidget *table, int row)
{
	const QTableWidgetItem *item = table ? table->item(row, 0) : nullptr;
	return item ? QUuid(item->data(Qt::UserRole).toString()) : QUuid();
}

} // namespace

PlcCatalogDialog::PlcCatalogDialog(QWidget *parent, const QString &directory) :
	QDialog(parent),
	m_library(directory)
{
	setObjectName(QStringLiteral("plc_catalog_dialog"));
	setWindowTitle(tr("PLC Catalog"));
	resize(1060, 700);

	auto *layout = new QVBoxLayout(this);
	auto *splitter = new QSplitter(Qt::Horizontal, this);
	layout->addWidget(splitter, 1);

	m_tree = new QTreeWidget(splitter);
	m_tree->setObjectName(QStringLiteral("plc_catalog_tree"));
	m_tree->setColumnCount(4);
	m_tree->setHeaderLabels({tr("Name"), tr("Kind"), tr("Manufacturer"), tr("Order / Type")});
	m_tree->setAlternatingRowColors(true);
	m_tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
	m_tree->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
	m_tree->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
	m_tree->header()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
	connect(m_tree, &QTreeWidget::itemSelectionChanged,
			this, &PlcCatalogDialog::onSelectionChanged);

	auto *right = new QWidget(splitter);
	auto *right_layout = new QVBoxLayout(right);
	right_layout->setContentsMargins(0, 0, 0, 0);
	auto *tabs = new QTabWidget(right);
	right_layout->addWidget(tabs, 1);

	auto *catalog_page = new QWidget(tabs);
	auto *catalog_layout = new QVBoxLayout(catalog_page);
	auto *catalog_form = new QFormLayout();
	m_catalog_name = new QLineEdit(catalog_page);
	m_catalog_name->setObjectName(QStringLiteral("plc_catalog_catalog_name"));
	m_catalog_manufacturer = new QLineEdit(catalog_page);
	m_catalog_manufacturer->setObjectName(QStringLiteral("plc_catalog_catalog_manufacturer"));
	m_catalog_series = new QLineEdit(catalog_page);
	m_catalog_series->setObjectName(QStringLiteral("plc_catalog_catalog_series"));
	m_catalog_comment = new QLineEdit(catalog_page);
	m_catalog_comment->setObjectName(QStringLiteral("plc_catalog_catalog_comment"));
	catalog_form->addRow(tr("Name:"), m_catalog_name);
	catalog_form->addRow(tr("Manufacturer:"), m_catalog_manufacturer);
	catalog_form->addRow(tr("Series:"), m_catalog_series);
	catalog_form->addRow(tr("Comment:"), m_catalog_comment);
	catalog_layout->addLayout(catalog_form);

	auto *catalog_buttons = new QHBoxLayout();
	auto *new_catalog = new QPushButton(tr("New catalog"), catalog_page);
	new_catalog->setObjectName(QStringLiteral("plc_catalog_new"));
	m_duplicate_button = new QPushButton(tr("Duplicate"), catalog_page);
	m_duplicate_button->setObjectName(QStringLiteral("plc_catalog_duplicate"));
	m_delete_button = new QPushButton(tr("Delete"), catalog_page);
	m_delete_button->setObjectName(QStringLiteral("plc_catalog_delete"));
	catalog_buttons->addWidget(new_catalog);
	catalog_buttons->addWidget(m_duplicate_button);
	catalog_buttons->addWidget(m_delete_button);
	catalog_buttons->addStretch(1);
	catalog_layout->addLayout(catalog_buttons);

	auto *file_buttons = new QHBoxLayout();
	auto *import_catalog = new QPushButton(tr("Import .qetplc..."), catalog_page);
	import_catalog->setObjectName(QStringLiteral("plc_catalog_import_file"));
	m_export_button = new QPushButton(tr("Export .qetplc..."), catalog_page);
	m_export_button->setObjectName(QStringLiteral("plc_catalog_export"));
	auto *import_table = new QPushButton(tr("Import table..."), catalog_page);
	import_table->setObjectName(QStringLiteral("plc_catalog_import_table"));
	auto *install_example = new QPushButton(tr("Install example catalog"), catalog_page);
	install_example->setObjectName(QStringLiteral("plc_catalog_install_example"));
	file_buttons->addWidget(import_catalog);
	file_buttons->addWidget(m_export_button);
	file_buttons->addWidget(import_table);
	file_buttons->addWidget(install_example);
	file_buttons->addStretch(1);
	catalog_layout->addLayout(file_buttons);
	auto *catalog_hint = new QLabel(tr(
			"Catalog changes are written to the user catalog folder with Save. "
			"The catalog is used by Add device/module from catalog."), catalog_page);
	catalog_hint->setWordWrap(true);
	catalog_layout->addWidget(catalog_hint);
	catalog_layout->addStretch(1);
	tabs->addTab(catalog_page, tr("Catalog"));

	auto *object_page = new QWidget(tabs);
	auto *object_layout = new QVBoxLayout(object_page);
	auto *object_form = new QFormLayout();
	m_object_name = new QLineEdit(object_page);
	m_object_name->setObjectName(QStringLiteral("plc_catalog_object_name"));
	m_object_manufacturer = new QLineEdit(object_page);
	m_object_manufacturer->setObjectName(QStringLiteral("plc_catalog_object_manufacturer"));
	m_object_type = new QLineEdit(object_page);
	m_object_type->setObjectName(QStringLiteral("plc_catalog_object_type"));
	m_object_order = new QLineEdit(object_page);
	m_object_order->setObjectName(QStringLiteral("plc_catalog_object_order"));
	m_object_comment = new QLineEdit(object_page);
	m_object_comment->setObjectName(QStringLiteral("plc_catalog_object_comment"));
	m_object_kind = new QLineEdit(object_page);
	m_object_kind->setObjectName(QStringLiteral("plc_catalog_object_kind"));
	m_kind_label = new QLabel(tr("Kind:"), object_page);
	object_form->addRow(tr("Name:"), m_object_name);
	object_form->addRow(m_kind_label, m_object_kind);
	object_form->addRow(tr("Manufacturer:"), m_object_manufacturer);
	object_form->addRow(tr("Type:"), m_object_type);
	object_form->addRow(tr("Order number:"), m_object_order);
	object_form->addRow(tr("Comment:"), m_object_comment);
	object_layout->addLayout(object_form);

	auto *object_buttons = new QHBoxLayout();
	m_add_module_button = new QPushButton(tr("Add module"), object_page);
	m_add_module_button->setObjectName(QStringLiteral("plc_catalog_add_module"));
	m_add_device_button = new QPushButton(tr("Add device"), object_page);
	m_add_device_button->setObjectName(QStringLiteral("plc_catalog_add_device"));
	object_buttons->addWidget(m_add_module_button);
	object_buttons->addWidget(m_add_device_button);
	object_buttons->addStretch(1);
	object_layout->addLayout(object_buttons);

	m_channels_group = new QGroupBox(tr("Channel templates"), object_page);
	m_channels_group->setObjectName(QStringLiteral("plc_catalog_channels_group"));
	auto *channels_layout = new QVBoxLayout(m_channels_group);
	m_channels = new QTableWidget(m_channels_group);
	m_channels->setObjectName(QStringLiteral("plc_catalog_channels"));
	m_channels->setColumnCount(7);
	m_channels->setHorizontalHeaderLabels({
		tr("Number"), tr("Direction"), tr("Signal"), tr("Data type"),
		tr("Width (bits)"), tr("Terminal"), tr("Comment")});
	m_channels->horizontalHeader()->setStretchLastSection(true);
	m_channels->verticalHeader()->setVisible(false);
	m_channels->setSelectionBehavior(QAbstractItemView::SelectRows);
	channels_layout->addWidget(m_channels);
	auto *channel_buttons = new QHBoxLayout();
	auto *add_channel = new QPushButton(tr("Add channel"), m_channels_group);
	add_channel->setObjectName(QStringLiteral("plc_catalog_channel_add"));
	auto *remove_channel = new QPushButton(tr("Remove channel"), m_channels_group);
	remove_channel->setObjectName(QStringLiteral("plc_catalog_channel_remove"));
	channel_buttons->addWidget(add_channel);
	channel_buttons->addWidget(remove_channel);
	channel_buttons->addStretch(1);
	channels_layout->addLayout(channel_buttons);
	object_layout->addWidget(m_channels_group, 1);

	m_terminals_group = new QGroupBox(tr("Terminals"), object_page);
	m_terminals_group->setObjectName(QStringLiteral("plc_catalog_terminals_group"));
	auto *terminals_layout = new QVBoxLayout(m_terminals_group);
	m_terminals = new QTableWidget(m_terminals_group);
	m_terminals->setObjectName(QStringLiteral("plc_catalog_terminals"));
	m_terminals->setColumnCount(6);
	m_terminals->setHorizontalHeaderLabels({
		tr("Connector"), tr("Number"), tr("Name"), tr("Kind"),
		tr("Description"), tr("Comment")});
	m_terminals->horizontalHeader()->setStretchLastSection(true);
	m_terminals->verticalHeader()->setVisible(false);
	m_terminals->setSelectionBehavior(QAbstractItemView::SelectRows);
	terminals_layout->addWidget(m_terminals);
	auto *terminal_buttons = new QHBoxLayout();
	auto *add_terminal = new QPushButton(tr("Add terminal"), m_terminals_group);
	add_terminal->setObjectName(QStringLiteral("plc_catalog_terminal_add"));
	auto *remove_terminal = new QPushButton(tr("Remove terminal"), m_terminals_group);
	remove_terminal->setObjectName(QStringLiteral("plc_catalog_terminal_remove"));
	terminal_buttons->addWidget(add_terminal);
	terminal_buttons->addWidget(remove_terminal);
	terminal_buttons->addStretch(1);
	terminals_layout->addLayout(terminal_buttons);
	object_layout->addWidget(m_terminals_group, 1);

	tabs->addTab(object_page, tr("Module / Device"));
	splitter->addWidget(m_tree);
	splitter->addWidget(right);
	splitter->setStretchFactor(0, 2);
	splitter->setStretchFactor(1, 3);

	m_status = new QLabel(this);
	m_status->setObjectName(QStringLiteral("plc_catalog_status"));
	m_status->setWordWrap(true);
	layout->addWidget(m_status);

	auto *buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
	auto *save_button = new QPushButton(tr("Save"), this);
	save_button->setObjectName(QStringLiteral("plc_catalog_save"));
	buttons->addButton(save_button, QDialogButtonBox::ActionRole);
	layout->addWidget(buttons);

	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	connect(save_button, &QPushButton::clicked, this, &PlcCatalogDialog::saveClicked);
	connect(new_catalog, &QPushButton::clicked, this, &PlcCatalogDialog::addCatalogClicked);
	connect(m_duplicate_button, &QPushButton::clicked, this, &PlcCatalogDialog::duplicateClicked);
	connect(m_delete_button, &QPushButton::clicked, this, &PlcCatalogDialog::deleteClicked);
	connect(import_catalog, &QPushButton::clicked, this, &PlcCatalogDialog::importCatalogClicked);
	connect(m_export_button, &QPushButton::clicked, this, &PlcCatalogDialog::exportCatalogClicked);
	connect(import_table, &QPushButton::clicked, this, &PlcCatalogDialog::importTableClicked);
	connect(install_example, &QPushButton::clicked, this, &PlcCatalogDialog::installExampleClicked);
	connect(m_add_module_button, &QPushButton::clicked, this, &PlcCatalogDialog::addModuleClicked);
	connect(m_add_device_button, &QPushButton::clicked, this, &PlcCatalogDialog::addDeviceClicked);
	connect(add_channel, &QPushButton::clicked, this, &PlcCatalogDialog::addChannelRow);
	connect(remove_channel, &QPushButton::clicked, this, &PlcCatalogDialog::removeChannelRow);
	connect(add_terminal, &QPushButton::clicked, this, &PlcCatalogDialog::addTerminalRow);
	connect(remove_terminal, &QPushButton::clicked, this, &PlcCatalogDialog::removeTerminalRow);

	reload();
}

QString PlcCatalogDialog::directory() const
{
	return m_library.directory();
}

bool PlcCatalogDialog::reload()
{
	QStringList errors;
	m_library.reload(&errors);
	m_catalogs = m_library.catalogs();
	m_selected_catalog = QUuid();
	m_selected_object = QUuid();
	m_selected_kind.clear();
	rebuildTree();
	if (!errors.isEmpty()) {
		setStatus(errors.join(QLatin1Char('\n')), true);
		return false;
	}
	if (m_catalogs.isEmpty())
		setStatus(tr("No user catalogs yet. Create one, import a .qetplc file or install the example catalog."));
	else
		setStatus(tr("%n catalog(s) loaded from %1.", nullptr,
					 int(m_catalogs.size())).arg(directory()));
	return true;
}

PlcCatalog *PlcCatalogDialog::selectedCatalog()
{
	for (PlcCatalog &catalog : m_catalogs)
		if (catalog.uuid == m_selected_catalog)
			return &catalog;
	return nullptr;
}

const PlcCatalog *PlcCatalogDialog::selectedCatalog() const
{
	for (const PlcCatalog &catalog : m_catalogs)
		if (catalog.uuid == m_selected_catalog)
			return &catalog;
	return nullptr;
}

PlcCatalogModule *PlcCatalogDialog::selectedModule()
{
	PlcCatalog *catalog = selectedCatalog();
	if (!catalog || m_selected_kind != QLatin1String("module"))
		return nullptr;
	for (PlcCatalogModule &module : catalog->modules)
		if (module.uuid == m_selected_object)
			return &module;
	return nullptr;
}

PlcCatalogDevice *PlcCatalogDialog::selectedDevice()
{
	PlcCatalog *catalog = selectedCatalog();
	if (!catalog || m_selected_kind != QLatin1String("device"))
		return nullptr;
	for (PlcCatalogDevice &device : catalog->devices)
		if (device.uuid == m_selected_object)
			return &device;
	return nullptr;
}

QString PlcCatalogDialog::statusText() const
{
	return m_status ? m_status->text() : QString();
}

void PlcCatalogDialog::setStatus(const QString &text, bool error)
{
	if (!m_status)
		return;
	m_status->setText(text);
	m_status->setStyleSheet(error ? QStringLiteral("color: #b00020;") : QString());
}

QString PlcCatalogDialog::selectedName() const
{
	if (m_selected_kind == QLatin1String("catalog"))
		return m_catalog_name ? m_catalog_name->text() : QString();
	return m_object_name ? m_object_name->text() : QString();
}

void PlcCatalogDialog::setSelectedName(const QString &name)
{
	if (m_selected_kind == QLatin1String("catalog")) {
		if (m_catalog_name)
			m_catalog_name->setText(name);
	} else if (m_object_name) {
		m_object_name->setText(name);
	}
}

void PlcCatalogDialog::rebuildTree(const QUuid &select_catalog,
								   const QString &select_kind,
								   const QUuid &select_object)
{
	const QUuid wanted_catalog = select_catalog.isNull()
			? m_selected_catalog : select_catalog;
	const QString wanted_kind = select_kind.isNull() ? m_selected_kind : select_kind;
	const QUuid wanted_object = select_object.isNull()
			? m_selected_object : select_object;
	QTreeWidgetItem *selected_item = nullptr;
	{
		const QSignalBlocker blocker(m_tree);
		m_tree->clear();
		for (const PlcCatalog &catalog : m_catalogs) {
			auto *root = new QTreeWidgetItem(m_tree);
			root->setText(0, catalog.name.trimmed().isEmpty()
						  ? tr("(unnamed catalog)") : catalog.name);
			root->setText(1, tr("Catalog"));
			root->setText(2, catalog.manufacturer);
			root->setText(3, catalog.series);
			root->setData(0, KindRole, QStringLiteral("catalog"));
			root->setData(0, CatalogRole, catalog.uuid.toString());
			for (const PlcCatalogModule &module : catalog.modules) {
				auto *row = new QTreeWidgetItem(root);
				row->setText(0, module.name.trimmed().isEmpty()
							  ? tr("(unnamed module)") : module.name);
				row->setText(1, tr("Module"));
				row->setText(2, module.manufacturer);
				row->setText(3, module.order_number.isEmpty() ? module.type
															   : module.order_number);
				row->setData(0, KindRole, QStringLiteral("module"));
				row->setData(0, CatalogRole, catalog.uuid.toString());
				row->setData(0, ObjectRole, module.uuid.toString());
				if (catalog.uuid == wanted_catalog
						&& wanted_kind == QLatin1String("module")
						&& module.uuid == wanted_object)
					selected_item = row;
			}
			for (const PlcCatalogDevice &device : catalog.devices) {
				auto *row = new QTreeWidgetItem(root);
				row->setText(0, device.name.trimmed().isEmpty()
							  ? tr("(unnamed device)") : device.name);
				row->setText(1, tr("Device"));
				row->setText(2, device.manufacturer);
				row->setText(3, device.order_number.isEmpty() ? device.type
															   : device.order_number);
				row->setData(0, KindRole, QStringLiteral("device"));
				row->setData(0, CatalogRole, catalog.uuid.toString());
				row->setData(0, ObjectRole, device.uuid.toString());
				if (catalog.uuid == wanted_catalog
						&& wanted_kind == QLatin1String("device")
						&& device.uuid == wanted_object)
					selected_item = row;
			}
			if (catalog.uuid == wanted_catalog && selected_item == nullptr
					&& (wanted_kind.isEmpty()
						|| wanted_kind == QLatin1String("catalog")))
				selected_item = root;
		}
		m_tree->expandAll();
		if (selected_item)
			m_tree->setCurrentItem(selected_item);
	}
	if (selected_item) {
		m_selected_catalog = QUuid(selected_item->data(0, CatalogRole).toString());
		m_selected_kind = selected_item->data(0, KindRole).toString();
		m_selected_object = QUuid(selected_item->data(0, ObjectRole).toString());
	} else {
		m_selected_catalog = QUuid();
		m_selected_kind.clear();
		m_selected_object = QUuid();
	}
	loadEditor();
}

void PlcCatalogDialog::onSelectionChanged()
{
	commitEditor();
	const QTreeWidgetItem *item = m_tree->currentItem();
	if (!item) {
		m_selected_catalog = QUuid();
		m_selected_kind.clear();
		m_selected_object = QUuid();
		loadEditor();
		return;
	}
	m_selected_catalog = QUuid(item->data(0, CatalogRole).toString());
	m_selected_kind = item->data(0, KindRole).toString();
	m_selected_object = QUuid(item->data(0, ObjectRole).toString());
	loadEditor();
}

void PlcCatalogDialog::selectCatalog(const QUuid &catalog_uuid)
{
	for (int i = 0 ; i < m_tree->topLevelItemCount() ; ++i) {
		QTreeWidgetItem *item = m_tree->topLevelItem(i);
		if (item->data(0, CatalogRole).toUuid() == catalog_uuid
				&& item->data(0, KindRole).toString() == QLatin1String("catalog")) {
			m_tree->setCurrentItem(item);
			return;
		}
	}
}

void PlcCatalogDialog::selectObject(const QUuid &catalog_uuid,
									const QUuid &object_uuid,
									const QString &kind)
{
	for (int i = 0 ; i < m_tree->topLevelItemCount() ; ++i) {
		QTreeWidgetItem *root = m_tree->topLevelItem(i);
		if (root->data(0, CatalogRole).toUuid() != catalog_uuid)
			continue;
		for (int j = 0 ; j < root->childCount() ; ++j) {
			QTreeWidgetItem *child = root->child(j);
			if (child->data(0, ObjectRole).toUuid() == object_uuid
					&& child->data(0, KindRole).toString() == kind) {
				m_tree->setCurrentItem(child);
				return;
			}
		}
	}
}

void PlcCatalogDialog::selectModule(const QUuid &catalog_uuid, const QUuid &module_uuid)
{
	selectObject(catalog_uuid, module_uuid, QStringLiteral("module"));
}

void PlcCatalogDialog::selectDevice(const QUuid &catalog_uuid, const QUuid &device_uuid)
{
	selectObject(catalog_uuid, device_uuid, QStringLiteral("device"));
}

void PlcCatalogDialog::loadEditor()
{
	m_loading = true;
	const PlcCatalog *catalog = selectedCatalog();
	if (!catalog) {
		for (QLineEdit *edit : {m_catalog_name, m_catalog_manufacturer,
							   m_catalog_series, m_catalog_comment,
							   m_object_name, m_object_kind, m_object_manufacturer,
							   m_object_type, m_object_order, m_object_comment})
			if (edit)
				edit->clear();
		if (m_kind_label) m_kind_label->setVisible(false);
		if (m_object_kind) m_object_kind->setVisible(false);
		if (m_channels_group) m_channels_group->setVisible(false);
		if (m_terminals_group) m_terminals_group->setVisible(false);
	} else {
		m_catalog_name->setText(catalog->name);
		m_catalog_manufacturer->setText(catalog->manufacturer);
		m_catalog_series->setText(catalog->series);
		m_catalog_comment->setText(catalog->comment);
		const PlcCatalogModule *module = selectedModule();
		const PlcCatalogDevice *device = selectedDevice();
		const bool has_object = module || device;
		if (module) {
			m_object_name->setText(module->name);
			m_object_kind->clear();
			m_object_manufacturer->setText(module->manufacturer);
			m_object_type->setText(module->type);
			m_object_order->setText(module->order_number);
			m_object_comment->setText(module->comment);
		} else if (device) {
			m_object_name->setText(device->name);
			m_object_kind->setText(device->kind);
			m_object_manufacturer->setText(device->manufacturer);
			m_object_type->setText(device->type);
			m_object_order->setText(device->order_number);
			m_object_comment->setText(device->comment);
		} else {
			for (QLineEdit *edit : {m_object_name, m_object_kind,
								   m_object_manufacturer, m_object_type,
								   m_object_order, m_object_comment})
				edit->clear();
		}
		m_kind_label->setVisible(device != nullptr);
		m_object_kind->setVisible(device != nullptr);
		m_channels_group->setVisible(module != nullptr);
		m_terminals_group->setVisible(has_object);
		m_channels->setRowCount(0);
		m_terminals->setRowCount(0);
		if (module) {
			m_channels->setRowCount(module->channels.size());
			for (int row = 0 ; row < module->channels.size() ; ++row) {
				const PlcCatalogChannelTemplate &channel = module->channels.at(row);
				const QStringList cells{
					QString::number(channel.number), channel.io_type,
					channel.signal_kind, channel.data_type,
					QString::number(channel.address_width), channel.terminal,
					channel.comment};
				for (int column = 0 ; column < cells.size() ; ++column)
					m_channels->setItem(row, column, new QTableWidgetItem(cells.at(column)));
				setRowUuid(m_channels, row, channel.uuid);
			}
			m_terminals->setRowCount(module->terminals.size());
			for (int row = 0 ; row < module->terminals.size() ; ++row) {
				const PlcTerminal &terminal = module->terminals.at(row);
				const QStringList cells{
					terminal.connector, terminal.number, terminal.name,
					terminal.kind, terminal.description, terminal.comment};
				for (int column = 0 ; column < cells.size() ; ++column)
					m_terminals->setItem(row, column, new QTableWidgetItem(cells.at(column)));
				setRowUuid(m_terminals, row, terminal.uuid);
			}
		} else if (device) {
			m_terminals->setRowCount(device->terminals.size());
			for (int row = 0 ; row < device->terminals.size() ; ++row) {
				const PlcTerminal &terminal = device->terminals.at(row);
				const QStringList cells{
					terminal.connector, terminal.number, terminal.name,
					terminal.kind, terminal.description, terminal.comment};
				for (int column = 0 ; column < cells.size() ; ++column)
					m_terminals->setItem(row, column, new QTableWidgetItem(cells.at(column)));
				setRowUuid(m_terminals, row, terminal.uuid);
			}
		}
	}
	m_loading = false;
	updateButtons();
}

void PlcCatalogDialog::updateButtons()
{
	const bool has_catalog = selectedCatalog() != nullptr;
	const bool has_object = selectedModule() || selectedDevice();
	if (m_duplicate_button) m_duplicate_button->setEnabled(has_catalog);
	if (m_delete_button) m_delete_button->setEnabled(has_catalog);
	if (m_export_button) m_export_button->setEnabled(has_catalog);
	if (m_add_module_button) m_add_module_button->setEnabled(has_catalog);
	if (m_add_device_button) m_add_device_button->setEnabled(has_catalog);
	if (auto *button = findChild<QPushButton *>(
				QStringLiteral("plc_catalog_channel_add")))
		button->setEnabled(selectedModule() != nullptr);
	if (auto *button = findChild<QPushButton *>(
				QStringLiteral("plc_catalog_channel_remove")))
		button->setEnabled(selectedModule() != nullptr);
	if (auto *button = findChild<QPushButton *>(
				QStringLiteral("plc_catalog_terminal_add")))
		button->setEnabled(has_object);
	if (auto *button = findChild<QPushButton *>(
				QStringLiteral("plc_catalog_terminal_remove")))
		button->setEnabled(has_object);
}

QList<PlcCatalogChannelTemplate> PlcCatalogDialog::editedChannels(
		QTableWidget *table, const QList<PlcCatalogChannelTemplate> &originals)
{
	QList<PlcCatalogChannelTemplate> result;
	if (!table)
		return originals;
	QHash<QUuid, PlcCatalogChannelTemplate> by_uuid;
	for (const PlcCatalogChannelTemplate &channel : originals)
		by_uuid.insert(channel.uuid, channel);
	for (int row = 0 ; row < table->rowCount() ; ++row) {
		QUuid uuid = rowUuid(table, row);
		PlcCatalogChannelTemplate channel = by_uuid.value(uuid);
		if (channel.uuid.isNull()) {
			channel.uuid = uuid.isNull() ? QUuid::createUuid() : uuid;
			channel.number = row;
		}
		bool number_ok = false;
		const int number = cellText(table, row, 0).toInt(&number_ok);
		if (number_ok)
			channel.number = number;
		channel.io_type = cellText(table, row, 1);
		channel.signal_kind = cellText(table, row, 2);
		channel.data_type = cellText(table, row, 3);
		bool width_ok = false;
		const int width = cellText(table, row, 4).toInt(&width_ok);
		channel.address_width = width_ok ? width : 0;
		channel.terminal = cellText(table, row, 5);
		channel.comment = cellText(table, row, 6);
		result << channel;
	}
	return result;
}

void PlcCatalogDialog::commitEditor()
{
	if (m_loading)
		return;
	PlcCatalog *catalog = selectedCatalog();
	if (!catalog)
		return;
	catalog->name = m_catalog_name->text().trimmed();
	catalog->manufacturer = m_catalog_manufacturer->text().trimmed();
	catalog->series = m_catalog_series->text().trimmed();
	catalog->comment = m_catalog_comment->text().trimmed();
	if (PlcCatalogModule *module = selectedModule()) {
		module->name = m_object_name->text().trimmed();
		module->manufacturer = m_object_manufacturer->text().trimmed();
		module->type = m_object_type->text().trimmed();
		module->order_number = m_object_order->text().trimmed();
		module->comment = m_object_comment->text().trimmed();
		module->channels = editedChannels(m_channels, module->channels);
		// Terminals are read from the table here as well.
		QList<PlcTerminal> terminals;
		QHash<QUuid, PlcTerminal> originals;
		for (const PlcTerminal &terminal : module->terminals)
			originals.insert(terminal.uuid, terminal);
		for (int row = 0 ; row < m_terminals->rowCount() ; ++row) {
			QUuid uuid = rowUuid(m_terminals, row);
			PlcTerminal terminal = originals.value(uuid);
			if (terminal.uuid.isNull())
				terminal.uuid = uuid.isNull() ? QUuid::createUuid() : uuid;
			terminal.connector = cellText(m_terminals, row, 0);
			terminal.number = cellText(m_terminals, row, 1);
			terminal.name = cellText(m_terminals, row, 2);
			terminal.kind = cellText(m_terminals, row, 3);
			terminal.description = cellText(m_terminals, row, 4);
			terminal.comment = cellText(m_terminals, row, 5);
			terminals << terminal;
		}
		module->terminals = terminals;
	} else if (PlcCatalogDevice *device = selectedDevice()) {
		device->name = m_object_name->text().trimmed();
		device->kind = m_object_kind->text().trimmed();
		device->manufacturer = m_object_manufacturer->text().trimmed();
		device->type = m_object_type->text().trimmed();
		device->order_number = m_object_order->text().trimmed();
		device->comment = m_object_comment->text().trimmed();
		QList<PlcTerminal> terminals;
		QHash<QUuid, PlcTerminal> originals;
		for (const PlcTerminal &terminal : device->terminals)
			originals.insert(terminal.uuid, terminal);
		for (int row = 0 ; row < m_terminals->rowCount() ; ++row) {
			QUuid uuid = rowUuid(m_terminals, row);
			PlcTerminal terminal = originals.value(uuid);
			if (terminal.uuid.isNull())
				terminal.uuid = uuid.isNull() ? QUuid::createUuid() : uuid;
			terminal.connector = cellText(m_terminals, row, 0);
			terminal.number = cellText(m_terminals, row, 1);
			terminal.name = cellText(m_terminals, row, 2);
			terminal.kind = cellText(m_terminals, row, 3);
			terminal.description = cellText(m_terminals, row, 4);
			terminal.comment = cellText(m_terminals, row, 5);
			terminals << terminal;
		}
		device->terminals = terminals;
	}
}

QUuid PlcCatalogDialog::addCatalog(const QString &name)
{
	commitEditor();
	PlcCatalog catalog;
	catalog.uuid = QUuid::createUuid();
	catalog.name = name.trimmed().isEmpty() ? tr("New catalog") : name.trimmed();
	m_catalogs << catalog;
	rebuildTree(catalog.uuid, QStringLiteral("catalog"), QUuid());
	return catalog.uuid;
}

QUuid PlcCatalogDialog::addModule(const QUuid &catalog_uuid)
{
	commitEditor();
	PlcCatalog *catalog = nullptr;
	const QUuid target = catalog_uuid.isNull() ? m_selected_catalog : catalog_uuid;
	for (PlcCatalog &candidate : m_catalogs)
		if (candidate.uuid == target) {
			catalog = &candidate;
			break;
		}
	if (!catalog)
		return QUuid();
	PlcCatalogModule module;
	module.uuid = QUuid::createUuid();
	module.name = tr("New module");
	catalog->modules << module;
	rebuildTree(catalog->uuid, QStringLiteral("module"), module.uuid);
	return module.uuid;
}

QUuid PlcCatalogDialog::addDevice(const QUuid &catalog_uuid)
{
	commitEditor();
	PlcCatalog *catalog = nullptr;
	const QUuid target = catalog_uuid.isNull() ? m_selected_catalog : catalog_uuid;
	for (PlcCatalog &candidate : m_catalogs)
		if (candidate.uuid == target) {
			catalog = &candidate;
			break;
		}
	if (!catalog)
		return QUuid();
	PlcCatalogDevice device;
	device.uuid = QUuid::createUuid();
	device.kind = QStringLiteral("cpu");
	device.name = tr("New device");
	catalog->devices << device;
	rebuildTree(catalog->uuid, QStringLiteral("device"), device.uuid);
	return device.uuid;
}

bool PlcCatalogDialog::duplicateSelected()
{
	commitEditor();
	PlcCatalog *catalog = selectedCatalog();
	if (!catalog)
		return false;
	if (PlcCatalogModule *module = selectedModule()) {
		PlcCatalogModule copy = module->copied();
		copy.name += tr(" (copy)");
		catalog->modules << copy;
		rebuildTree(catalog->uuid, QStringLiteral("module"), copy.uuid);
		setStatus(tr("Module duplicated. Use Save to write it to the catalog."));
		return true;
	}
	if (PlcCatalogDevice *device = selectedDevice()) {
		PlcCatalogDevice copy = device->copied();
		copy.name += tr(" (copy)");
		catalog->devices << copy;
		rebuildTree(catalog->uuid, QStringLiteral("device"), copy.uuid);
		setStatus(tr("Device duplicated. Use Save to write it to the catalog."));
		return true;
	}
	PlcCatalog copy = catalog->copied();
	copy.name += tr(" (copy)");
	m_catalogs << copy;
	rebuildTree(copy.uuid, QStringLiteral("catalog"), QUuid());
	setStatus(tr("Catalog duplicated. Use Save to write it to the catalog."));
	return true;
}

bool PlcCatalogDialog::deleteSelected()
{
	commitEditor();
	if (m_selected_kind == QLatin1String("module")) {
		if (PlcCatalog *catalog = selectedCatalog(); catalog && selectedModule()) {
			const QUuid uuid = m_selected_object;
			for (int i = 0 ; i < catalog->modules.size() ; ++i)
				if (catalog->modules.at(i).uuid == uuid) {
					catalog->modules.removeAt(i);
					break;
				}
			rebuildTree(catalog->uuid, QStringLiteral("catalog"), QUuid());
			return true;
		}
		return false;
	}
	if (m_selected_kind == QLatin1String("device")) {
		if (PlcCatalog *catalog = selectedCatalog(); catalog && selectedDevice()) {
			const QUuid uuid = m_selected_object;
			for (int i = 0 ; i < catalog->devices.size() ; ++i)
				if (catalog->devices.at(i).uuid == uuid) {
					catalog->devices.removeAt(i);
					break;
				}
			rebuildTree(catalog->uuid, QStringLiteral("catalog"), QUuid());
			return true;
		}
		return false;
	}
	if (!m_selected_catalog.isNull()) {
		const QUuid uuid = m_selected_catalog;
		QString error;
		if (m_library.catalog(uuid) && !m_library.removeCatalog(uuid, &error)) {
			setStatus(error, true);
			return false;
		}
		for (int i = 0 ; i < m_catalogs.size() ; ++i)
			if (m_catalogs.at(i).uuid == uuid) {
				m_catalogs.removeAt(i);
				break;
			}
		rebuildTree();
		setStatus(tr("Catalog removed."));
		return true;
	}
	return false;
}

bool PlcCatalogDialog::saveAll(QString *error)
{
	if (error)
		error->clear();
	commitEditor();
	QString first_error;
	for (const PlcCatalog &catalog : m_catalogs) {
		QString save_error;
		if (!m_library.saveCatalog(catalog, &save_error)) {
			first_error = save_error;
			break;
		}
	}
	if (!first_error.isEmpty()) {
		setStatus(first_error, true);
		if (error)
			*error = first_error;
		return false;
	}
	setStatus(tr("%n catalog(s) saved to %1.", nullptr,
				 int(m_catalogs.size())).arg(directory()));
	return true;
}

bool PlcCatalogDialog::importCatalogFile(const QString &path, QString *error)
{
	if (error)
		error->clear();
	QString read_error;
	const PlcCatalog incoming = PlcCatalog::readFromFile(path, &read_error);
	if (incoming.isNull()) {
		const QString message = read_error.isEmpty()
				? tr("Not a PLC catalog file.") : read_error;
		setStatus(message, true);
		if (error)
			*error = message;
		return false;
	}
	for (const PlcCatalog &existing : m_catalogs)
		if (existing.uuid == incoming.uuid) {
			const QString message = tr("The catalog already exists.");
			setStatus(message, true);
			if (error)
				*error = message;
			return false;
		}
	m_catalogs << incoming;
	rebuildTree(incoming.uuid, QStringLiteral("catalog"), QUuid());
	setStatus(tr("Catalog imported: %1. Use Save to write it to the library.")
			  .arg(incoming.name));
	return true;
}

bool PlcCatalogDialog::exportSelectedCatalog(const QString &path, QString *error)
{
	if (error)
		error->clear();
	commitEditor();
	const PlcCatalog *catalog = selectedCatalog();
	if (!catalog) {
		if (error)
			*error = tr("Select a catalog first.");
		return false;
	}
	QString write_error;
	if (!catalog->writeToFile(path, &write_error)) {
		setStatus(write_error, true);
		if (error)
			*error = write_error;
		return false;
	}
	setStatus(tr("Exported to %1").arg(QFileInfo(path).absoluteFilePath()));
	return true;
}

bool PlcCatalogDialog::importTableFile(const QString &path,
									   const QString &catalog_name,
									   QString *error)
{
	if (error)
		error->clear();
	QString sheet;
	QString load_error;
	if (path.endsWith(QStringLiteral(".xlsx"), Qt::CaseInsensitive)) {
		QStringList sheets;
		if (!PlcIoImport::xlsxSheetNames(path, &sheets, &load_error)) {
			setStatus(load_error, true);
			if (error)
				*error = load_error;
			return false;
		}
		if (!sheets.isEmpty())
			sheet = sheets.first();
	}
	PlcTableData data;
	if (!PlcIoImport::readFile(path, sheet, QString(), &data, &load_error)) {
		setStatus(load_error, true);
		if (error)
			*error = load_error;
		return false;
	}
	PlcCatalogImportOptions options;
	options.column_map = PlcIoImport::detectCatalogColumnMapping(data.headers);
	options.catalog_name = catalog_name.trimmed().isEmpty()
			? QFileInfo(path).completeBaseName() : catalog_name.trimmed();
	QString build_error;
	PlcCatalog catalog = PlcIoImport::buildCatalog(data, options, &build_error);
	if (catalog.isNull()) {
		setStatus(build_error, true);
		if (error)
			*error = build_error;
		return false;
	}
	m_catalogs << catalog;
	rebuildTree(catalog.uuid, QStringLiteral("catalog"), QUuid());
	setStatus(tr("Catalog table imported. Use Save to write it to the library."));
	return true;
}

bool PlcCatalogDialog::installExampleCatalog(QString *error)
{
	if (error)
		error->clear();
	PlcCatalog example = PlcCatalog::siemensS7Example();
	QString save_error;
	if (!m_library.saveCatalog(example, &save_error)) {
		setStatus(save_error, true);
		if (error)
			*error = save_error;
		return false;
	}
	bool replaced = false;
	for (PlcCatalog &catalog : m_catalogs)
		if (catalog.uuid == example.uuid) {
			catalog = example;
			replaced = true;
			break;
		}
	if (!replaced)
		m_catalogs << example;
	rebuildTree(example.uuid, QStringLiteral("catalog"), QUuid());
	setStatus(tr("Example catalog installed in %1.").arg(directory()));
	return true;
}

QString PlcCatalogDialog::promptCatalogName(const QString &suggested) const
{
	bool ok = false;
	return QInputDialog::getText(const_cast<PlcCatalogDialog *>(this),
								 tr("Catalog name"), tr("Catalog:"),
								 QLineEdit::Normal, suggested, &ok);
}

void PlcCatalogDialog::addCatalogClicked()
{
	const QString name = promptCatalogName(tr("New catalog"));
	if (name.isNull())
		return;
	addCatalog(name);
}

void PlcCatalogDialog::addModuleClicked()
{
	if (!selectedCatalog())
		return;
	addModule();
}

void PlcCatalogDialog::addDeviceClicked()
{
	if (!selectedCatalog())
		return;
	addDevice();
}

void PlcCatalogDialog::duplicateClicked()
{
	duplicateSelected();
}

void PlcCatalogDialog::deleteClicked()
{
	if (m_selected_kind == QLatin1String("catalog") && selectedCatalog()) {
		if (QMessageBox::question(this, windowTitle(),
								  tr("Delete the catalog \"%1\" and its .qetplc file?")
								  .arg(selectedCatalog()->name))
				!= QMessageBox::Yes)
			return;
	}
	deleteSelected();
}

void PlcCatalogDialog::saveClicked()
{
	saveAll();
}

void PlcCatalogDialog::importCatalogClicked()
{
	const QString path = QFileDialog::getOpenFileName(
				this, tr("Import PLC catalog"), QString(),
				tr("PLC catalogs (*.qetplc)"));
	if (!path.isEmpty())
		importCatalogFile(path);
}

void PlcCatalogDialog::exportCatalogClicked()
{
	commitEditor();
	const PlcCatalog *catalog = selectedCatalog();
	if (!catalog)
		return;
	QString suggested = catalog->name;
	suggested.replace(QRegularExpression(QStringLiteral("[^A-Za-z0-9_.-]+")),
					  QStringLiteral("_"));
	if (suggested.isEmpty())
		suggested = QStringLiteral("catalog");
	if (!suggested.endsWith(QStringLiteral(".qetplc")))
		suggested += QStringLiteral(".qetplc");
	const QString path = QFileDialog::getSaveFileName(
				this, tr("Export PLC catalog"), suggested,
				tr("PLC catalogs (*.qetplc)"));
	if (!path.isEmpty())
		exportSelectedCatalog(path);
}

void PlcCatalogDialog::importTableClicked()
{
	const QString path = QFileDialog::getOpenFileName(
				this, tr("Import catalog table"), QString(),
				tr("Tables (*.csv *.xlsx);;CSV files (*.csv);;Excel workbooks (*.xlsx)"));
	if (path.isEmpty())
		return;
	QString suggested = QFileInfo(path).completeBaseName();
	const QString name = promptCatalogName(suggested);
	if (name.isNull())
		return;
	importTableFile(path, name);
}

void PlcCatalogDialog::installExampleClicked()
{
	installExampleCatalog();
}

void PlcCatalogDialog::addChannelRow()
{
	if (!selectedModule())
		return;
	const int row = m_channels->rowCount();
	m_channels->insertRow(row);
	const QStringList values{
		QString::number(row), QStringLiteral("input"), QStringLiteral("digital"),
		QStringLiteral("bool"), QStringLiteral("1"), QString(), QString()};
	for (int column = 0 ; column < values.size() ; ++column)
		m_channels->setItem(row, column, new QTableWidgetItem(values.at(column)));
	setRowUuid(m_channels, row, QUuid::createUuid());
}

void PlcCatalogDialog::removeChannelRow()
{
	if (!m_channels || !m_channels->selectionModel())
		return;
	QList<int> rows;
	for (const QModelIndex &index : m_channels->selectionModel()->selectedRows())
		rows << index.row();
	std::sort(rows.begin(), rows.end(), std::greater<int>());
	for (const int row : rows)
		if (row >= 0 && row < m_channels->rowCount())
			m_channels->removeRow(row);
}

void PlcCatalogDialog::addTerminalRow()
{
	if (!selectedModule() && !selectedDevice())
		return;
	QTableWidget *table = m_terminals;
	const int row = table->rowCount();
	table->insertRow(row);
	for (int column = 0 ; column < table->columnCount() ; ++column)
		table->setItem(row, column, new QTableWidgetItem());
	setRowUuid(table, row, QUuid::createUuid());
}

void PlcCatalogDialog::removeTerminalRow()
{
	if (!m_terminals || !m_terminals->selectionModel())
		return;
	QList<int> rows;
	for (const QModelIndex &index : m_terminals->selectionModel()->selectedRows())
		rows << index.row();
	std::sort(rows.begin(), rows.end(), std::greater<int>());
	for (const int row : rows)
		if (row >= 0 && row < m_terminals->rowCount())
			m_terminals->removeRow(row);
}
