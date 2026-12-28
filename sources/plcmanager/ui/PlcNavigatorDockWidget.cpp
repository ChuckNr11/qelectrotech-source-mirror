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
#include "PlcNavigatorDockWidget.h"
#include "PlcDisplayTemplateLibraryDialog.h"
#include "PlcAddressingDialog.h"
#include "PlcCatalogDialog.h"
#include "PlcDistributeDialog.h"
#include "PlcIoImportDialog.h"
#include "PlcMarshallingDialog.h"
#include "PlcReportsDialog.h"
#include "PlcPlacementDialog.h"
#include "PlcSettingsDialog.h"
#include "PlcEditorDialog.h"
#include "PlcTreeColumnsDialog.h"
#include "../PlcBoundElement.h"
#include "../PlcCatalog.h"
#include "../PlcDisplayRenderer.h"
#include "../PlcDisplayTemplate.h"
#include "../PlcEditService.h"
#include "../PlcSettings.h"
#include "../../diagram.h"
#include "../../diagramview.h"
#include "../../qetgraphicsitem/element.h"
#include "../../qetproject.h"

#include <QAction>
#include <QComboBox>
#include <QEvent>
#include <QFileDialog>
#include <QGraphicsItem>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMimeData>
#include <QMessageBox>
#include <QRegularExpression>
#include <QSettings>
#include <QStyle>
#include <QTableWidget>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QSplitter>

#include <algorithm>

namespace {

QString displayName(const QString &name, const QString &fallback)
{
	return name.trimmed().isEmpty() ? fallback : name;
}

QString terminalSummary(const QList<PlcTerminal> &terminals)
{
	QStringList parts;
	for (const PlcTerminal &terminal : terminals)
		parts << terminal.displayText();
	return parts.join(QStringLiteral(", "));
}

QString mimeType()
{
	return QString::fromLatin1(PlcEditService::ModelMimeType);
}

class PlcNavigatorTreeWidget : public QTreeWidget
{
	public:
		explicit PlcNavigatorTreeWidget(QWidget *parent = nullptr) :
			QTreeWidget(parent) {}

	protected:
		QStringList mimeTypes() const override
		{
			return {mimeType()};
		}
		QMimeData *mimeData(const QList<QTreeWidgetItem *> &items) const override
		{
			if (items.isEmpty())
				return nullptr;
			const QUuid uuid(items.first()->data(
					0, PlcNavigatorDockWidget::ObjectUuidRole).toString());
			if (uuid.isNull())
				return nullptr;
			auto *data = new QMimeData();
			data->setData(mimeType(),
						  uuid.toString(QUuid::WithoutBraces).toLatin1());
			return data;
		}
};

class PlcNavigatorTableWidget : public QTableWidget
{
	public:
		explicit PlcNavigatorTableWidget(QWidget *parent = nullptr) :
			QTableWidget(parent) {}

	protected:
		QStringList mimeTypes() const override
		{
			return {mimeType()};
		}
		QMimeData *mimeData(const QList<QTableWidgetItem *> &items) const override
		{
			if (items.isEmpty())
				return nullptr;
			const QUuid uuid(items.first()->data(Qt::UserRole).toString());
			if (uuid.isNull())
				return nullptr;
			auto *data = new QMimeData();
			data->setData(mimeType(),
						  uuid.toString(QUuid::WithoutBraces).toLatin1());
			return data;
		}
};

} // namespace

PlcNavigatorDockWidget::PlcNavigatorDockWidget(QWidget *parent) :
	QDockWidget(parent)
{
	setObjectName(QStringLiteral("plc_navigator_dock"));
	setWindowTitle(tr("PLC Navigator"));
	setAllowedAreas(Qt::LeftDockWidgetArea | Qt::RightDockWidgetArea);
	m_tree_columns = PlcTreeColumnConfig::load();

	auto *contents = new QWidget(this);
	auto *layout = new QVBoxLayout(contents);
	layout->setContentsMargins(3, 3, 3, 3);
	layout->setSpacing(3);

	auto *search_layout = new QHBoxLayout();
	search_layout->setSpacing(4);
	m_search = new QLineEdit(contents);
	m_search->setObjectName(QStringLiteral("plc_navigator_search"));
	m_search->setClearButtonEnabled(true);
	m_search->setPlaceholderText(tr("Search tag, address, function, module..."));
	search_layout->addWidget(m_search, 1);
	m_filter = new QComboBox(contents);
	m_filter->setObjectName(QStringLiteral("plc_navigator_filter"));
	m_filter->addItem(tr("All channels"), int(PlcNavigatorFilter::All));
	m_filter->addItem(tr("Inputs"), int(PlcNavigatorFilter::Inputs));
	m_filter->addItem(tr("Outputs"), int(PlcNavigatorFilter::Outputs));
	m_filter->addItem(tr("Analog"), int(PlcNavigatorFilter::Analog));
	m_filter->addItem(tr("Digital"), int(PlcNavigatorFilter::Digital));
	m_filter->addItem(tr("Unaddressed"), int(PlcNavigatorFilter::Unaddressed));
	m_filter->addItem(tr("With warnings"), int(PlcNavigatorFilter::WithIssues));
	search_layout->addWidget(m_filter);
	layout->addLayout(search_layout);

	auto *edit_layout = new QHBoxLayout();
	edit_layout->setSpacing(3);
	m_add_button = new QToolButton(contents);
	m_add_button->setObjectName(QStringLiteral("plc_navigator_add"));
	m_add_button->setText(tr("Add"));
	m_add_button->setPopupMode(QToolButton::InstantPopup);
	m_add_menu = new QMenu(m_add_button);
	m_add_button->setMenu(m_add_menu);
	edit_layout->addWidget(m_add_button);
	m_edit_button = new QToolButton(contents);
	m_edit_button->setObjectName(QStringLiteral("plc_navigator_edit"));
	m_edit_button->setText(tr("Edit"));
	edit_layout->addWidget(m_edit_button);
	m_duplicate_button = new QToolButton(contents);
	m_duplicate_button->setObjectName(QStringLiteral("plc_navigator_duplicate"));
	m_duplicate_button->setText(tr("Duplicate"));
	edit_layout->addWidget(m_duplicate_button);
	m_delete_button = new QToolButton(contents);
	m_delete_button->setObjectName(QStringLiteral("plc_navigator_delete"));
	m_delete_button->setText(tr("Delete"));
	edit_layout->addWidget(m_delete_button);
	m_place_button = new QToolButton(contents);
	m_place_button->setObjectName(QStringLiteral("plc_navigator_place"));
	m_place_button->setText(tr("Place..."));
	m_place_button->setToolTip(tr("Place the selected object on a folio"));
	edit_layout->addWidget(m_place_button);
	m_table_toggle = new QToolButton(contents);
	m_table_toggle->setObjectName(QStringLiteral("plc_navigator_table_toggle"));
	m_table_toggle->setText(tr("Table"));
	m_table_toggle->setToolTip(tr("Show or hide the channel table"));
	m_table_toggle->setCheckable(true);
	m_table_toggle->setChecked(true);
	edit_layout->addWidget(m_table_toggle);
	m_columns_button = new QToolButton(contents);
	m_columns_button->setObjectName(QStringLiteral("plc_navigator_columns"));
	m_columns_button->setText(tr("Columns..."));
	m_columns_button->setToolTip(tr("Configure the tree columns"));
	edit_layout->addWidget(m_columns_button);
	m_templates_button = new QToolButton(contents);
	m_templates_button->setObjectName(QStringLiteral("plc_navigator_templates"));
	m_templates_button->setText(tr("Templates..."));
	m_templates_button->setToolTip(tr("Edit PLC display templates"));
	edit_layout->addWidget(m_templates_button);
	m_import_button = new QToolButton(contents);
	m_import_button->setObjectName(QStringLiteral("plc_navigator_import"));
	m_import_button->setText(tr("Import I/O..."));
	m_import_button->setToolTip(tr("Import an I/O list from CSV, XLSX or AML"));
	edit_layout->addWidget(m_import_button);
	m_reports_button = new QToolButton(contents);
	m_reports_button->setObjectName(QStringLiteral("plc_navigator_reports"));
	m_reports_button->setText(tr("Reports..."));
	m_reports_button->setToolTip(tr("Show the PLC Navigator lists and export them"));
	edit_layout->addWidget(m_reports_button);
	m_catalog_button = new QToolButton(contents);
	m_catalog_button->setObjectName(QStringLiteral("plc_navigator_catalog"));
	m_catalog_button->setText(tr("Catalog..."));
	m_catalog_button->setToolTip(tr("Browse and edit the PLC module catalogs"));
	edit_layout->addWidget(m_catalog_button);
	m_settings_button = new QToolButton(contents);
	m_settings_button->setObjectName(QStringLiteral("plc_navigator_settings"));
	m_settings_button->setText(tr("Settings..."));
	m_settings_button->setToolTip(tr("PLC Navigator settings"));
	edit_layout->addWidget(m_settings_button);
	edit_layout->addStretch(1);
	layout->addLayout(edit_layout);

	m_splitter = new QSplitter(Qt::Vertical, contents);
	m_splitter->setChildrenCollapsible(false);

	m_tree = new PlcNavigatorTreeWidget(m_splitter);
	m_tree->setObjectName(QStringLiteral("plc_navigator_tree"));
	m_tree->setDragEnabled(true);
	m_tree->setDragDropMode(QAbstractItemView::DragOnly);
	m_tree->setColumnCount(3);
	m_tree->setHeaderLabels({tr("PLC structure"), tr("Details"), tr("Status")});
	m_tree->setAlternatingRowColors(true);
	m_tree->setSelectionMode(QAbstractItemView::SingleSelection);
	m_tree->setUniformRowHeights(true);
	m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
	m_tree->header()->setStretchLastSection(false);
	m_tree->header()->setMinimumSectionSize(40);
	for (int column = 0 ; column < m_tree->columnCount() ; ++column)
		m_tree->header()->setSectionResizeMode(column, QHeaderView::Interactive);
	m_tree->installEventFilter(this);
	connect(m_tree->header(), &QHeaderView::sectionResized,
			this, [this](int logical, int, int new_size) {
		if (m_adjusting_tree_columns) return;
		if (logical >= 0 && logical < m_tree_column_widths.size()) {
			m_tree_column_widths[logical] = new_size;
			saveTreeColumnWidths();
		}
	});

	m_table = new PlcNavigatorTableWidget(m_splitter);
	m_table->setObjectName(QStringLiteral("plc_navigator_channels"));
	m_table->setDragEnabled(true);
	m_table->setDragDropMode(QAbstractItemView::DragOnly);
	m_table->setColumnCount(12);
	m_table->setHorizontalHeaderLabels({
		tr("Tag"), tr("Address"), tr("Direction"), tr("Signal"),
		tr("Data type"), tr("Function"), tr("Comment"), tr("Module"),
		tr("Device"), tr("Station"), tr("Status"), tr("Terminal")});
	m_table->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
	m_table->setEditTriggers(QAbstractItemView::NoEditTriggers);
	m_table->setContextMenuPolicy(Qt::CustomContextMenu);
	m_table->verticalHeader()->setVisible(false);
	m_table->horizontalHeader()->setStretchLastSection(false);
	m_table->horizontalHeader()->setSectionsMovable(true);
	for (int column = 0 ; column < m_table->columnCount() ; ++column)
		m_table->horizontalHeader()->setSectionResizeMode(column, QHeaderView::Interactive);
	restoreTableColumnState();
	connect(m_table->horizontalHeader(), &QHeaderView::sectionMoved,
			this, [this](int, int, int) {
		if (!m_restoring_table_columns) saveTableColumnState();
	});
	connect(m_table->horizontalHeader(), &QHeaderView::sectionResized,
			this, [this](int, int, int) {
		if (!m_restoring_table_columns) saveTableColumnState();
	});

	m_splitter->addWidget(m_tree);
	m_splitter->addWidget(m_table);
	m_splitter->setStretchFactor(0, 1);
	m_splitter->setStretchFactor(1, 2);
	layout->addWidget(m_splitter, 1);

	m_status = new QLabel(contents);
	m_status->setObjectName(QStringLiteral("plc_navigator_status"));
	m_status->setWordWrap(true);
	layout->addWidget(m_status);
	setWidget(contents);

	m_debounce_timer = new QTimer(this);
	m_debounce_timer->setSingleShot(true);
	m_debounce_timer->setInterval(150);
	connect(m_debounce_timer, &QTimer::timeout, this, &PlcNavigatorDockWidget::reload);

	connect(m_search, &QLineEdit::textChanged,
			this, &PlcNavigatorDockWidget::onSearchTextChanged);
	connect(m_filter, qOverload<int>(&QComboBox::currentIndexChanged),
			this, &PlcNavigatorDockWidget::onFilterChanged);
	connect(m_tree, &QTreeWidget::itemSelectionChanged,
			this, &PlcNavigatorDockWidget::onTreeSelectionChanged);
	connect(m_tree, &QTreeWidget::itemDoubleClicked,
			this, &PlcNavigatorDockWidget::onTreeItemDoubleClicked);
	connect(m_table, &QTableWidget::itemSelectionChanged,
			this, &PlcNavigatorDockWidget::onTableSelectionChanged);
	connect(m_table, &QTableWidget::cellDoubleClicked,
			this, &PlcNavigatorDockWidget::onTableCellDoubleClicked);
	connect(m_tree, &QTreeWidget::customContextMenuRequested,
			this, &PlcNavigatorDockWidget::onTreeContextMenu);
	connect(m_table, &QTableWidget::customContextMenuRequested,
			this, &PlcNavigatorDockWidget::onTableContextMenu);
	connect(m_add_menu, &QMenu::aboutToShow,
			this, &PlcNavigatorDockWidget::onAddMenuAboutToShow);
	connect(m_edit_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::editSelected);
	connect(m_duplicate_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::duplicateSelected);
	connect(m_delete_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::deleteSelected);
	connect(m_place_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::placeSelected);
	connect(m_table_toggle, &QToolButton::toggled,
			this, &PlcNavigatorDockWidget::onTableVisibilityToggled);
	connect(m_columns_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::configureTreeColumns);
	connect(m_templates_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::editDisplayTemplates);
	connect(m_import_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::importIoList);
	connect(m_reports_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::showReports);
	connect(m_catalog_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::editCatalog);
	connect(m_settings_button, &QToolButton::clicked,
			this, &PlcNavigatorDockWidget::editSettings);

	restoreTreeColumnWidths();
	updateStatus();
	updateActionState();
}

