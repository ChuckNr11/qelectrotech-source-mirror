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
#ifndef PLCNAVIGATORDOCKWIDGET_H
#define PLCNAVIGATORDOCKWIDGET_H

#include "../PlcNavigatorModel.h"

#include <QDockWidget>
#include <QHash>
#include <QList>
#include <QMetaObject>
#include <QPair>
#include <QPoint>
#include <QPointer>
#include <QUuid>

class Diagram;
class Element;
class QAction;
class QComboBox;
class QEvent;
class QLabel;
class QLineEdit;
class QMenu;
class QSplitter;
class QTableWidget;
class QTimer;
class QToolButton;
class QTreeWidget;
class QTreeWidgetItem;
class QETProject;

/**
	The PLC Navigator dock: shows the new PLC model as a station/device/
	module tree with the selected node's channels in a detail table,
	filters and searches them, reports model warnings and follows
	placements to the folio and back. It only displays the new model;
	legacy PLC cards are left alone.
*/
class PlcNavigatorDockWidget : public QDockWidget
{
	Q_OBJECT

	public:
		enum NodeType {
			StationNode = 2000,
			DeviceNode = 2001,
			ModuleNode = 2002,
			ChannelNode = 2003
		};
		enum Roles {
			NodeTypeRole = Qt::UserRole + 100,
			ObjectUuidRole = Qt::UserRole + 101,
			WarningCountRole = Qt::UserRole + 102
		};

		explicit PlcNavigatorDockWidget(QWidget *parent = nullptr);
		~PlcNavigatorDockWidget() override;

		void setProject(QETProject *project);
		QETProject *project() const;
		PlcNavigatorFilter filter() const;
		QUuid selectedModelUuid() const;
		QString statusText() const;
		PlcTreeColumnConfig treeColumnConfig() const {return m_tree_columns;}
		void setTreeColumnConfig(const PlcTreeColumnConfig &config);
		QList<int> treeColumnWidths() const {return m_tree_column_widths;}

	public slots:
		void reload();
		void scheduleReload();
		void setSearchText(const QString &text);
		void setFilter(PlcNavigatorFilter filter);
		bool selectModelObject(const QUuid &uuid, bool sync_to_drawing = true);
		bool jumpToModelObject(const QUuid &uuid);

	signals:
		void modelObjectSelected(const QUuid &uuid);

	protected:
		void showEvent(QShowEvent *event) override;
		bool eventFilter(QObject *watched, QEvent *event) override;

	private slots:
		void onSearchTextChanged(const QString &text);
		void onFilterChanged(int index);
		void onTreeSelectionChanged();
		void onTableSelectionChanged();
		void onTreeItemDoubleClicked(QTreeWidgetItem *item, int column);
		void onTableCellDoubleClicked(int row, int column);
		void onDiagramSelectionChanged();
		void onTreeContextMenu(const QPoint &pos);
		void onTableContextMenu(const QPoint &pos);
		void onTableVisibilityToggled(bool visible);
		void onAddMenuAboutToShow();
		void configureTreeColumns();
		void editDisplayTemplates();
		void placeSelected();
		void distributeChannels();
		void exportSelectedElmt();
		void autoAddressSelected();
		void importIoList();
		void showReports();
		void editMarshalling();
		void editCatalog();
		void editSettings();
		void addStation();
		void addDevice();
		void addDeviceFromCatalog();
		void addModule();
		void addChannel();
		void addModuleFromCatalog();
		void editSelected();
		void renameSelected();
		void duplicateSelected();
		void deleteSelected();
		void moveSelectedUp();
		void moveSelectedDown();
		void moveSelectedToOtherParent();
		void setSelectedChannelsStatus();

