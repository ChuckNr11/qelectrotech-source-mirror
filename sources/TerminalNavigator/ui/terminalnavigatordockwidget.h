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
#ifndef TERMINALNAVIGATORDOCKWIDGET_H
#define TERMINALNAVIGATORDOCKWIDGET_H

#include <QDockWidget>
#include <QMetaObject>
#include <QPointer>
#include <QSet>
#include <QSharedPointer>
#include <QUuid>

class Element;
class Diagram;
class PhysicalTerminal;
class QETProject;
class QTreeWidgetItem;
class RealTerminal;
class TerminalStrip;
class QMimeData;

namespace Ui {
	class TerminalNavigatorDockWidget;
}

/**
	@brief The TerminalNavigatorDockWidget class
	A tree of all terminals of the project, grouped by installation,
	location and terminal group, plus the independent terminals drawn
	without a group. It shows reserve terminals and drawn terminals and
	works on the same project data and undo stack as the terminal block
	manager, so both views follow each other.
*/
class TerminalNavigatorDockWidget : public QDockWidget
{
	Q_OBJECT

	public:
		explicit TerminalNavigatorDockWidget(QWidget *parent = nullptr);
		~TerminalNavigatorDockWidget() override;

		void setProject(QETProject *project);
		QETProject *project() const { return m_project; }
		void reload();
		void expandAll();
		void collapseAll();

		enum ItemType
		{
			RootItem = 1,
			InstallationItem,
			LocationItem,
			StripItem,
			TerminalItem,
			TerminalLevelItem,
			FreeGroupItem,
			FreeTerminalItem
		};

		enum Roles
		{
			TypeRole = Qt::UserRole + 1,
			UuidRole,
			StripUuidRole,
			PhysicalUuidRole,
			RawRole
		};

	public slots:
		void actionNumberingFromClicked();

	protected:
		bool eventFilter(QObject *watched, QEvent *event) override;

	private slots:
		void showContextMenu(const QPoint &pos);
		void enforceSelectionScope();

	private:
		void scheduleRefresh();
		void buildTree();
		QTreeWidgetItem *createTerminalItem(QTreeWidgetItem *parent,
											TerminalStrip *strip,
											const QSharedPointer<PhysicalTerminal> &block);
		QString itemKey(const QTreeWidgetItem *item) const;
		QTreeWidgetItem *itemForKey(const QString &key) const;
		QString levelTooltip(TerminalStrip *strip,
							 const QSharedPointer<RealTerminal> &real) const;

		QTreeWidgetItem *itemForUuid(const QUuid &uuid) const;
		QVector<QSharedPointer<PhysicalTerminal>> selectedBlocks() const;
		QVector<QSharedPointer<RealTerminal>> selectedTerminals() const;
		QVector<Element *> selectedFreeElements() const;
		bool isTerminalTreeItem(const QTreeWidgetItem *item) const;
		void appendDragUuids(const QTreeWidgetItem *item,
							 QSet<QUuid> &seen,
							 QVector<QUuid> &uuids) const;
		void appendSelectedDragUuids(const QTreeWidgetItem *item,
									 QSet<QUuid> &seen,
									 QVector<QUuid> &uuids) const;
		QVector<QUuid> dragUuidsForSelection() const;
		QVector<QUuid> dragUuidsForItem(const QTreeWidgetItem *item) const;
		TerminalStrip *stripForUuid(const QUuid &uuid) const;
		QSharedPointer<PhysicalTerminal> blockForUuids(const QUuid &strip_uuid,
													  const QUuid &physical_uuid) const;

		void actionNewTerminal(QTreeWidgetItem *item);
		void actionEditProperties();
		void actionNumbering(QTreeWidgetItem *item);
		void actionShowOnFolio();
		void actionOpenManager(QTreeWidgetItem *item);
		void actionDeleteFromDrawing();
		void actionDeleteTerminal();
		void actionAddToGroup();
		void actionEditInstallation(QTreeWidgetItem *item);
		void actionEditLocation(QTreeWidgetItem *item);
		void actionEditStrip(QTreeWidgetItem *item);
		void actionResetTerminalElement();

		void addToolbar();
		void addWatchers();
		void setSubtreeExpanded(QTreeWidgetItem *item, bool expanded);
		Diagram *activeDiagram() const;

	private:
		Ui::TerminalNavigatorDockWidget *ui = nullptr;
		QPointer<QETProject> m_project;
		QVector<QMetaObject::Connection> m_project_connections;
		QVector<QMetaObject::Connection> m_watcher_connections;
		bool m_refresh_pending = false;
		bool m_building = false;
		bool m_built_once = false;
		bool m_adjusting_selection = false;
		bool m_drag_candidate = false;
		QSet<QString> m_expanded;
		QPoint m_drag_start_pos;
		QVector<QUuid> m_drag_uuids;
};

#endif // TERMINALNAVIGATORDOCKWIDGET_H