PlcNavigatorDockWidget::~PlcNavigatorDockWidget()
{
	disconnectProject();
}

void PlcNavigatorDockWidget::setProject(QETProject *project)
{
	if (m_project == project) return;
	disconnectProject();
	m_project = project;
	connectProject(m_project);
	if (!isVisible()) {
		m_dirty = true;
		return;
	}
	scheduleReload();
}

QETProject *PlcNavigatorDockWidget::project() const
{
	return m_project.data();
}

PlcNavigatorFilter PlcNavigatorDockWidget::filter() const
{
	return m_filter_value;
}

QString PlcNavigatorDockWidget::statusText() const
{
	return m_status ? m_status->text() : QString();
}

void PlcNavigatorDockWidget::showEvent(QShowEvent *event)
{
	QDockWidget::showEvent(event);
	if (m_dirty) {
		m_dirty = false;
		reload();
	}
	resizeTreeColumns();
}

bool PlcNavigatorDockWidget::eventFilter(QObject *watched, QEvent *event)
{
	if (watched == m_tree && event->type() == QEvent::Resize)
		resizeTreeColumns();
	return QDockWidget::eventFilter(watched, event);
}

void PlcNavigatorDockWidget::setTreeColumnConfig(const PlcTreeColumnConfig &config)
{
	m_tree_columns = config;
	m_tree_columns.save();
	applyFilter();
	updateActionState();
}

void PlcNavigatorDockWidget::configureTreeColumns()
{
	PlcTreeColumnsDialog dialog(m_tree_columns, this);
	if (dialog.exec() == QDialog::Accepted)
		setTreeColumnConfig(dialog.config());
}

void PlcNavigatorDockWidget::editDisplayTemplates()
{
	PlcDisplayTemplateLibrary library;
	QStringList errors;
	library.reload(&errors);

	PlcDisplayModule sample_module;
	PlcDisplayRack sample_rack;
	if (m_project) {
		const PlcManager &manager = m_project->plcManager();
		const QUuid selected_module = contextModuleUuid();
		const PlcStation *sample_station = nullptr;
		const PlcDevice *sample_device = nullptr;
		const PlcModule *sample_model_module = nullptr;
		for (const PlcStation &station : manager.stations) {
			for (const PlcDevice &device : station.devices) {
				for (const PlcModule &module : device.modules) {
					if (!sample_station
							|| (!selected_module.isNull()
								&& module.uuid == selected_module
								&& sample_model_module
								&& sample_model_module->uuid != selected_module)) {
						sample_station = &station;
						sample_device = &device;
						sample_model_module = &module;
					}
				}
			}
		}
		if (sample_station && sample_device) {
			sample_rack = PlcDisplayRenderer::rackFromModel(
						*sample_station, *sample_device);
			if (sample_model_module)
				sample_module = PlcDisplayRenderer::fromModel(
							*sample_station, *sample_device, *sample_model_module);
		}
	}
	PlcDisplayTemplateLibraryDialog dialog(
				&library, sample_module, sample_rack, this);
	dialog.exec();
}

void PlcNavigatorDockWidget::placeSelected()
{
	if (!m_project)
		return;
	const QUuid uuid = selectedModelUuid();
	if (uuid.isNull())
		return;
	PlcPlacementDialog dialog(m_project, uuid, this);
	if (dialog.exec() != QDialog::Accepted)
		return;
	Diagram *target = dialog.folio();
	if (!target)
		return;
	if (!target->isLoaded())
		m_project->buildFolioToShow(target);
	QString error;
	const QUuid placement_uuid = PlcEditService::placeDisplay(
				m_project, uuid, dialog.displayTemplate(), target,
				dialog.position(), &error);
	if (placement_uuid.isNull()) {
		QMessageBox::warning(this, tr("Place PLC display"), error);
		return;
	}
	afterChange(uuid);
	jumpToModelObject(uuid);
}

void PlcNavigatorDockWidget::distributeChannels()
{
	if (!m_project)
		return;
	const QUuid module_uuid = contextModuleUuid();
	if (module_uuid.isNull()) {
		QMessageBox::information(this, tr("Distribute channels"),
								 tr("Select a module or channel first."));
		return;
	}
	QList<QUuid> preselected;
	if (selectedKind() == SelectedKind::Channel) {
		preselected = selectedChannelUuids();
		const QUuid selected = selectedModelUuid();
		if (!selected.isNull() && !preselected.contains(selected))
			preselected << selected;
	}
	PlcDistributeDialog dialog(m_project, module_uuid, preselected, this);
	if (dialog.exec() != QDialog::Accepted)
		return;
	Diagram *target = dialog.folio();
	if (!target)
		return;
	if (!target->isLoaded())
		m_project->buildFolioToShow(target);
	const QList<QUuid> channels = dialog.selectedChannelUuids();
	QString error;
	const QList<QUuid> placements = PlcEditService::placeChannelSequence(
				m_project, module_uuid, channels, dialog.displayTemplate(),
				target, dialog.startPosition(), dialog.columns(),
				dialog.spacing(), &error);
	if (placements.isEmpty()) {
		QMessageBox::warning(this, tr("Distribute channels"), error);
		return;
	}
	afterChange(channels.first());
	jumpToModelObject(channels.first());
}

void PlcNavigatorDockWidget::exportSelectedElmt()
{
	if (!m_project)
		return;
	const QUuid uuid = selectedModelUuid();
	if (uuid.isNull())
		return;
	const PlcManager &manager = m_project->plcManager();
	QString kind;
	QString name;
	if (const PlcChannel *channel = manager.channel(uuid)) {
		kind = QStringLiteral("channel_exploded");
		name = !channel->tag.trimmed().isEmpty() ? channel->tag.trimmed()
				: !channel->address.trimmed().isEmpty() ? channel->address.trimmed()
				: tr("channel_%1").arg(channel->number);
	} else if (const PlcModule *module = manager.module(uuid)) {
		kind = QStringLiteral("module_card");
		name = !module->name.trimmed().isEmpty() ? module->name.trimmed()
				: module->type.trimmed();
	} else if (const PlcDevice *device = manager.device(uuid)) {
		kind = QStringLiteral("rack_overview");
		name = device->effectiveLabel().trimmed();
		if (name.isEmpty())
			name = device->name.trimmed();
	} else if (const PlcStation *station = manager.station(uuid)) {
		kind = QStringLiteral("summary");
		name = station->name.trimmed();
	} else {
		return;
	}
	const PlcDisplayTemplate display_template =
			PlcDisplayTemplate::builtInTemplate(kind);
	if (display_template.isNull())
		return;
	QString suggestion = name;
	suggestion.replace(QRegularExpression(QStringLiteral("[^\\w.-]+")),
					   QStringLiteral("_"));
	if (suggestion.isEmpty())
		suggestion = kind;
	suggestion += QStringLiteral(".elmt");
	QString path = QFileDialog::getSaveFileName(
				this, tr("Export PLC display as .elmt"), suggestion,
				tr("QElectroTech element (*.elmt)"));
	if (path.isEmpty())
		return;
	if (!path.endsWith(QStringLiteral(".elmt"), Qt::CaseInsensitive))
		path += QStringLiteral(".elmt");
	QString error;
	const QDomElement exported = PlcDisplayRenderer::exportModelElmt(
				manager, uuid, kind, display_template, path, QUuid(), &error);
	if (exported.isNull())
		QMessageBox::warning(this, tr("Export PLC display"), error);
}

void PlcNavigatorDockWidget::autoAddressSelected()
{
	if (!m_project)
		return;
	const SelectedKind kind = selectedKind();
	const QUuid selected = selectedModelUuid();
	QList<QUuid> channels;
	const PlcManager &manager = m_project->plcManager();
	if (kind == SelectedKind::Channel) {
		channels = selectedChannelUuids();
		if (!selected.isNull() && !channels.contains(selected))
			channels.prepend(selected);
	} else if (kind == SelectedKind::Module) {
		if (const PlcModule *module = manager.module(selected))
			for (const PlcChannel &channel : module->channels)
				channels << channel.uuid;
	} else if (kind == SelectedKind::Device) {
		if (const PlcDevice *device = manager.device(selected))
			for (const PlcModule &module : device->modules)
				for (const PlcChannel &channel : module.channels)
					channels << channel.uuid;
	} else if (kind == SelectedKind::Station) {
		if (const PlcStation *station = manager.station(selected))
			for (const PlcDevice &device : station->devices)
				for (const PlcModule &module : device.modules)
					for (const PlcChannel &channel : module.channels)
						channels << channel.uuid;
	}
	if (channels.isEmpty()) {
		QMessageBox::information(this, tr("Auto-address channels"),
								 tr("Select a station, device, module or channel first."));
		return;
	}
	PlcAddressingDialog dialog(m_project, channels, this);
	if (dialog.exec() != QDialog::Accepted)
		return;
	const QUuid select_uuid = channels.first();
	afterChange(select_uuid);
}