	private:
		enum class SelectedKind { None, Station, Device, Module, Channel };
		SelectedKind selectedKind() const;
		QUuid contextStationUuid(bool allow_single_fallback = false) const;
		QUuid contextDeviceUuid() const;
		QUuid contextModuleUuid() const;
		QList<QUuid> selectedChannelUuids() const;
		void updateActionState();
		void afterChange(const QUuid &select_uuid);
		QUuid chooseTarget(const QString &title, const QString &label,
						   const QList<QPair<QUuid, QString>> &targets) const;
		void connectProject(QETProject *project);
		void disconnectProject();
		void connectDiagram(Diagram *diagram);
		void applyFilter();
		void rebuildView(const QUuid &previous_uuid);
		void rebuildTree(const QList<PlcNavigatorChannelInfo> &visible_rows);
		void populateTable();
		void updateStatus();
		void fillStatusTooltip();
		QString issueShortText(PlcNavigatorIssueKind kind) const;
		QString issueTooltipText(const PlcNavigatorIssue &issue) const;
		QString issueListText(const QSet<PlcNavigatorIssueKind> &kinds) const;
		QString stationTooltip(const PlcStation &station, int warning_count = 0) const;
		QString deviceTooltip(const PlcStation &station, const PlcDevice &device,
							  int warning_count = 0) const;
		QString moduleTooltip(const PlcStation &station, const PlcModule &module,
							  int warning_count = 0) const;
		QString channelTooltip(const PlcNavigatorChannelInfo &info) const;
		QString tooltipTable(const QList<QPair<QString, QString>> &rows) const;
		QString formatTreeColumn(PlcTreeNodeKind kind, bool details,
								 const PlcTreeFieldContext &context,
								 const QString &fallback = QString()) const;
		void restoreTableColumnState();
		void saveTableColumnState();
		void restoreTreeColumnWidths();
		void saveTreeColumnWidths();
		void resizeTreeColumns();
		QTreeWidgetItem *treeItemFor(const QUuid &uuid) const;
		QUuid selectedTreeUuid() const;
		QUuid tableScopeUuid() const;
		void selectTableRowForChannel(const QUuid &channel_uuid);
		bool syncSelectionToDrawing(const QUuid &model_uuid);
		QUuid modelUuidForElement(Element *element) const;
		Element *findElementInDiagram(Diagram *diagram, const QUuid &uuid) const;
		void selectTreeItem(QTreeWidgetItem *item);

		QTreeWidget *m_tree = nullptr;
		QTableWidget *m_table = nullptr;
		QLineEdit *m_search = nullptr;
		QComboBox *m_filter = nullptr;
		QLabel *m_status = nullptr;
		QToolButton *m_edit_button = nullptr;
		QToolButton *m_reports_button = nullptr;
		QToolButton *m_catalog_button = nullptr;
		QToolButton *m_settings_button = nullptr;
		QMenu *m_edit_menu = nullptr;
		QMenu *m_add_menu = nullptr;
		QMenu *m_settings_menu = nullptr;
		QAction *m_edit_action = nullptr;
		QAction *m_duplicate_action = nullptr;
		QAction *m_delete_action = nullptr;
		QAction *m_place_action = nullptr;
		QAction *m_import_action = nullptr;
		QAction *m_table_toggle_action = nullptr;
		QAction *m_columns_action = nullptr;
		QAction *m_templates_action = nullptr;
		QAction *m_settings_action = nullptr;
		QSplitter *m_splitter = nullptr;
		QList<int> m_splitter_sizes;
		PlcTreeColumnConfig m_tree_columns;
		QList<int> m_tree_column_widths;
		bool m_adjusting_tree_columns = false;
		bool m_restoring_table_columns = false;
		QTimer *m_debounce_timer = nullptr;
		QPointer<QETProject> m_project;
		PlcNavigatorQuery m_query;
		PlcNavigatorFilter m_filter_value = PlcNavigatorFilter::All;
		QHash<QUuid, QTreeWidgetItem *> m_items;
		QList<QMetaObject::Connection> m_connections;
		int m_visible_channels = 0;
		bool m_dirty = false;
		bool m_syncing_selection = false;
		QUuid m_selected_drawing_element;
};

#endif // PLCNAVIGATORDOCKWIDGET_H