void PlcNavigatorDockWidget::showReports()
{
	if (!m_project)
		return;
	auto *dialog = new PlcReportsDialog(m_project, this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	dialog->show();
}

void PlcNavigatorDockWidget::editMarshalling()
{
	if (!m_project)
		return;
	QList<QUuid> channels = selectedChannelUuids();
	QUuid channel_uuid = channels.isEmpty() ? selectedModelUuid() : channels.first();
	if (channel_uuid.isNull() || !m_project->plcManager().channel(channel_uuid))
		return;
	auto *dialog = new PlcMarshallingDialog(m_project, channel_uuid,
											 m_selected_drawing_element, this);
	dialog->setAttribute(Qt::WA_DeleteOnClose);
	dialog->show();
}

void PlcNavigatorDockWidget::editCatalog()
{
	PlcCatalogDialog dialog(this);
	dialog.exec();
}

void PlcNavigatorDockWidget::editSettings()
{
	PlcSettingsDialog dialog(m_project, this);
	if (dialog.exec() == QDialog::Accepted && m_project)
		reload();
}

void PlcNavigatorDockWidget::importIoList()
{
	if (!m_project)
		return;
	const QString path = QFileDialog::getOpenFileName(
				this, tr("Import I/O list"), PlcIoImport::lastDirectory(),
				tr("I/O lists (*.csv *.xlsx *.aml *.amlx *.l5x *.l5k *.xti *.xml *.esi);;"
				   "CSV files (*.csv);;Excel workbooks (*.xlsx);;"
				   "AutomationML (*.aml *.amlx);;"
				   "Rockwell Studio 5000 (*.l5x *.l5k);;"
				   "TwinCAT / EtherCAT (*.xti *.xml *.esi)"));
	if (path.isEmpty())
		return;
	PlcIoImportDialog dialog(m_project, path, this);
	if (dialog.exec() != QDialog::Accepted)
		return;
	afterChange(QUuid());
}

void PlcNavigatorDockWidget::restoreTreeColumnWidths()
{
	QSettings settings;
	const QVariantList values = settings.value(
				QStringLiteral("plc_navigator/tree/column_widths")).toList();
	QList<int> widths;
	if (values.size() == 3) {
		for (const QVariant &value : values)
			widths << value.toInt();
	}
	if (widths.size() != 3 || widths.at(0) <= 0 || widths.at(1) <= 0
			|| widths.at(2) <= 0)
		widths = {220, 300, 100};
	m_tree_column_widths = widths;
}

void PlcNavigatorDockWidget::saveTreeColumnWidths()
{
	if (m_tree_column_widths.size() != 3) return;
	QVariantList values;
	for (const int width : std::as_const(m_tree_column_widths))
		values << width;
	QSettings settings;
	settings.setValue(QStringLiteral("plc_navigator/tree/column_widths"), values);
	settings.sync();
}

void PlcNavigatorDockWidget::resizeTreeColumns()
{
	if (!m_tree || !m_tree->isVisible()) return;
	const int available = m_tree->viewport()->width();
	if (available <= 0) return;
	const QList<int> widths =
			PlcTreeColumnConfig::fitWidths(m_tree_column_widths, available);
	if (widths.size() != 3) return;
	const bool previous = m_adjusting_tree_columns;
	m_adjusting_tree_columns = true;
	QHeaderView *header = m_tree->header();
	for (int column = 0 ; column < 3 ; ++column)
		header->resizeSection(column, widths.at(column));
	m_adjusting_tree_columns = previous;
}

void PlcNavigatorDockWidget::restoreTableColumnState()
{
	if (!m_table || !m_table->horizontalHeader()) return;
	const int count = m_table->columnCount();
	QHeaderView *header = m_table->horizontalHeader();
	QSettings settings;
	const QVariantList saved_order = settings.value(
				QStringLiteral("plc_navigator/channel_table/column_order")).toList();
	const QList<int> defaults{80, 85, 75, 70, 75, 130, 110, 110, 85, 95, 110, 95};
	QList<int> order;
	QSet<int> seen;
	if (saved_order.size() == count || saved_order.size() == count - 1) {
		const int saved_count = saved_order.size();
		for (const QVariant &value : saved_order) {
			const int index = value.toInt();
			if (index < 0 || index >= saved_count || seen.contains(index)) {
				order.clear();
				break;
			}
			seen.insert(index);
			order << index;
		}
		if (order.size() == count - 1)
			order << count - 1;
	}
	if (order.size() != count) {
		order.clear();
		for (int i = 0 ; i < count ; ++i)
			order << i;
	}
	const QVariantList saved_widths = settings.value(
				QStringLiteral("plc_navigator/channel_table/column_widths")).toList();
	QList<int> widths;
	if (saved_widths.size() == count || saved_widths.size() == count - 1) {
		for (const QVariant &value : saved_widths) {
			const int width = value.toInt();
			if (width <= 0) {
				widths.clear();
				break;
			}
			widths << width;
		}
		if (widths.size() == count - 1)
			widths << defaults.value(count - 1, 95);
	}
	if (widths.size() != count) {
		widths.clear();
		for (int i = 0 ; i < count ; ++i)
			widths << defaults.value(i, 100);
	}

	const bool previous = m_restoring_table_columns;
	m_restoring_table_columns = true;
	for (int visual = 0 ; visual < count ; ++visual) {
		const int wanted = order.at(visual);
		const int current = header->visualIndex(wanted);
		if (current != visual)
			header->moveSection(current, visual);
	}
	for (int logical = 0 ; logical < count ; ++logical)
		header->resizeSection(logical, widths.at(logical));
	m_restoring_table_columns = previous;
}

void PlcNavigatorDockWidget::saveTableColumnState()
{
	if (!m_table || !m_table->horizontalHeader()) return;
	if (m_restoring_table_columns) return;
	const int count = m_table->columnCount();
	QHeaderView *header = m_table->horizontalHeader();
	QVariantList order;
	QVariantList widths;
	for (int visual = 0 ; visual < count ; ++visual)
		order << header->logicalIndex(visual);
	for (int logical = 0 ; logical < count ; ++logical)
		widths << header->sectionSize(logical);
	QSettings settings;
	settings.setValue(QStringLiteral("plc_navigator/channel_table/column_order"), order);
	settings.setValue(QStringLiteral("plc_navigator/channel_table/column_widths"), widths);
	settings.sync();
}

void PlcNavigatorDockWidget::connectProject(QETProject *project)
{
	if (!project) return;
	m_connections.append(connect(project, &QETProject::plcManagerChanged,
								 this, &PlcNavigatorDockWidget::scheduleReload));
	m_connections.append(connect(project, &QETProject::diagramAdded,
								 this, [this](QETProject *, Diagram *diagram) {
		if (diagram)
			connectDiagram(diagram);
		scheduleReload();
	}));
	m_connections.append(connect(project, &QETProject::diagramRemoved,
								 this, [this](QETProject *, Diagram *) {
		scheduleReload();
	}));
	for (Diagram *diagram : project->diagrams())
		connectDiagram(diagram);
}

void PlcNavigatorDockWidget::disconnectProject()
{
	for (const QMetaObject::Connection &connection : m_connections)
		disconnect(connection);
	m_connections.clear();
}

void PlcNavigatorDockWidget::connectDiagram(Diagram *diagram)
{
	if (!diagram) return;
	m_connections.append(connect(diagram, &QGraphicsScene::selectionChanged,
								 this, &PlcNavigatorDockWidget::onDiagramSelectionChanged));
}

void PlcNavigatorDockWidget::scheduleReload()
{
	if (!isVisible()) {
		m_dirty = true;
		return;
	}
	if (m_debounce_timer)
		m_debounce_timer->start();
}

void PlcNavigatorDockWidget::reload()
{
	m_dirty = false;
	if (m_debounce_timer)
		m_debounce_timer->stop();
	const QUuid previous = selectedModelUuid();
	if (!m_project) {
		m_query = PlcNavigatorQuery();
		rebuildView(QUuid());
		updateActionState();
		return;
	}
	m_query = PlcNavigatorQuery(m_project->plcManager());
	rebuildView(previous);
	updateActionState();
}

void PlcNavigatorDockWidget::rebuildView(const QUuid &previous_uuid)
{
	if (m_tree) {
		m_items.clear();
		m_tree->clear();
	}
	const QList<PlcNavigatorChannelInfo> visible_all =
			m_query.channels(m_filter_value, m_search ? m_search->text() : QString(),
							 QUuid());
	rebuildTree(visible_all);
	bool selected = false;
	if (m_query.containsModelObject(previous_uuid))
		selected = selectModelObject(previous_uuid, false);
	if (!selected) {
		const bool previous = m_syncing_selection;
		m_syncing_selection = true;
		m_tree->clearSelection();
		m_tree->setCurrentItem(nullptr);
		m_syncing_selection = previous;
		populateTable();
	}
}

void PlcNavigatorDockWidget::rebuildTree(
		const QList<PlcNavigatorChannelInfo> &visible_rows)
{
	if (!m_project) return;
	const PlcManager &manager = m_project->plcManager();
	const bool filtering = m_filter_value != PlcNavigatorFilter::All
			|| (m_search && !m_search->text().trimmed().isEmpty());
	QSet<QUuid> visible_stations;
	QSet<QUuid> visible_devices;
	QSet<QUuid> visible_modules;
	QHash<QUuid, QList<PlcNavigatorChannelInfo>> module_rows;
	for (const PlcNavigatorChannelInfo &row : visible_rows) {
		visible_stations.insert(row.station_uuid);
		visible_devices.insert(row.device_uuid);
		visible_modules.insert(row.module_uuid);
		module_rows[row.module_uuid].append(row);
	}

	QHash<QUuid, int> station_warnings;
	QHash<QUuid, int> device_warnings;
	QHash<QUuid, int> module_warnings;
	for (const PlcNavigatorChannelInfo &row : m_query.allChannels()) {
		const int count = row.issue_kinds.size();
		if (!count) continue;
		station_warnings[row.station_uuid] += count;
		device_warnings[row.device_uuid] += count;
		module_warnings[row.module_uuid] += count;
	}

	const QIcon warning_icon = style()->standardIcon(QStyle::SP_MessageBoxWarning);
	const auto set_warning = [&warning_icon](QTreeWidgetItem *item, int count) {
		item->setData(0, WarningCountRole, count);
		if (count > 0) {
			item->setIcon(0, warning_icon);
			item->setText(2, count == 1 ? tr("1 warning")
										: tr("%1 warnings").arg(count));
		}
	};

	for (const PlcStation &station : manager.stations) {
		if (filtering && !visible_stations.contains(station.uuid))
			continue;
		auto *station_item = new QTreeWidgetItem(m_tree);
		PlcTreeFieldContext station_context;
		station_context.station = &station;
		station_item->setText(0, formatTreeColumn(
								  PlcTreeNodeKind::Station, false, station_context,
								  tr("(unnamed station)")));
		station_item->setText(1, formatTreeColumn(
								  PlcTreeNodeKind::Station, true, station_context));
		station_item->setData(0, NodeTypeRole, StationNode);
		station_item->setData(0, ObjectUuidRole, station.uuid.toString());
		set_warning(station_item, station_warnings.value(station.uuid));
		const QString station_tip = stationTooltip(
					station, station_warnings.value(station.uuid));
		for (int column = 0 ; column < 3 ; ++column)
			station_item->setToolTip(column, station_tip);
		m_items.insert(station.uuid, station_item);

		for (const PlcDevice &device : station.devices) {
			if (filtering && !visible_devices.contains(device.uuid))
				continue;
			auto *device_item = new QTreeWidgetItem(station_item);
			PlcTreeFieldContext device_context;
			device_context.station = &station;
			device_context.device = &device;
			device_item->setText(0, formatTreeColumn(
									 PlcTreeNodeKind::Device, false, device_context,
									 tr("(unnamed device)")));
			device_item->setText(1, formatTreeColumn(
									 PlcTreeNodeKind::Device, true, device_context));
			device_item->setData(0, NodeTypeRole, DeviceNode);
			device_item->setData(0, ObjectUuidRole, device.uuid.toString());
			set_warning(device_item, device_warnings.value(device.uuid));
			const QString device_tip = deviceTooltip(
						station, device, device_warnings.value(device.uuid));
			for (int column = 0 ; column < 3 ; ++column)
				device_item->setToolTip(column, device_tip);
			m_items.insert(device.uuid, device_item);

			for (const PlcModule &module : device.modules) {
				if (filtering && !visible_modules.contains(module.uuid))
					continue;
				auto *module_item = new QTreeWidgetItem(device_item);
				PlcTreeFieldContext module_context;
				module_context.station = &station;
				module_context.device = &device;
				module_context.module = &module;
				module_item->setText(0, formatTreeColumn(
										 PlcTreeNodeKind::Module, false, module_context,
										 tr("(unnamed module)")));
				module_item->setText(1, formatTreeColumn(
										 PlcTreeNodeKind::Module, true, module_context));
				module_item->setData(0, NodeTypeRole, ModuleNode);
				module_item->setData(0, ObjectUuidRole, module.uuid.toString());
				set_warning(module_item, module_warnings.value(module.uuid));
				const QString module_tip = moduleTooltip(
							station, module, module_warnings.value(module.uuid));
				for (int column = 0 ; column < 3 ; ++column)
					module_item->setToolTip(column, module_tip);
				m_items.insert(module.uuid, module_item);

				const QList<PlcNavigatorChannelInfo> rows = module_rows.value(module.uuid);
				for (const PlcNavigatorChannelInfo &row : rows) {
					auto *channel_item = new QTreeWidgetItem(module_item);
					PlcTreeFieldContext channel_context;
					channel_context.station = &station;
					channel_context.device = &device;
					channel_context.module = &module;
					channel_context.channel = &row;
					channel_item->setText(0, formatTreeColumn(
											  PlcTreeNodeKind::Channel, false,
											  channel_context,
											  tr("Channel %1").arg(row.channel.number)));
					channel_item->setText(1, formatTreeColumn(
											  PlcTreeNodeKind::Channel, true,
											  channel_context));
					channel_item->setData(0, NodeTypeRole, ChannelNode);
					channel_item->setData(0, ObjectUuidRole, row.channel_uuid.toString());
					set_warning(channel_item, row.issue_kinds.size());
					const QString channel_tip = channelTooltip(row);
					for (int column = 0 ; column < 3 ; ++column)
						channel_item->setToolTip(column, channel_tip);
					m_items.insert(row.channel_uuid, channel_item);
				}
			}
		}
	}
	m_tree->expandToDepth(filtering ? 2 : 1);
}

void PlcNavigatorDockWidget::populateTable()
{
	if (!m_project || !m_table) return;
	const QUuid scope = tableScopeUuid();
	const QList<PlcNavigatorChannelInfo> rows =
			m_query.channels(m_filter_value, m_search->text(), scope);
	const bool previous = m_syncing_selection;
	m_syncing_selection = true;
	m_table->setRowCount(0);
	m_table->setRowCount(rows.size());
	for (int row = 0 ; row < rows.size() ; ++row) {
		const PlcNavigatorChannelInfo &info = rows.at(row);
		const PlcChannel &channel = info.channel;
		const QStringList texts{
			channel.tag,
			channel.address,
			channel.io_type,
			channel.signal_kind,
			channel.data_type,
			channel.function_text,
			channel.comment,
			info.module_name,
			info.device_name,
			info.station_name,
			issueListText(info.issue_kinds),
			info.terminal};
		const QString tip = channelTooltip(info);
		for (int column = 0 ; column < texts.size() ; ++column) {
			auto *item = new QTableWidgetItem(texts.at(column));
			if (column == 0)
				item->setData(Qt::UserRole, info.channel_uuid.toString());
			item->setToolTip(tip);
			m_table->setItem(row, column, item);
		}
	}
	m_table->clearSelection();
	m_syncing_selection = previous;
	m_visible_channels = rows.size();
	updateStatus();
}

void PlcNavigatorDockWidget::updateStatus()
{
	if (!m_status) return;
	if (!m_project) {
		m_status->setText(tr("No project"));
		m_status->setToolTip(QString());
		return;
	}
	const PlcManager &manager = m_project->plcManager();
	if (manager.isEmpty()) {
		m_status->setText(tr("No PLC data in this project"));
		m_status->setToolTip(QString());
		return;
	}
	int devices = 0;
	int modules = 0;
	for (const PlcStation &station : manager.stations) {
		devices += station.devices.size();
		for (const PlcDevice &device : station.devices)
			modules += device.modules.size();
	}
	const int all_channels = m_query.allChannels().size();
	QString text = tr("Stations: %1, devices: %2, modules: %3, channels: %4")
			.arg(manager.stations.size()).arg(devices).arg(modules).arg(all_channels);
	if (m_visible_channels != all_channels
			|| m_filter_value != PlcNavigatorFilter::All
			|| (m_search && !m_search->text().trimmed().isEmpty())) {
		text += QStringLiteral(" - ")
				+ tr("shown: %1").arg(m_visible_channels);
	}
	if (m_query.warningCount() > 0) {
		text += QStringLiteral(" - ")
				+ (m_query.warningCount() == 1
				   ? tr("1 warning") : tr("%1 warnings").arg(m_query.warningCount()));
	}
	m_status->setText(text);
	fillStatusTooltip();
}

void PlcNavigatorDockWidget::fillStatusTooltip()
{
	if (!m_status) return;
	QStringList lines;
	for (const PlcNavigatorIssue &issue : m_query.issues())
		lines << issueTooltipText(issue);
	m_status->setToolTip(lines.join(QLatin1Char('\n')));
}

QString PlcNavigatorDockWidget::issueShortText(PlcNavigatorIssueKind kind) const
{
	switch (kind) {
		case PlcNavigatorIssueKind::MissingAddress:
			return tr("No address");
		case PlcNavigatorIssueKind::MissingTag:
			return tr("No tag");
		case PlcNavigatorIssueKind::DuplicateAddress:
			return tr("Duplicate address");
		case PlcNavigatorIssueKind::DuplicateTag:
			return tr("Duplicate tag");
		case PlcNavigatorIssueKind::DuplicateTagOtherOwner:
			return tr("Duplicate tag in another CPU");
		case PlcNavigatorIssueKind::OrphanPlacement:
			return tr("Orphaned placement");
	}
	return QString();
}

QString PlcNavigatorDockWidget::issueTooltipText(const PlcNavigatorIssue &issue) const
{
	const QString kind = issueShortText(issue.kind);
	if (issue.kind == PlcNavigatorIssueKind::OrphanPlacement)
		return issue.detail.isEmpty()
				? kind : QStringLiteral("%1 (%2)").arg(kind, issue.detail);
	if (!issue.detail.isEmpty())
		return QStringLiteral("%1: %2").arg(kind, issue.detail);
	return QStringLiteral("%1: %2").arg(
				tr("Channel %1").arg(issue.channel_number), kind);
}

QString PlcNavigatorDockWidget::issueListText(
		const QSet<PlcNavigatorIssueKind> &kinds) const
{
	if (kinds.isEmpty()) return QString();
	QStringList texts;
	for (const PlcNavigatorIssueKind kind : {
			 PlcNavigatorIssueKind::MissingAddress,
			 PlcNavigatorIssueKind::MissingTag,
			 PlcNavigatorIssueKind::DuplicateAddress,
			 PlcNavigatorIssueKind::DuplicateTag,
			 PlcNavigatorIssueKind::DuplicateTagOtherOwner,
			 PlcNavigatorIssueKind::OrphanPlacement}) {
		if (kinds.contains(kind))
			texts << issueShortText(kind);
	}
	return texts.join(QStringLiteral(", "));
}

QString PlcNavigatorDockWidget::tooltipTable(
		const QList<QPair<QString, QString>> &rows) const
{
	QString html = QStringLiteral(
				"<table cellspacing=\"0\" cellpadding=\"2\">");
	for (const auto &row : rows) {
		if (row.second.isEmpty()) continue;
		html += QStringLiteral(
					"<tr><td style=\"padding-right: 12px; white-space: nowrap;\">"
					"%1:</td><td>%2</td></tr>")
				.arg(row.first.toHtmlEscaped(), row.second.toHtmlEscaped());
	}
	html += QStringLiteral("</table>");
	return html;
}

QString PlcNavigatorDockWidget::formatTreeColumn(
		PlcTreeNodeKind kind, bool details,
		const PlcTreeFieldContext &context,
		const QString &fallback) const
{
	QStringList values;
	for (const PlcTreeField field : m_tree_columns.fields(kind, details)) {
		const QString value = PlcTreeColumnConfig::fieldValue(kind, field, context);
		if (value.trimmed().isEmpty())
			continue;
		values << value;
	}
	const QString text = values.join(QStringLiteral(" / "));
	return text.isEmpty() ? fallback : text;
}

QString PlcNavigatorDockWidget::stationTooltip(const PlcStation &station,
											   int warning_count) const
{
	QList<QPair<QString, QString>> rows;
	rows << qMakePair(tr("Name"), displayName(station.name, tr("(unnamed station)")));
	if (!station.plant.isEmpty())
		rows << qMakePair(tr("Plant"), station.plant);
	if (!station.location.isEmpty())
		rows << qMakePair(tr("Location"), station.location);
	if (!station.higher_plant.isEmpty())
		rows << qMakePair(tr("Higher plant"), station.higher_plant);
	if (!station.higher_location.isEmpty())
		rows << qMakePair(tr("Higher location"), station.higher_location);
	if (!station.comment.isEmpty())
		rows << qMakePair(tr("Comment"), station.comment);
	rows << qMakePair(tr("UUID"), station.uuid.toString());
	if (warning_count > 0)
		rows << qMakePair(tr("Warnings"), QString::number(warning_count));
	return tooltipTable(rows);
}

QString PlcNavigatorDockWidget::deviceTooltip(const PlcStation &station,
											  const PlcDevice &device,
											  int warning_count) const
{
	QList<QPair<QString, QString>> rows;
	if (!device.kind.isEmpty())
		rows << qMakePair(tr("Kind"), device.kind);
	rows << qMakePair(tr("Name"), displayName(device.name, tr("(unnamed device)")));
	rows << qMakePair(tr("BMK"),
					  displayName(device.effectiveLabel(), tr("(unnamed device)")));
	const QString reference = device.referenceDesignation(station);
	if (!reference.isEmpty())
		rows << qMakePair(tr("Reference designation"), reference);
	if (!device.manufacturer.isEmpty())
		rows << qMakePair(tr("Manufacturer"), device.manufacturer);
	if (!device.type.isEmpty())
		rows << qMakePair(tr("Type"), device.type);
	const QString device_terminals = terminalSummary(device.terminals);
	if (!device_terminals.isEmpty())
		rows << qMakePair(tr("Terminals"), device_terminals);
	if (!device.order_number.isEmpty())
		rows << qMakePair(tr("Order number"), device.order_number);
	if (!device.address_owner_uuid.isNull()) {
		QString owner = device.address_owner_uuid.toString();
		if (m_project) {
			if (const PlcDevice *device_owner =
					m_project->plcManager().device(device.address_owner_uuid))
				owner = QStringLiteral("%1 (%2)")
						.arg(displayName(device_owner->name,
										 tr("(unnamed device)")), owner);
		}
		rows << qMakePair(tr("Address owner"), owner);
	}
	if (!device.parent_uuid.isNull()) {
		QString parent = device.parent_uuid.toString();
		if (m_project) {
			if (const PlcDevice *parent_device =
					m_project->plcManager().device(device.parent_uuid))
				parent = QStringLiteral("%1 (%2)")
						.arg(displayName(parent_device->name,
										 tr("(unnamed device)")), parent);
		}
		rows << qMakePair(tr("Parent device"), parent);
	}
	if (!device.comment.isEmpty())
		rows << qMakePair(tr("Comment"), device.comment);
	rows << qMakePair(tr("UUID"), device.uuid.toString());
	if (warning_count > 0)
		rows << qMakePair(tr("Warnings"), QString::number(warning_count));
	return tooltipTable(rows);
}

QString PlcNavigatorDockWidget::moduleTooltip(const PlcStation &station,
											  const PlcModule &module,
											  int warning_count) const
{
	QList<QPair<QString, QString>> rows;
	rows << qMakePair(tr("Name"), displayName(module.name, tr("(unnamed module)")));
	if (!module.label.trimmed().isEmpty()) {
		rows << qMakePair(tr("BMK"), module.label);
		const QString reference = module.referenceDesignation(station);
		if (!reference.isEmpty())
			rows << qMakePair(tr("Reference designation"), reference);
	}
	if (!module.position.isEmpty())
		rows << qMakePair(tr("Position"), module.position);
	const QString module_terminals = terminalSummary(module.terminals);
	if (!module_terminals.isEmpty())
		rows << qMakePair(tr("Terminals"), module_terminals);
	if (!module.manufacturer.isEmpty())
		rows << qMakePair(tr("Manufacturer"), module.manufacturer);
	if (!module.type.isEmpty())
		rows << qMakePair(tr("Type"), module.type);
	if (!module.order_number.isEmpty())
		rows << qMakePair(tr("Order number"), module.order_number);
	if (!module.comment.isEmpty())
		rows << qMakePair(tr("Comment"), module.comment);
	if (!module.catalog_name.isEmpty())
		rows << qMakePair(tr("Catalog"), module.catalog_name);
	if (module.catalog_version)
		rows << qMakePair(tr("Catalog version"),
						  QString::number(*module.catalog_version));
	if (!module.catalog_uuid.isNull())
		rows << qMakePair(tr("Catalog UUID"), module.catalog_uuid.toString());
	if (!module.catalog_module_uuid.isNull())
		rows << qMakePair(tr("Catalog module UUID"),
						  module.catalog_module_uuid.toString());
	rows << qMakePair(tr("UUID"), module.uuid.toString());
	if (warning_count > 0)
		rows << qMakePair(tr("Warnings"), QString::number(warning_count));
	return tooltipTable(rows);
}

QString PlcNavigatorDockWidget::channelTooltip(
		const PlcNavigatorChannelInfo &info) const
{
	const PlcChannel &channel = info.channel;
	QList<QPair<QString, QString>> rows;
	rows << qMakePair(tr("Number"), QString::number(channel.number));
	if (!channel.tag.isEmpty())
		rows << qMakePair(tr("Tag"), channel.tag);
	if (!channel.address.isEmpty())
		rows << qMakePair(tr("Address"), channel.address);
	if (!channel.io_type.isEmpty())
		rows << qMakePair(tr("Direction"), channel.io_type);
	if (!channel.signal_kind.isEmpty())
		rows << qMakePair(tr("Signal"), channel.signal_kind);
	if (!channel.data_type.isEmpty())
		rows << qMakePair(tr("Data type"), channel.data_type);
	if (channel.address_offset)
		rows << qMakePair(tr("Address offset"),
						  QString::number(*channel.address_offset));
	if (channel.address_length)
		rows << qMakePair(tr("Address length"),
						  QString::number(*channel.address_length));
	if (!channel.function_text.isEmpty())
		rows << qMakePair(tr("Function"), channel.function_text);
	if (!channel.comment.isEmpty())
		rows << qMakePair(tr("Comment"), channel.comment);
	if (!channel.scale_min.isEmpty())
		rows << qMakePair(tr("Scale minimum"), channel.scale_min);
	if (!channel.scale_max.isEmpty())
		rows << qMakePair(tr("Scale maximum"), channel.scale_max);
	if (!channel.scale_offset.isEmpty())
		rows << qMakePair(tr("Scale offset"), channel.scale_offset);
	if (!channel.scale_factor.isEmpty())
		rows << qMakePair(tr("Scale factor"), channel.scale_factor);
	if (!channel.unit.isEmpty())
		rows << qMakePair(tr("Unit"), channel.unit);
	if (!channel.status.isEmpty())
		rows << qMakePair(tr("Status"), channel.status);
	if (!info.terminal.isEmpty())
		rows << qMakePair(tr("Terminal"), info.terminal);
	rows << qMakePair(tr("Module"), displayName(info.module_name,
												tr("(unnamed module)")));
	if (!info.module_position.isEmpty())
		rows << qMakePair(tr("Module position"), info.module_position);
	rows << qMakePair(tr("Device"), displayName(info.device_name,
												tr("(unnamed device)")));
	rows << qMakePair(tr("Station"), displayName(info.station_name,
												 tr("(unnamed station)")));
	const QString device_bmk = info.device_label.trimmed().isEmpty()
			? info.device_name : info.device_label;
	if (!device_bmk.trimmed().isEmpty()) {
		rows << qMakePair(tr("BMK"), device_bmk);
		PlcStation station;
		station.plant = info.station_plant;
		station.location = info.station_location;
		station.higher_plant = info.station_higher_plant;
		station.higher_location = info.station_higher_location;
		const QString reference = station.referenceDesignation(device_bmk);
		if (!reference.isEmpty())
			rows << qMakePair(tr("Reference designation"), reference);
	}
	if (!info.station_plant.isEmpty())
		rows << qMakePair(tr("Plant"), info.station_plant);
	if (!info.station_location.isEmpty())
		rows << qMakePair(tr("Location"), info.station_location);
	rows << qMakePair(tr("UUID"), info.channel_uuid.toString());
	if (!info.issue_kinds.isEmpty())
		rows << qMakePair(tr("Warnings"), issueListText(info.issue_kinds));
	return tooltipTable(rows);
}

QTreeWidgetItem *PlcNavigatorDockWidget::treeItemFor(const QUuid &uuid) const
{
	return m_items.value(uuid, nullptr);
}

QUuid PlcNavigatorDockWidget::selectedTreeUuid() const
{
	if (!m_tree) return QUuid();
	QTreeWidgetItem *item = m_tree->currentItem();
	if (!item) {
		const QList<QTreeWidgetItem *> selected = m_tree->selectedItems();
		if (!selected.isEmpty())
			item = selected.first();
	}
	return item ? QUuid(item->data(0, ObjectUuidRole).toString()) : QUuid();
}

QUuid PlcNavigatorDockWidget::tableScopeUuid() const
{
	if (!m_tree) return QUuid();
	QTreeWidgetItem *item = m_tree->currentItem();
	if (!item) {
		const QList<QTreeWidgetItem *> selected = m_tree->selectedItems();
		if (!selected.isEmpty())
			item = selected.first();
	}
	if (!item) return QUuid();
	if (item->data(0, NodeTypeRole).toInt() == ChannelNode) {
		if (QTreeWidgetItem *module_item = item->parent())
			return QUuid(module_item->data(0, ObjectUuidRole).toString());
	}
	return QUuid(item->data(0, ObjectUuidRole).toString());
}

void PlcNavigatorDockWidget::selectTableRowForChannel(const QUuid &channel_uuid)
{
	if (!m_table || channel_uuid.isNull()) return;
	const bool previous = m_syncing_selection;
	m_syncing_selection = true;
	for (int row = 0 ; row < m_table->rowCount() ; ++row) {
		QTableWidgetItem *first = m_table->item(row, 0);
		if (first && QUuid(first->data(Qt::UserRole).toString()) == channel_uuid) {
			m_table->clearSelection();
			m_table->setCurrentCell(row, 0);
			m_table->selectRow(row);
			m_table->scrollToItem(first);
			break;
		}
	}
	m_syncing_selection = previous;
}

QUuid PlcNavigatorDockWidget::selectedModelUuid() const
{
	if (m_table) {
		const QList<QTableWidgetItem *> selected = m_table->selectedItems();
		if (!selected.isEmpty()) {
			const QTableWidgetItem *first = m_table->item(selected.first()->row(), 0);
			if (first) {
				const QUuid uuid(first->data(Qt::UserRole).toString());
				if (!uuid.isNull())
					return uuid;
			}
		}
	}
	return selectedTreeUuid();
}

void PlcNavigatorDockWidget::setSearchText(const QString &text)
{
	if (!m_search) return;
	if (m_search->text() == text)
		applyFilter();
	else
		m_search->setText(text);
}

void PlcNavigatorDockWidget::setFilter(PlcNavigatorFilter filter)
{
	if (!m_filter) return;
	const int index = m_filter->findData(int(filter));
	if (index < 0) return;
	if (m_filter->currentIndex() == index) {
		m_filter_value = filter;
		applyFilter();
	} else {
		m_filter->setCurrentIndex(index);
	}
}

void PlcNavigatorDockWidget::onSearchTextChanged(const QString &text)
{
	Q_UNUSED(text);
	applyFilter();
}

void PlcNavigatorDockWidget::onFilterChanged(int index)
{
	if (index < 0 || !m_filter) return;
	m_filter_value = static_cast<PlcNavigatorFilter>(m_filter->itemData(index).toInt());
	applyFilter();
}

void PlcNavigatorDockWidget::applyFilter()
{
	if (!m_project) return;
	const QUuid previous = selectedModelUuid();
	if (m_tree) {
		m_items.clear();
		m_tree->clear();
	}
	const QList<PlcNavigatorChannelInfo> visible_all =
			m_query.channels(m_filter_value, m_search->text(), QUuid());
	rebuildTree(visible_all);
	if (m_query.containsModelObject(previous)) {
		if (!selectModelObject(previous, false)) {
			const bool previous_guard = m_syncing_selection;
			m_syncing_selection = true;
			m_tree->clearSelection();
			m_tree->setCurrentItem(nullptr);
			m_syncing_selection = previous_guard;
			populateTable();
		}
	} else {
		const bool previous_guard = m_syncing_selection;
		m_syncing_selection = true;
		m_tree->clearSelection();
		m_tree->setCurrentItem(nullptr);
		m_syncing_selection = previous_guard;
		populateTable();
	}
	updateActionState();
}

void PlcNavigatorDockWidget::selectTreeItem(QTreeWidgetItem *item)
{
	if (!m_tree || !item) return;
	for (QTreeWidgetItem *parent = item->parent() ; parent ; parent = parent->parent())
		parent->setExpanded(true);
	m_tree->clearSelection();
	m_tree->setCurrentItem(item);
	item->setSelected(true);
	m_tree->scrollToItem(item);
}

bool PlcNavigatorDockWidget::selectModelObject(const QUuid &uuid, bool sync_to_drawing)
{
	if (!m_project || uuid.isNull() || !m_query.containsModelObject(uuid))
		return false;
	const PlcNavigatorChannelInfo *channel_info = nullptr;
	for (const PlcNavigatorChannelInfo &info : m_query.allChannels()) {
		if (info.channel_uuid == uuid) {
			channel_info = &info;
			break;
		}
	}
	const QUuid tree_uuid = channel_info ? channel_info->module_uuid : uuid;
	QTreeWidgetItem *item = treeItemFor(uuid);
	if (!item)
		item = treeItemFor(tree_uuid);
	if (!item) return false;

	const bool previous_guard = m_syncing_selection;
	m_syncing_selection = true;
	selectTreeItem(item);
	populateTable();
	if (channel_info)
		selectTableRowForChannel(uuid);
	m_syncing_selection = previous_guard;
	updateActionState();
	if (sync_to_drawing)
		syncSelectionToDrawing(uuid);
	emit modelObjectSelected(uuid);
	return true;
}

bool PlcNavigatorDockWidget::jumpToModelObject(const QUuid &uuid)
{
	if (!m_project || uuid.isNull()) return false;
	if (!syncSelectionToDrawing(uuid))
		return false;
	return true;
}

bool PlcNavigatorDockWidget::syncSelectionToDrawing(const QUuid &model_uuid)
{
	if (!m_project || model_uuid.isNull() || m_syncing_selection)
		return false;
	const PlcManager &manager = m_project->plcManager();
	QList<PlcPlacement> matching;
	for (const PlcPlacement &placement : manager.placements)
		if (placement.model_uuid == model_uuid)
			matching << placement;
	if (matching.isEmpty())
		return false;

	Diagram *chosen = nullptr;
	for (const PlcPlacement &placement : matching) {
		if (placement.folio_uuid.isNull()) continue;
		Diagram *diagram = m_project->diagramByUuid(placement.folio_uuid);
		if (!diagram) continue;
		if (!placement.element_uuid.isNull()) {
			m_project->buildFolioToShow(diagram);
			if (findElementInDiagram(diagram, placement.element_uuid)) {
				chosen = diagram;
				break;
			}
		}
	}
	if (!chosen) {
		for (const PlcPlacement &placement : matching) {
			if (placement.folio_uuid.isNull()) continue;
			Diagram *diagram = m_project->diagramByUuid(placement.folio_uuid);
			if (diagram) {
				chosen = diagram;
				break;
			}
		}
	}
	if (!chosen) return false;
	m_project->buildFolioToShow(chosen);
	QList<Element *> targets;
	for (const PlcPlacement &placement : matching) {
		if (placement.folio_uuid != chosen->uuid()
				|| placement.element_uuid.isNull())
			continue;
		Element *element = findElementInDiagram(chosen, placement.element_uuid);
		if (element && !targets.contains(element))
			targets << element;
	}

	const bool previous_guard = m_syncing_selection;
	m_syncing_selection = true;
	chosen->showMe();
	chosen->clearSelection();
	for (Element *element : std::as_const(targets))
		element->setSelected(true);
	m_syncing_selection = previous_guard;

	if (!targets.isEmpty() && !chosen->views().isEmpty()) {
		if (auto *view = qobject_cast<DiagramView *>(chosen->views().first())) {
			const QPointF center = targets.first()->sceneBoundingRect().center();
			QMetaObject::invokeMethod(view, [view, center]() {
				view->centerOn(center);
			}, Qt::QueuedConnection);
		}
	}
	return true;
}

QUuid PlcNavigatorDockWidget::modelUuidForElement(Element *element) const
{
	if (!element || !m_project) return QUuid();
	if (auto *bound = dynamic_cast<PlcBoundElement *>(element)) {
		const QUuid binding = bound->bindingUuid();
		if (m_query.containsModelObject(binding))
			return binding;
		for (const PlcPlacement &placement : m_project->plcManager().placements)
			if (placement.uuid == binding
					&& m_query.containsModelObject(placement.model_uuid))
				return placement.model_uuid;
	}
	for (const PlcPlacement &placement : m_project->plcManager().placements) {
		if (placement.element_uuid == element->uuid()
				&& m_query.containsModelObject(placement.model_uuid))
			return placement.model_uuid;
	}
	return QUuid();
}

Element *PlcNavigatorDockWidget::findElementInDiagram(Diagram *diagram,
													  const QUuid &uuid) const
{
	if (!diagram) return nullptr;
	for (Element *element : diagram->elements())
		if (element && element->uuid() == uuid)
			return element;
	return nullptr;
}

void PlcNavigatorDockWidget::onTreeSelectionChanged()
{
	if (m_syncing_selection) return;
	const QUuid uuid = selectedTreeUuid();
	QTreeWidgetItem *item = m_tree ? m_tree->currentItem() : nullptr;
	const bool channel_node = item
			&& item->data(0, NodeTypeRole).toInt() == ChannelNode;
	populateTable();
	if (channel_node)
		selectTableRowForChannel(uuid);
	updateActionState();
	if (!uuid.isNull()) {
		syncSelectionToDrawing(uuid);
		emit modelObjectSelected(uuid);
	}
}

void PlcNavigatorDockWidget::onTableSelectionChanged()
{
	if (m_syncing_selection) return;
	updateActionState();
	const QUuid uuid = selectedModelUuid();
	if (!uuid.isNull()) {
		syncSelectionToDrawing(uuid);
		emit modelObjectSelected(uuid);
	}
}

void PlcNavigatorDockWidget::onTreeItemDoubleClicked(QTreeWidgetItem *item, int)
{
	if (!item) return;
	const QUuid uuid(item->data(0, ObjectUuidRole).toString());
	if (!uuid.isNull())
		jumpToModelObject(uuid);
}

void PlcNavigatorDockWidget::onTableCellDoubleClicked(int row, int)
{
	QTableWidgetItem *first = m_table ? m_table->item(row, 0) : nullptr;
	if (!first) return;
	const QUuid uuid(first->data(Qt::UserRole).toString());
	if (!uuid.isNull())
		jumpToModelObject(uuid);
}

void PlcNavigatorDockWidget::onDiagramSelectionChanged()
{
	if (m_syncing_selection || !m_project) return;
	auto *diagram = qobject_cast<Diagram *>(sender());
	if (!diagram) return;
	m_selected_drawing_element = QUuid();
	for (QGraphicsItem *item : diagram->selectedItems()) {
		Element *element = qgraphicsitem_cast<Element *>(item);
		if (!element) continue;
		if (m_selected_drawing_element.isNull())
			m_selected_drawing_element = element->uuid();
		const QUuid model_uuid = modelUuidForElement(element);
		if (!model_uuid.isNull() && m_query.containsModelObject(model_uuid)) {
			selectModelObject(model_uuid, false);
			return;
		}
	}
}

PlcNavigatorDockWidget::SelectedKind PlcNavigatorDockWidget::selectedKind() const
{
	if (!m_project) return SelectedKind::None;
	const QUuid uuid = selectedModelUuid();
	if (uuid.isNull()) return SelectedKind::None;
	const PlcManager &manager = m_project->plcManager();
	for (const PlcStation &station : manager.stations) {
		if (station.uuid == uuid) return SelectedKind::Station;
		for (const PlcDevice &device : station.devices) {
			if (device.uuid == uuid) return SelectedKind::Device;
			for (const PlcModule &module : device.modules) {
				if (module.uuid == uuid) return SelectedKind::Module;
				for (const PlcChannel &channel : module.channels)
					if (channel.uuid == uuid) return SelectedKind::Channel;
			}
		}
	}
	return SelectedKind::None;
}

QUuid PlcNavigatorDockWidget::contextStationUuid(bool allow_single_fallback) const
{
	if (!m_project) return QUuid();
	const QUuid uuid = selectedModelUuid();
	const PlcManager &manager = m_project->plcManager();
	for (const PlcStation &station : manager.stations) {
		if (station.uuid == uuid) return station.uuid;
		for (const PlcDevice &device : station.devices) {
			if (device.uuid == uuid) return station.uuid;
			for (const PlcModule &module : device.modules) {
				if (module.uuid == uuid) return station.uuid;
				for (const PlcChannel &channel : module.channels)
					if (channel.uuid == uuid) return station.uuid;
			}
		}
	}
	if (allow_single_fallback && manager.stations.size() == 1)
		return manager.stations.first().uuid;
	return QUuid();
}

QUuid PlcNavigatorDockWidget::contextDeviceUuid() const
{
	if (!m_project) return QUuid();
	const QUuid uuid = selectedModelUuid();
	const PlcManager &manager = m_project->plcManager();
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			if (device.uuid == uuid) return device.uuid;
			for (const PlcModule &module : device.modules) {
				if (module.uuid == uuid) return device.uuid;
				for (const PlcChannel &channel : module.channels)
					if (channel.uuid == uuid) return device.uuid;
			}
		}
	}
	return QUuid();
}

QUuid PlcNavigatorDockWidget::contextModuleUuid() const
{
	if (!m_project) return QUuid();
	const QUuid uuid = selectedModelUuid();
	const PlcManager &manager = m_project->plcManager();
	for (const PlcStation &station : manager.stations)
		for (const PlcDevice &device : station.devices)
			for (const PlcModule &module : device.modules) {
				if (module.uuid == uuid) return module.uuid;
				for (const PlcChannel &channel : module.channels)
					if (channel.uuid == uuid) return module.uuid;
			}
	return QUuid();
}

QList<QUuid> PlcNavigatorDockWidget::selectedChannelUuids() const
{
	QSet<int> rows;
	if (m_table) {
		for (const QTableWidgetItem *item : m_table->selectedItems())
			if (item) rows.insert(item->row());
	}
	QList<int> sorted_rows(rows.cbegin(), rows.cend());
	std::sort(sorted_rows.begin(), sorted_rows.end());
	QList<QUuid> uuids;
	for (int row : sorted_rows) {
		const QTableWidgetItem *first = m_table->item(row, 0);
		if (!first) continue;
		const QUuid uuid(first->data(Qt::UserRole).toString());
		if (!uuid.isNull()) uuids << uuid;
	}
	return uuids;
}

void PlcNavigatorDockWidget::updateActionState()
{
	const bool has_selection = selectedKind() != SelectedKind::None;
	if (m_edit_button) m_edit_button->setEnabled(has_selection);
	if (m_duplicate_button) m_duplicate_button->setEnabled(has_selection);
	if (m_delete_button) m_delete_button->setEnabled(has_selection);
	if (m_place_button) m_place_button->setEnabled(has_selection);
	if (m_import_button) m_import_button->setEnabled(m_project != nullptr);
	if (m_reports_button) m_reports_button->setEnabled(m_project != nullptr);
}

void PlcNavigatorDockWidget::afterChange(const QUuid &select_uuid)
{
	reload();
	if (!select_uuid.isNull())
		selectModelObject(select_uuid, false);
}

QUuid PlcNavigatorDockWidget::chooseTarget(
		const QString &title, const QString &label,
		const QList<QPair<QUuid, QString>> &targets) const
{
	QStringList labels;
	for (const auto &target : targets)
		labels << target.second;
	if (labels.isEmpty()) return QUuid();
	bool ok = false;
	const QString chosen = QInputDialog::getItem(
				const_cast<PlcNavigatorDockWidget *>(this),
				title, label, labels, 0, false, &ok);
	if (!ok) return QUuid();
	const int index = labels.indexOf(chosen);
	return index >= 0 ? targets.at(index).first : QUuid();
}

void PlcNavigatorDockWidget::onAddMenuAboutToShow()
{
	if (!m_add_menu) return;
	m_add_menu->clear();
	m_add_menu->addAction(tr("Add station..."), this,
						  &PlcNavigatorDockWidget::addStation);
	QAction *device_action = m_add_menu->addAction(
				tr("Add device..."), this, &PlcNavigatorDockWidget::addDevice);
	device_action->setEnabled(!contextStationUuid(true).isNull());
	QAction *device_catalog_action = m_add_menu->addAction(
				tr("Add device from catalog..."), this,
				&PlcNavigatorDockWidget::addDeviceFromCatalog);
	device_catalog_action->setEnabled(!contextStationUuid(true).isNull());
	QAction *module_action = m_add_menu->addAction(
				tr("Add module..."), this, &PlcNavigatorDockWidget::addModule);
	module_action->setEnabled(!contextDeviceUuid().isNull());
	QAction *catalog_action = m_add_menu->addAction(
				tr("Add module from catalog..."), this,
				&PlcNavigatorDockWidget::addModuleFromCatalog);
	catalog_action->setEnabled(!contextDeviceUuid().isNull());
	QAction *channel_action = m_add_menu->addAction(
				tr("Add channel..."), this, &PlcNavigatorDockWidget::addChannel);
	channel_action->setEnabled(!contextModuleUuid().isNull());
	m_add_menu->addSeparator();
	m_add_menu->addAction(tr("Manage catalogs..."), this,
						  &PlcNavigatorDockWidget::editCatalog);
}

void PlcNavigatorDockWidget::addStation()
{
	if (!m_project) return;
	PlcStation station;
	station.name = PlcSettings::defaultStationName(m_project);
	PlcEditorDialog dialog(PlcEditorDialog::Kind::Station, this);
	dialog.setStation(station);
	if (dialog.exec() != QDialog::Accepted) return;
	const QUuid uuid = PlcEditService::addStation(m_project, dialog.station());
	if (!uuid.isNull())
		afterChange(uuid);
}

void PlcNavigatorDockWidget::addDevice()
{
	if (!m_project) return;
	const QUuid station_uuid = contextStationUuid(true);
	if (station_uuid.isNull()) {
		QMessageBox::information(this, tr("Add device"),
								 tr("Select or add a station first."));
		return;
	}
	PlcDevice device;
	device.kind = QStringLiteral("cpu");
	device.name = PlcSettings::defaultDeviceName(m_project);
	PlcEditorDialog dialog(PlcEditorDialog::Kind::Device, this);
	dialog.setDevice(device);
	if (dialog.exec() != QDialog::Accepted) return;
	const QUuid uuid = PlcEditService::addDevice(
				m_project, station_uuid, dialog.device());
	if (!uuid.isNull())
		afterChange(uuid);
}

void PlcNavigatorDockWidget::addDeviceFromCatalog()
{
	if (!m_project) return;
	const QUuid station_uuid = contextStationUuid(true);
	if (station_uuid.isNull()) {
		QMessageBox::information(this, tr("Add device from catalog"),
								 tr("Select or add a station first."));
		return;
	}
	PlcCatalogLibrary library;
	library.reload();
	QList<PlcCatalog> catalogs = library.catalogs();
	if (catalogs.isEmpty())
		catalogs << PlcCatalog::siemensS7Example();
	QStringList labels;
	QList<QPair<int, int>> choices;
	for (int c = 0 ; c < catalogs.size() ; ++c) {
		const PlcCatalog &catalog = catalogs.at(c);
		for (int d = 0 ; d < catalog.devices.size() ; ++d) {
			const PlcCatalogDevice &device = catalog.devices.at(d);
			labels << tr("%1 / %2 (%3)")
					  .arg(catalog.name, device.name, device.order_number);
			choices << qMakePair(c, d);
		}
	}
	if (labels.isEmpty()) return;
	bool ok = false;
	const QString chosen = QInputDialog::getItem(
				this, tr("Add device from catalog"), tr("Device:"),
				labels, 0, false, &ok);
	if (!ok) return;
	const int index = labels.indexOf(chosen);
	if (index < 0 || index >= choices.size()) return;
	const auto choice = choices.at(index);
	const PlcCatalog &catalog = catalogs.at(choice.first);
	const QUuid catalog_device_uuid = catalog.devices.at(choice.second).uuid;
	const QUuid uuid = PlcEditService::addDeviceFromCatalog(
				m_project, station_uuid, catalog, catalog_device_uuid);
	if (!uuid.isNull())
		afterChange(uuid);
}

void PlcNavigatorDockWidget::addModule()
{
	if (!m_project) return;
	const QUuid device_uuid = contextDeviceUuid();
	if (device_uuid.isNull()) {
		QMessageBox::information(this, tr("Add module"),
								 tr("Select a device first."));
		return;
	}
	PlcModule module;
	module.name = PlcSettings::defaultModuleName(m_project);
	PlcEditorDialog dialog(PlcEditorDialog::Kind::Module, this);
	dialog.setModule(module);
	if (dialog.exec() != QDialog::Accepted) return;
	const QUuid uuid = PlcEditService::addModule(
				m_project, device_uuid, dialog.module());
	if (!uuid.isNull())
		afterChange(uuid);
}

void PlcNavigatorDockWidget::addChannel()
{
	if (!m_project) return;
	const QUuid module_uuid = contextModuleUuid();
	if (module_uuid.isNull()) {
		QMessageBox::information(this, tr("Add channel"),
								 tr("Select a module first."));
		return;
	}
	const PlcModule *module = m_project->plcManager().module(module_uuid);
	if (!module) return;
	PlcChannel channel;
	channel.number = module->channels.size();
	channel.io_type = QStringLiteral("input");
	channel.signal_kind = QStringLiteral("digital");
	channel.data_type = QStringLiteral("bool");
	channel.address_offset = 0;
	channel.address_length = 1;
	PlcEditorDialog dialog(PlcEditorDialog::Kind::Channel, this);
	dialog.setChannelTerminals(module->terminals);
	dialog.setChannel(channel);
	if (dialog.exec() != QDialog::Accepted) return;
	const QUuid uuid = PlcEditService::addChannel(
				m_project, module_uuid, dialog.channel());
	if (!uuid.isNull())
		afterChange(uuid);
}

void PlcNavigatorDockWidget::addModuleFromCatalog()
{
	if (!m_project) return;
	const QUuid device_uuid = contextDeviceUuid();
	if (device_uuid.isNull()) {
		QMessageBox::information(this, tr("Add module from catalog"),
								 tr("Select a device first."));
		return;
	}
	PlcCatalogLibrary library;
	library.reload();
	QList<PlcCatalog> catalogs = library.catalogs();
	if (catalogs.isEmpty()) {
		catalogs << PlcCatalog::siemensS7Example();
	}
	QStringList labels;
	QList<QPair<int, int>> choices;
	for (int c = 0 ; c < catalogs.size() ; ++c) {
		const PlcCatalog &catalog = catalogs.at(c);
		for (int m = 0 ; m < catalog.modules.size() ; ++m) {
			const PlcCatalogModule &module = catalog.modules.at(m);
			labels << tr("%1 / %2 (%3)")
					  .arg(catalog.name, module.name, module.order_number);
			choices << qMakePair(c, m);
		}
	}
	if (labels.isEmpty()) return;
	bool ok = false;
	const QString chosen = QInputDialog::getItem(
				this, tr("Add module from catalog"), tr("Module:"),
				labels, 0, false, &ok);
	if (!ok) return;
	const int index = labels.indexOf(chosen);
	if (index < 0 || index >= choices.size()) return;
	const auto choice = choices.at(index);
	const PlcCatalog &catalog = catalogs.at(choice.first);
	const QUuid catalog_module_uuid = catalog.modules.at(choice.second).uuid;
	const QUuid uuid = PlcEditService::addModuleFromCatalog(
				m_project, device_uuid, catalog, catalog_module_uuid);
	if (!uuid.isNull())
		afterChange(uuid);
}

void PlcNavigatorDockWidget::editSelected()
{
	if (!m_project) return;
	const SelectedKind kind = selectedKind();
	const QUuid uuid = selectedModelUuid();
	if (kind == SelectedKind::None || uuid.isNull()) return;
	const PlcManager &manager = m_project->plcManager();
	switch (kind) {
		case SelectedKind::Station: {
			const PlcStation *source = manager.station(uuid);
			if (!source) return;
			PlcEditorDialog dialog(PlcEditorDialog::Kind::Station, this);
			dialog.setStation(*source);
			if (dialog.exec() != QDialog::Accepted) return;
			PlcStation updated = dialog.station();
			updated.uuid = uuid;
			if (PlcEditService::editStation(m_project, updated))
				afterChange(uuid);
			break;
		}
		case SelectedKind::Device: {
			const PlcDevice *source = manager.device(uuid);
			if (!source) return;
			PlcEditorDialog dialog(PlcEditorDialog::Kind::Device, this);
			dialog.setDevice(*source);
			if (dialog.exec() != QDialog::Accepted) return;
			PlcDevice updated = dialog.device();
			updated.uuid = uuid;
			if (PlcEditService::editDevice(m_project, updated))
				afterChange(uuid);
			break;
		}
		case SelectedKind::Module: {
			const PlcModule *source = manager.module(uuid);
			if (!source) return;
			PlcEditorDialog dialog(PlcEditorDialog::Kind::Module, this);
			dialog.setModule(*source);
			if (dialog.exec() != QDialog::Accepted) return;
			PlcModule updated = dialog.module();
			updated.uuid = uuid;
			if (PlcEditService::editModule(m_project, updated))
				afterChange(uuid);
			break;
		}
		case SelectedKind::Channel: {
			const PlcChannel *source = manager.channel(uuid);
			if (!source) return;
			PlcEditorDialog dialog(PlcEditorDialog::Kind::Channel, this);
			const PlcModule *module = manager.module(contextModuleUuid());
			if (module)
				dialog.setChannelTerminals(module->terminals);
			dialog.setChannel(*source);
			if (dialog.exec() != QDialog::Accepted) return;
			PlcChannel updated = dialog.channel();
			updated.uuid = uuid;
			if (PlcEditService::editChannel(m_project, updated))
				afterChange(uuid);
			break;
		}
		case SelectedKind::None:
			break;
	}
}

void PlcNavigatorDockWidget::renameSelected()
{
	if (!m_project) return;
	const SelectedKind kind = selectedKind();
	const QUuid uuid = selectedModelUuid();
	if (kind == SelectedKind::None || uuid.isNull()) return;
	const PlcManager &manager = m_project->plcManager();
	if (kind == SelectedKind::Channel) {
		const PlcChannel *source = manager.channel(uuid);
		if (!source) return;
		bool ok = false;
		const QString tag = QInputDialog::getText(
					this, tr("Rename channel"), tr("Tag:"),
					QLineEdit::Normal, source->tag, &ok);
		if (!ok) return;
		PlcChannel updated = *source;
		updated.tag = tag;
		if (PlcEditService::editChannel(m_project, updated))
			afterChange(uuid);
		return;
	}
	QString current;
	if (kind == SelectedKind::Station) {
		if (const PlcStation *source = manager.station(uuid)) current = source->name;
	} else if (kind == SelectedKind::Device) {
		if (const PlcDevice *source = manager.device(uuid)) current = source->name;
	} else if (kind == SelectedKind::Module) {
		if (const PlcModule *source = manager.module(uuid)) current = source->name;
	}
	bool ok = false;
	const QString name = QInputDialog::getText(
				this, tr("Rename"), tr("Name:"),
				QLineEdit::Normal, current, &ok);
	if (!ok || name.trimmed().isEmpty()) return;
	if (kind == SelectedKind::Station) {
		PlcStation updated = *manager.station(uuid);
		updated.name = name;
		if (PlcEditService::editStation(m_project, updated))
			afterChange(uuid);
	} else if (kind == SelectedKind::Device) {
		PlcDevice updated = *manager.device(uuid);
		updated.name = name;
		if (PlcEditService::editDevice(m_project, updated))
			afterChange(uuid);
	} else if (kind == SelectedKind::Module) {
		PlcModule updated = *manager.module(uuid);
		updated.name = name;
		if (PlcEditService::editModule(m_project, updated))
			afterChange(uuid);
	}
}

void PlcNavigatorDockWidget::duplicateSelected()
{
	if (!m_project) return;
	const SelectedKind kind = selectedKind();
	const QUuid uuid = selectedModelUuid();
	if (kind == SelectedKind::None || uuid.isNull()) return;
	QUuid created;
	switch (kind) {
		case SelectedKind::Station:
			created = PlcEditService::duplicateStation(m_project, uuid);
			break;
		case SelectedKind::Device:
			created = PlcEditService::duplicateDevice(m_project, uuid);
			break;
		case SelectedKind::Module:
			created = PlcEditService::duplicateModule(m_project, uuid);
			break;
		case SelectedKind::Channel:
			created = PlcEditService::duplicateChannel(m_project, uuid);
			break;
		case SelectedKind::None:
			break;
	}
	if (!created.isNull())
		afterChange(created);
}

void PlcNavigatorDockWidget::deleteSelected()
{
	if (!m_project) return;
	const SelectedKind kind = selectedKind();
	const QUuid uuid = selectedModelUuid();
	if (kind == SelectedKind::None || uuid.isNull()) return;
	bool changed = false;
	if (kind == SelectedKind::Channel) {
		const QList<QUuid> channels = selectedChannelUuids();
		if (channels.size() > 1)
			changed = PlcEditService::removeChannels(m_project, channels);
		else
			changed = PlcEditService::removeChannel(m_project, uuid);
	} else {
		switch (kind) {
			case SelectedKind::Station:
				changed = PlcEditService::removeStation(m_project, uuid);
				break;
			case SelectedKind::Device:
				changed = PlcEditService::removeDevice(m_project, uuid);
				break;
			case SelectedKind::Module:
				changed = PlcEditService::removeModule(m_project, uuid);
				break;
			case SelectedKind::Channel:
			case SelectedKind::None:
				break;
		}
	}
	if (changed)
		afterChange(QUuid());
}

void PlcNavigatorDockWidget::moveSelectedUp()
{
	if (!m_project) return;
	const SelectedKind kind = selectedKind();
	const QUuid uuid = selectedModelUuid();
	if (kind == SelectedKind::None || uuid.isNull()) return;
	bool moved = false;
	switch (kind) {
		case SelectedKind::Station:
			moved = PlcEditService::moveStationBy(m_project, uuid, -1); break;
		case SelectedKind::Device:
			moved = PlcEditService::moveDeviceBy(m_project, uuid, -1); break;
		case SelectedKind::Module:
			moved = PlcEditService::moveModuleBy(m_project, uuid, -1); break;
		case SelectedKind::Channel:
			moved = PlcEditService::moveChannelBy(m_project, uuid, -1); break;
		case SelectedKind::None:
			break;
	}
	if (moved) afterChange(uuid);
}

void PlcNavigatorDockWidget::moveSelectedDown()
{
	if (!m_project) return;
	const SelectedKind kind = selectedKind();
	const QUuid uuid = selectedModelUuid();
	if (kind == SelectedKind::None || uuid.isNull()) return;
	bool moved = false;
	switch (kind) {
		case SelectedKind::Station:
			moved = PlcEditService::moveStationBy(m_project, uuid, 1); break;
		case SelectedKind::Device:
			moved = PlcEditService::moveDeviceBy(m_project, uuid, 1); break;
		case SelectedKind::Module:
			moved = PlcEditService::moveModuleBy(m_project, uuid, 1); break;
		case SelectedKind::Channel:
			moved = PlcEditService::moveChannelBy(m_project, uuid, 1); break;
		case SelectedKind::None:
			break;
	}
	if (moved) afterChange(uuid);
}

void PlcNavigatorDockWidget::moveSelectedToOtherParent()
{
	if (!m_project) return;
	const SelectedKind kind = selectedKind();
	const QUuid uuid = selectedModelUuid();
	if (kind == SelectedKind::None || uuid.isNull()) return;
	const PlcManager &manager = m_project->plcManager();
	QList<QPair<QUuid, QString>> targets;
	QUuid current_parent;
	if (kind == SelectedKind::Device) {
		current_parent = contextStationUuid();
		for (const PlcStation &station : manager.stations)
			if (station.uuid != current_parent)
				targets << qMakePair(station.uuid, station.name);
	} else if (kind == SelectedKind::Module) {
		current_parent = contextDeviceUuid();
		for (const PlcStation &station : manager.stations)
			for (const PlcDevice &device : station.devices)
				if (device.uuid != current_parent)
					targets << qMakePair(device.uuid,
										 station.name + QStringLiteral(" / ") + device.name);
	} else if (kind == SelectedKind::Channel) {
		current_parent = contextModuleUuid();
		for (const PlcStation &station : manager.stations)
			for (const PlcDevice &device : station.devices)
				for (const PlcModule &module : device.modules)
					if (module.uuid != current_parent)
						targets << qMakePair(module.uuid,
											 station.name + QStringLiteral(" / ")
											 + device.name + QStringLiteral(" / ")
											 + module.name);
	} else {
		return;
	}
	if (targets.isEmpty()) return;
	const QUuid target = chooseTarget(tr("Move"), tr("Target:"), targets);
	if (target.isNull()) return;
	bool moved = false;
	if (kind == SelectedKind::Device)
		moved = PlcEditService::moveDevice(m_project, uuid, target);
	else if (kind == SelectedKind::Module)
		moved = PlcEditService::moveModule(m_project, uuid, target);
	else if (kind == SelectedKind::Channel)
		moved = PlcEditService::moveChannel(m_project, uuid, target);
	if (moved) afterChange(uuid);
}

void PlcNavigatorDockWidget::setSelectedChannelsStatus()
{
	if (!m_project) return;
	const QList<QUuid> uuids = selectedChannelUuids();
	if (uuids.isEmpty()) return;
	bool ok = false;
	const QString status = QInputDialog::getText(
				this, tr("Set status"), tr("Status for selected channels:"),
				QLineEdit::Normal, QString(), &ok);
	if (!ok) return;
	const PlcManager &manager = m_project->plcManager();
	QList<PlcChannel> updated;
	for (const QUuid &uuid : uuids) {
		const PlcChannel *source = manager.channel(uuid);
		if (!source) continue;
		PlcChannel channel = *source;
		channel.status = status;
		updated << channel;
	}
	if (PlcEditService::editChannels(m_project, updated, tr("Set channel status")))
		afterChange(uuids.first());
}

void PlcNavigatorDockWidget::onTreeContextMenu(const QPoint &pos)
{
	if (!m_tree) return;
	QTreeWidgetItem *item = m_tree->itemAt(pos);
	if (!item) return;
	const QUuid uuid(item->data(0, ObjectUuidRole).toString());
	if (!uuid.isNull() && uuid != selectedModelUuid())
		selectModelObject(uuid, false);
	QMenu menu(this);
	menu.addAction(tr("Rename..."), this, &PlcNavigatorDockWidget::renameSelected);
	menu.addAction(tr("Edit..."), this, &PlcNavigatorDockWidget::editSelected);
	menu.addAction(tr("Place..."), this, &PlcNavigatorDockWidget::placeSelected);
	if (selectedKind() == SelectedKind::Module
			|| selectedKind() == SelectedKind::Channel)
		menu.addAction(tr("Distribute channels..."), this,
					   &PlcNavigatorDockWidget::distributeChannels);
	menu.addAction(tr("Export as .elmt..."), this,
				   &PlcNavigatorDockWidget::exportSelectedElmt);
	menu.addAction(tr("Auto-address / tags..."), this,
				   &PlcNavigatorDockWidget::autoAddressSelected);
	if (selectedKind() == SelectedKind::Channel)
		menu.addAction(tr("Marshalling..."), this,
					   &PlcNavigatorDockWidget::editMarshalling);
	menu.addAction(tr("Duplicate"), this, &PlcNavigatorDockWidget::duplicateSelected);
	menu.addAction(tr("Delete"), this, &PlcNavigatorDockWidget::deleteSelected);
	menu.addSeparator();
	menu.addAction(tr("Move up"), this, &PlcNavigatorDockWidget::moveSelectedUp);
	menu.addAction(tr("Move down"), this, &PlcNavigatorDockWidget::moveSelectedDown);
	if (selectedKind() == SelectedKind::Device
			|| selectedKind() == SelectedKind::Module)
		menu.addAction(tr("Move to..."), this,
					   &PlcNavigatorDockWidget::moveSelectedToOtherParent);
	else if (selectedKind() == SelectedKind::Channel) {
		menu.addAction(tr("Move to module..."), this,
					   &PlcNavigatorDockWidget::moveSelectedToOtherParent);
		menu.addSeparator();
		menu.addAction(tr("Set status..."), this,
					   &PlcNavigatorDockWidget::setSelectedChannelsStatus);
	}
	menu.exec(m_tree->viewport()->mapToGlobal(pos));
}

void PlcNavigatorDockWidget::onTableVisibilityToggled(bool visible)
{
	if (!m_table || !m_splitter) return;
	if (!visible) {
		m_splitter_sizes = m_splitter->sizes();
		m_table->hide();
		return;
	}
	m_table->show();
	if (!m_splitter_sizes.isEmpty()
			&& m_splitter_sizes.size() == m_splitter->count())
		m_splitter->setSizes(m_splitter_sizes);
}

void PlcNavigatorDockWidget::onTableContextMenu(const QPoint &pos)
{
	if (!m_table) return;
	QTableWidgetItem *item = m_table->itemAt(pos);
	if (!item) return;
	if (!item->isSelected()) {
		m_table->clearSelection();
		m_table->setCurrentCell(item->row(), 0);
		m_table->selectRow(item->row());
	}
	const int selected_count = selectedChannelUuids().size();
	QMenu menu(this);
	menu.addAction(tr("Edit channel..."), this, &PlcNavigatorDockWidget::editSelected);
	menu.addAction(tr("Place channel..."), this, &PlcNavigatorDockWidget::placeSelected);
	menu.addAction(tr("Distribute channels..."), this,
				   &PlcNavigatorDockWidget::distributeChannels);
	menu.addAction(tr("Export channel as .elmt..."), this,
				   &PlcNavigatorDockWidget::exportSelectedElmt);
	menu.addAction(tr("Auto-address / tags..."), this,
				   &PlcNavigatorDockWidget::autoAddressSelected);
	menu.addAction(tr("Marshalling..."), this,
				   &PlcNavigatorDockWidget::editMarshalling);
	menu.addAction(tr("Rename channel..."), this, &PlcNavigatorDockWidget::renameSelected);
	menu.addAction(tr("Duplicate channel"), this, &PlcNavigatorDockWidget::duplicateSelected);
	menu.addAction(selected_count > 1 ? tr("Delete channels") : tr("Delete channel"),
				   this, &PlcNavigatorDockWidget::deleteSelected);
	menu.addSeparator();
	menu.addAction(tr("Move up"), this, &PlcNavigatorDockWidget::moveSelectedUp);
	menu.addAction(tr("Move down"), this, &PlcNavigatorDockWidget::moveSelectedDown);
	menu.addAction(tr("Move to module..."), this,
				   &PlcNavigatorDockWidget::moveSelectedToOtherParent);
	menu.addSeparator();
	menu.addAction(tr("Set status..."), this,
				   &PlcNavigatorDockWidget::setSelectedChannelsStatus);
	menu.exec(m_table->viewport()->mapToGlobal(pos));
}
