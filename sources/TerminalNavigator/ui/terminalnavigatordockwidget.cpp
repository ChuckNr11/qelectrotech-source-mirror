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
#include "terminalnavigatordockwidget.h"
#include "ui_terminalnavigatordockwidget.h"
#include "newterminaldialog.h"
#include "navigatornumberingdialog.h"
#include "terminalnavigatorsettingsdialog.h"
#include "terminalpropertiesdialog.h"
#include "terminalstripeditdialog.h"

#include <TerminalNavigator/terminalicons.h>
#include <TerminalNavigator/terminalnavigator.h>
#include <TerminalNavigator/terminalnumbering.h>
#include <TerminalNavigator/UndoCommand/createterminalcommand.h>
#include <TerminalNavigator/UndoCommand/detachterminalcommand.h>
#include <TerminalNavigator/UndoCommand/removeterminalcommand.h>
#include <TerminalStrip/UndoCommand/addterminaltostripcommand.h>
#include <TerminalStrip/UndoCommand/changeterminalstripdata.h>
#include <TerminalStrip/physicalterminal.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalcolor.h>
#include <TerminalStrip/terminalstrip.h>
#include <TerminalStrip/ui/terminalstripeditorwindow.h>
#include <cable/editcablecommand.h>
#include <bordertitleblock.h>
#include <diagram.h>
#include <diagramview.h>
#include <elementprovider.h>
#include <projectview.h>
#include <qet.h>
#include <qetapp.h>
#include <qetdiagrameditor.h>
#include <qeticons.h>
#include <qetinformation.h>
#include <qetproject.h>
#include <qetgraphicsitem/element.h>
#include <qetgraphicsitem/terminalelement.h>
#include <undocommand/changeelementdatacommand.h>
#include <utils/qetutils.h>

#include <QApplication>
#include <QDialog>
#include <QDrag>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLocale>
#include <QLineEdit>
#include <QMenu>
#include <QMessageBox>
#include <QMimeData>
#include <QMouseEvent>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QTimer>
#include <QToolButton>
#include <QTreeWidget>
#include <QUndoStack>
#include <QVBoxLayout>

namespace
{
	QString folderLabel(const QString &text, const QString &fallback)
	{
		return text.trimmed().isEmpty() ? fallback : text;
	}
}

TerminalNavigatorDockWidget::TerminalNavigatorDockWidget(QWidget *parent) :
	QDockWidget(parent),
	ui(new Ui::TerminalNavigatorDockWidget)
{
	ui->setupUi(this);
	setObjectName(QStringLiteral("terminal_navigator_dock"));
	ui->m_tree_view->setIconSize(QSize(16, 16));
	addToolbar();

	ui->m_tree_view->viewport()->installEventFilter(this);
	connect(ui->m_tree_view, &QTreeWidget::customContextMenuRequested,
			this, &TerminalNavigatorDockWidget::showContextMenu);
	connect(ui->m_tree_view, &QTreeWidget::itemSelectionChanged,
			this, &TerminalNavigatorDockWidget::enforceSelectionScope);
	connect(ui->m_tree_view, &QTreeWidget::itemDoubleClicked, this,
			[this](QTreeWidgetItem *item_, int) {
		if (!item_) {
			return;
		}
		if (!item_->isSelected()) {
			ui->m_tree_view->clearSelection();
			item_->setSelected(true);
			ui->m_tree_view->setCurrentItem(item_);
		}
		const int type_ = item_->data(0, TypeRole).toInt();
		if (type_ == InstallationItem) {
			actionEditInstallation(item_);
			return;
		}
		if (type_ == LocationItem) {
			actionEditLocation(item_);
			return;
		}
		if (type_ == StripItem) {
			actionEditStrip(item_);
			return;
		}
		if (type_ == FreeTerminalItem) {
			actionShowOnFolio();
			return;
		}
		if (type_ != TerminalItem && type_ != TerminalLevelItem) {
			return;
		}
		bool drawn_ = false;
		for (const auto &real_ : selectedTerminals()) {
			if (real_ && !real_->isSpare() && real_->element()) {
				drawn_ = true;
				break;
			}
		}
		if (drawn_) {
			actionShowOnFolio();
		} else {
			actionEditProperties();
		}
	});
}

TerminalNavigatorDockWidget::~TerminalNavigatorDockWidget()
{
	delete ui;
}

void TerminalNavigatorDockWidget::addToolbar()
{
	auto *buttons_ = new QHBoxLayout();
	buttons_->setSpacing(2);
	const auto addButton = [this, buttons_](const QString &object_name,
											const QString &text,
											const QIcon &icon,
											const QString &tip) {
		auto *button_ = new QToolButton(ui->dockWidgetContents);
		button_->setObjectName(object_name);
		button_->setText(text);
		button_->setIcon(icon);
		button_->setToolButtonStyle(Qt::ToolButtonTextBesideIcon);
		button_->setIconSize(QSize(16, 16));
		button_->setAutoRaise(true);
		button_->setToolTip(tip);
		button_->setAccessibleName(text);
		button_->setSizePolicy(QSizePolicy::Minimum, QSizePolicy::Fixed);
		buttons_->addWidget(button_);
		return button_;
	};

	auto *new_button_ = addButton(
		QStringLiteral("m_new_terminal_button"), tr("New"),
		TerminalIcons::newTerminal(),
		tr("Create reserve terminals in a new or existing terminal group"));
	connect(new_button_, &QToolButton::clicked, this, [this]() {
		QTreeWidgetItem *item_ = ui->m_tree_view->currentItem();
		actionNewTerminal(item_);
	});

	auto *number_button_ = addButton(
		QStringLiteral("m_numbering_button"), tr("Numbering"),
		TerminalIcons::numbering(),
		tr("Define and apply the numbering of terminals"));
	connect(number_button_, &QToolButton::clicked, this,
			&TerminalNavigatorDockWidget::actionNumberingFromClicked);

	auto *unfold_button_ = addButton(
		QStringLiteral("m_unfold_button"), tr("Unfold"),
		TerminalIcons::expand(),
		tr("Unfold every plant, location and terminal group"));
	connect(unfold_button_, &QToolButton::clicked, this,
			&TerminalNavigatorDockWidget::expandAll);

	auto *fold_button_ = addButton(
		QStringLiteral("m_fold_button"), tr("Fold"),
		TerminalIcons::collapse(),
		tr("Fold every plant and location of the tree"));
	connect(fold_button_, &QToolButton::clicked, this,
			&TerminalNavigatorDockWidget::collapseAll);

	buttons_->addStretch();
	auto *settings_button_ = new QToolButton(ui->dockWidgetContents);
	settings_button_->setObjectName(QStringLiteral("m_settings_button"));
	settings_button_->setIcon(TerminalIcons::settings());
	settings_button_->setIconSize(QSize(16, 16));
	settings_button_->setToolButtonStyle(Qt::ToolButtonIconOnly);
	settings_button_->setAutoRaise(true);
	settings_button_->setToolTip(tr("Settings"));
	settings_button_->setAccessibleName(tr("Settings"));
	settings_button_->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
	buttons_->addWidget(settings_button_);
	connect(settings_button_, &QToolButton::clicked, this, [this]() {
		TerminalNavigatorSettingsDialog dialog_(m_project, this);
		dialog_.exec();
	});
	if (auto *box_ = qobject_cast<QVBoxLayout *>(ui->dockWidgetContents->layout())) {
		box_->insertLayout(0, buttons_);
	}
}

void TerminalNavigatorDockWidget::expandAll()
{
	ui->m_tree_view->expandAll();
}

void TerminalNavigatorDockWidget::collapseAll()
{
	ui->m_tree_view->collapseAll();
	if (ui->m_tree_view->topLevelItemCount() > 0) {
		ui->m_tree_view->topLevelItem(0)->setExpanded(true);
	}
}

void TerminalNavigatorDockWidget::setProject(QETProject *project)
{
	for (const auto &connection_ : std::as_const(m_project_connections)) {
		disconnect(connection_);
	}
	m_project_connections.clear();

	m_project = project;
	m_built_once = false;
	m_expanded.clear();

	if (m_project) {
		m_project_connections << connect(m_project, &QETProject::terminalStripAdded,
										 this, [this] { scheduleRefresh(); });
		m_project_connections << connect(m_project, &QETProject::terminalStripRemoved,
										 this, [this] { scheduleRefresh(); });
		m_project_connections << connect(m_project, &QETProject::diagramAdded,
										 this, [this] { scheduleRefresh(); });
		m_project_connections << connect(m_project, &QETProject::diagramRemoved,
										 this, [this] { scheduleRefresh(); });
		m_project_connections << connect(m_project, &QETProject::projectDiagramsOrderChanged,
										 this, [this] { scheduleRefresh(); });
		m_project_connections << connect(m_project, &QObject::destroyed, this, [this] {
			m_project.clear();
			reload();
		});
	}
	reload();
}

void TerminalNavigatorDockWidget::scheduleRefresh()
{
	if (m_refresh_pending || m_building) {
		return;
	}
	m_refresh_pending = true;
	QTimer::singleShot(0, this, [this]() {
		m_refresh_pending = false;
		reload();
	});
}

Diagram *TerminalNavigatorDockWidget::activeDiagram() const
{
	if (!m_project) {
		return nullptr;
	}
	QETDiagramEditor *editor_ = QETApp::diagramEditor(m_project);
	if (!editor_) {
		return nullptr;
	}
	ProjectView *project_view_ = editor_->currentProjectView();
	if (!project_view_ || project_view_->project() != m_project) {
		return nullptr;
	}
	DiagramView *diagram_view_ = project_view_->currentDiagram();
	return diagram_view_ ? diagram_view_->diagram() : nullptr;
}

void TerminalNavigatorDockWidget::setSubtreeExpanded(QTreeWidgetItem *item, bool expanded)
{
	if (!item) {
		return;
	}
	item->setExpanded(expanded);
	for (int i = 0 ; i < item->childCount() ; ++i) {
		setSubtreeExpanded(item->child(i), expanded);
	}
}

void TerminalNavigatorDockWidget::addWatchers()
{
	for (const auto &connection_ : std::as_const(m_watcher_connections)) {
		disconnect(connection_);
	}
	m_watcher_connections.clear();
	if (!m_project) {
		return;
	}
	for (TerminalStrip *strip_ : m_project->terminalStrip()) {
		if (!strip_) {
			continue;
		}
		m_watcher_connections << connect(strip_, &TerminalStrip::dataChanged,
										 this, [this] { scheduleRefresh(); });
		m_watcher_connections << connect(strip_, &TerminalStrip::orderChanged,
										 this, [this] { scheduleRefresh(); });
		m_watcher_connections << connect(strip_, &TerminalStrip::bridgeChanged,
										 this, [this] { scheduleRefresh(); });
		m_watcher_connections << connect(strip_, &TerminalStrip::bridgeColorChanged,
										 this, [this] { scheduleRefresh(); });
	}
	for (Diagram *diagram_ : m_project->diagrams()) {
		if (!diagram_) {
			continue;
		}
		m_watcher_connections << connect(diagram_, &Diagram::diagramInformationChanged,
										 this, [this] { scheduleRefresh(); });
		m_watcher_connections << connect(diagram_, &Diagram::elementAdded,
										 this, [this] { scheduleRefresh(); });
		m_watcher_connections << connect(diagram_, &Diagram::elementRemoved,
										 this, [this] { scheduleRefresh(); });
		for (Element *element_ : diagram_->elements()) {
			if (element_ && element_->linkType() & Element::Terminale) {
				m_watcher_connections << connect(element_, &Element::elementInfoChange,
												 this, [this] { scheduleRefresh(); });
			}
		}
	}
}

void TerminalNavigatorDockWidget::reload()
{
	if (m_building) {
		return;
	}
	m_building = true;

	QSet<QString> selected_keys_;
	QString current_key_;
	if (m_built_once && ui->m_tree_view->topLevelItemCount() > 0)
	{
		if (auto *current_ = ui->m_tree_view->currentItem()) {
			current_key_ = itemKey(current_);
		}
		m_expanded.clear();
		QList<QTreeWidgetItem *> stack_;
		for (int i = 0 ; i < ui->m_tree_view->topLevelItemCount() ; ++i) {
			stack_ << ui->m_tree_view->topLevelItem(i);
		}
		while (!stack_.isEmpty()) {
			QTreeWidgetItem *item_ = stack_.takeLast();
			if (item_->isExpanded()) {
				m_expanded.insert(itemKey(item_));
			}
			if (item_->isSelected()) {
				selected_keys_.insert(itemKey(item_));
			}
			for (int i = 0 ; i < item_->childCount() ; ++i) {
				stack_ << item_->child(i);
			}
		}
	}

	{
		QSignalBlocker blocker_(ui->m_tree_view);
		ui->m_tree_view->clear();
		if (m_project) {
			buildTree();
		}
	}

	addWatchers();

	if (m_project && ui->m_tree_view->topLevelItemCount() > 0)
	{
		QHash<QString, QTreeWidgetItem *> by_key_;
			//First time: everything unfolds. Afterwards what was folded stays
		QList<QTreeWidgetItem *> stack_;
		for (int i = 0 ; i < ui->m_tree_view->topLevelItemCount() ; ++i) {
			stack_ << ui->m_tree_view->topLevelItem(i);
		}
		while (!stack_.isEmpty()) {
			QTreeWidgetItem *item_ = stack_.takeLast();
			const QString key_ = itemKey(item_);
			by_key_.insert(key_, item_);
			if (!m_built_once || m_expanded.contains(key_)) {
				item_->setExpanded(true);
			}
			for (int i = 0 ; i < item_->childCount() ; ++i) {
				stack_ << item_->child(i);
			}
		}
		QTreeWidgetItem *current_item_ = nullptr;
		for (const auto &key_ : std::as_const(selected_keys_)) {
			if (auto *item_ = by_key_.value(key_)) {
				item_->setSelected(true);
				if (!current_item_) {
					current_item_ = item_;
				}
			}
		}
		if (current_key_.isEmpty() || !by_key_.contains(current_key_)) {
			if (!current_item_ && ui->m_tree_view->topLevelItemCount() > 0) {
				current_item_ = ui->m_tree_view->topLevelItem(0);
			}
		} else {
			current_item_ = by_key_.value(current_key_);
		}
		if (current_item_) {
			ui->m_tree_view->setCurrentItem(current_item_);
		}
		m_built_once = true;
	}
	m_building = false;
}

QString TerminalNavigatorDockWidget::itemKey(const QTreeWidgetItem *item) const
{
	if (!item) {
		return QString();
	}
	const int type_ = item->data(0, TypeRole).toInt();
	if (type_ == StripItem) {
		return QStringLiteral("strip:") + item->data(0, UuidRole).toString();
	}
	if (type_ == TerminalItem) {
		return QStringLiteral("terminal:") + item->data(0, PhysicalUuidRole).toString();
	}
	if (type_ == TerminalLevelItem) {
		return QStringLiteral("level:") + item->data(0, UuidRole).toString();
	}
	if (type_ == FreeTerminalItem) {
		return QStringLiteral("free:") + item->data(0, UuidRole).toString();
	}
	QStringList path_;
	for (const QTreeWidgetItem *i_ = item ; i_ ; i_ = i_->parent()) {
		path_.prepend(QString::number(i_->data(0, TypeRole).toInt())
					  + QLatin1Char(':') + i_->text(0));
	}
	return path_.join(QChar(0x1f));
}

QTreeWidgetItem *TerminalNavigatorDockWidget::itemForKey(const QString &key) const
{
	if (key.isEmpty()) {
		return nullptr;
	}
	QList<QTreeWidgetItem *> stack_;
	for (int i = 0 ; i < ui->m_tree_view->topLevelItemCount() ; ++i) {
		stack_ << ui->m_tree_view->topLevelItem(i);
	}
	while (!stack_.isEmpty()) {
		QTreeWidgetItem *item_ = stack_.takeLast();
		if (itemKey(item_) == key) {
			return item_;
		}
		for (int i = 0 ; i < item_->childCount() ; ++i) {
			stack_ << item_->child(i);
		}
	}
	return nullptr;
}

QString TerminalNavigatorDockWidget::levelTooltip(TerminalStrip *strip,
												  const QSharedPointer<RealTerminal> &real) const
{
	if (!real) {
		return QString();
	}
	QString html_;
	html_ += QStringLiteral("<table cellspacing=\"0\" cellpadding=\"1\">");
	const QString dash_ = QStringLiteral("&mdash;");
	const auto addRow_ = [&html_, &dash_](const QString &key, const QString &value,
										  bool raw_value = false) {
		html_ += QStringLiteral("<tr><td><b>") + key.toHtmlEscaped()
				+ QStringLiteral("</b></td><td>")
				+ (raw_value ? value
							 : (value.isEmpty() ? dash_ : value.toHtmlEscaped()))
				+ QStringLiteral("</td></tr>");
	};
	const QString label_ = real->label();
	addRow_(tr("Label"), label_);
	QString state_;
	if (real->isSpare()) {
		state_ = tr("Reserve terminal (not drawn)");
	} else if (Element *element_ = real->element()) {
		if (Diagram *diagram_ = element_->diagram()) {
			state_ = tr("Drawn on folio %1").arg(diagram_->folioIndex() + 1);
		} else {
			state_ = tr("Drawn");
		}
	} else {
		state_ = tr("Drawn");
	}
	addRow_(tr("State"), state_);

	if (strip) {
		addRow_(tr("Installation"), strip->installation());
		addRow_(tr("Location"), strip->location());
		addRow_(tr("Terminal group"), strip->name());
	}
	addRow_(tr("Type"), ElementData::translatedTerminalType(real->type()));
	addRow_(tr("Function"), ElementData::translatedTerminalFunction(real->function()));
	addRow_(tr("Form"), ElementData::translatedTerminalForm(real->form()));
	addRow_(tr("LED"), real->isLed() ? tr("Yes") : tr("No"));

	const QString color_name_ = TerminalColor::displayName(real->color(), real->stripeColor());
	QString color_html_;
	const auto addSquare_ = [&color_html_](const QColor &color) {
		if (!color.isValid()) {
			return;
		}
		if (!color_html_.isEmpty()) {
			color_html_ += QLatin1Char(' ');
		}
		color_html_ += QStringLiteral("<font color=\"%1\">&#9632;</font>")
				.arg(color.name());
	};
	addSquare_(real->color());
	addSquare_(real->stripeColor());
	if (!color_name_.isEmpty()) {
		if (!color_html_.isEmpty()) {
			color_html_ += QLatin1Char(' ');
		}
		color_html_ += color_name_.toHtmlEscaped();
	}
	addRow_(tr("Color"), color_html_, true);

	addRow_(tr("Section"),
			real->section() > 0
			? tr("%1 mm²").arg(QLocale().toString(real->section(), 'g', 6))
			: QString());
	addRow_(tr("Width"),
			real->widthMm() > 0
			? tr("%1 mm").arg(QLocale().toString(real->widthMm(), 'g', 6))
			: QString());
	addRow_(tr("Catalog product"), real->catalogEntry());

	const auto info_ = real->terminalData().m_informations;
	addRow_(tr("Manufacturer"),
			info_.value(QETInformation::ELMT_MANUFACTURER).toString());
	addRow_(tr("Reference"),
			info_.value(QETInformation::ELMT_MANUFACTURER_REF).toString());
	addRow_(tr("Separator plate after"), real->hasSeparatorAfter() ? tr("Yes") : tr("No"));
	addRow_(tr("End stop after"), real->hasEndStopAfter() ? tr("Yes") : tr("No"));
	addRow_(tr("Bridged"), real->isBridged() ? tr("Yes") : tr("No"));

	html_ += QStringLiteral("</table>");
	return html_;
}

QTreeWidgetItem *TerminalNavigatorDockWidget::createTerminalItem(
		QTreeWidgetItem *parent,
		TerminalStrip *strip,
		const QSharedPointer<PhysicalTerminal> &block)
{
	if (!parent || !strip || !block) {
		return nullptr;
	}
	const auto levels_ = block->realTerminals();
	if (levels_.isEmpty()) {
		return nullptr;
	}
	QStringList labels_;
	for (const auto &real_ : levels_) {
		const QString label_ = real_->label();
		labels_ << (label_.isEmpty() ? tr("(no label)") : label_);
	}
	const QString text_ = labels_.join(QStringLiteral(", "));
	auto *item_ = new QTreeWidgetItem(parent, QStringList{text_}, TerminalItem);
	item_->setIcon(0, TerminalIcons::terminal(levels_.first()));
	item_->setData(0, TypeRole, TerminalItem);
	item_->setData(0, UuidRole, levels_.first()->elementUuid().toString());
	item_->setData(0, StripUuidRole, strip->uuid().toString());
	item_->setData(0, PhysicalUuidRole, block->uuid().toString());
	if (levels_.size() == 1) {
		item_->setToolTip(0, levelTooltip(strip, levels_.first()));
	} else {
		QStringList tips_;
		for (const auto &real_ : levels_) {
			tips_ << levelTooltip(strip, real_);
		}
		item_->setToolTip(0, tips_.join(QStringLiteral("<hr>")));
		for (const auto &real_ : levels_) {
			const QString label_ = real_->label();
			QString level_text_ = label_.isEmpty() ? tr("(no label)") : label_;
			auto *level_item_ = new QTreeWidgetItem(item_, QStringList{level_text_},
													TerminalLevelItem);
			level_item_->setIcon(0, TerminalIcons::terminal(real_));
			level_item_->setData(0, TypeRole, TerminalLevelItem);
			level_item_->setData(0, UuidRole, real_->elementUuid().toString());
			level_item_->setData(0, StripUuidRole, strip->uuid().toString());
			level_item_->setData(0, PhysicalUuidRole, block->uuid().toString());
			level_item_->setToolTip(0, levelTooltip(strip, real_));
		}
	}
	return item_;
}

void TerminalNavigatorDockWidget::buildTree()
{
	if (!m_project) {
		return;
	}
	m_project->buildFoliosHolding(ElementData::Terminal, false);

	auto title_ = m_project->title();
	if (title_.isEmpty()) {
		title_ = tr("Untitled project");
	}
	auto *root_ = new QTreeWidgetItem(ui->m_tree_view, QStringList{title_}, RootItem);
	root_->setData(0, TypeRole, RootItem);

	auto strips_ = m_project->terminalStrip();
	std::sort(strips_.begin(), strips_.end(), [](TerminalStrip *a, TerminalStrip *b) {
		return QETUtils::naturalLessThan(a->name(), b->name());
	});

	QHash<QString, QTreeWidgetItem *> installation_items_, location_items_;
	for (TerminalStrip *strip_ : std::as_const(strips_))
	{
		if (!strip_) {
			continue;
		}
		const QString install_raw_ = strip_->installation();
		const QString location_raw_ = strip_->location();
		const QString install_text_ = folderLabel(install_raw_, tr("(no installation)"));
		const QString location_text_ = folderLabel(location_raw_, tr("(no location)"));

		QTreeWidgetItem *install_item_ = installation_items_.value(install_raw_, nullptr);
		if (!install_item_) {
			install_item_ = new QTreeWidgetItem(root_, QStringList{install_text_},
												 InstallationItem);
			install_item_->setData(0, TypeRole, InstallationItem);
			install_item_->setData(0, RawRole, install_raw_);
			installation_items_.insert(install_raw_, install_item_);
		}
		const QString location_key_ = install_raw_ + QChar(0x1f) + location_raw_;
		QTreeWidgetItem *location_item_ = location_items_.value(location_key_, nullptr);
		if (!location_item_) {
			location_item_ = new QTreeWidgetItem(install_item_, QStringList{location_text_},
												 LocationItem);
			location_item_->setData(0, TypeRole, LocationItem);
			location_item_->setData(0, RawRole, location_raw_);
			location_items_.insert(location_key_, location_item_);
		}

		const QString strip_name_ = strip_->name();
		auto *strip_item_ = new QTreeWidgetItem(
			location_item_,
			QStringList{strip_name_.isEmpty() ? tr("(unnamed group)") : strip_name_},
			StripItem);
		strip_item_->setIcon(0, QET::Icons::TerminalStrip);
		strip_item_->setData(0, TypeRole, StripItem);
		strip_item_->setData(0, UuidRole, strip_->uuid().toString());
		strip_item_->setData(0, RawRole, strip_name_);
		if (!strip_->comment().isEmpty() || !strip_->description().isEmpty()) {
			strip_item_->setToolTip(0, (strip_->comment() + QStringLiteral("\n")
										+ strip_->description()).trimmed());
		}

		for (const auto &block_ : strip_->physicalTerminal()) {
			createTerminalItem(strip_item_, strip_, block_);
		}
	}

		//Free terminals drawn on folios without a group
	ElementProvider provider_(m_project);
	auto free_terminals_ = provider_.freeTerminalBlocks();
	if (!free_terminals_.isEmpty())
	{
		std::sort(free_terminals_.begin(), free_terminals_.end(),
				  [](TerminalElement *a, TerminalElement *b) {
			return QETUtils::naturalLessThan(a->actualLabel(), b->actualLabel());
		});
		auto *free_group_ = new QTreeWidgetItem(ui->m_tree_view,
											   QStringList{tr("Independent terminals")},
											   FreeGroupItem);
		free_group_->setData(0, TypeRole, FreeGroupItem);
		for (TerminalElement *terminal_ : std::as_const(free_terminals_))
		{
			if (!terminal_) {
				continue;
			}
			QString text_ = terminal_->actualLabel();
			if (text_.isEmpty()) {
				const int folio_ = terminal_->diagram()
						? terminal_->diagram()->folioIndex() + 1 : 0;
				text_ = tr("(no label) %1, folio %2").arg(terminal_->name()).arg(folio_);
			}
			auto *item_ = new QTreeWidgetItem(free_group_, QStringList{text_},
											  FreeTerminalItem);
			item_->setIcon(0, TerminalIcons::terminal(terminal_->realTerminal()));
			item_->setData(0, TypeRole, FreeTerminalItem);
			item_->setData(0, UuidRole, terminal_->uuid().toString());
			item_->setToolTip(0, levelTooltip(nullptr, terminal_->realTerminal()));
		}
	}
}

QTreeWidgetItem *TerminalNavigatorDockWidget::itemForUuid(const QUuid &uuid) const
{
	QList<QTreeWidgetItem *> stack_;
	for (int i = 0 ; i < ui->m_tree_view->topLevelItemCount() ; ++i) {
		stack_ << ui->m_tree_view->topLevelItem(i);
	}
	while (!stack_.isEmpty()) {
		QTreeWidgetItem *item_ = stack_.takeLast();
		if (item_->data(0, UuidRole).toUuid() == uuid) {
			return item_;
		}
		for (int i = 0 ; i < item_->childCount() ; ++i) {
			stack_ << item_->child(i);
		}
	}
	return nullptr;
}

QVector<QTreeWidgetItem *> selectedTerminalTreeItems(const QTreeWidget *tree)
{
	QVector<QTreeWidgetItem *> items_;
	for (QTreeWidgetItem *item_ : tree->selectedItems()) {
		const int type_ = item_->data(0, TerminalNavigatorDockWidget::TypeRole).toInt();
		if (type_ == TerminalNavigatorDockWidget::TerminalItem
			|| type_ == TerminalNavigatorDockWidget::TerminalLevelItem
			|| type_ == TerminalNavigatorDockWidget::FreeTerminalItem) {
			items_ << item_;
		}
	}
	return items_;
}

TerminalStrip *TerminalNavigatorDockWidget::stripForUuid(const QUuid &uuid) const
{
	if (!m_project || uuid.isNull()) {
		return nullptr;
	}
	for (TerminalStrip *strip_ : m_project->terminalStrip()) {
		if (strip_ && strip_->uuid() == uuid) {
			return strip_;
		}
	}
	return nullptr;
}

QSharedPointer<PhysicalTerminal> TerminalNavigatorDockWidget::blockForUuids(
		const QUuid &strip_uuid, const QUuid &physical_uuid) const
{
	TerminalStrip *strip_ = stripForUuid(strip_uuid);
	if (!strip_ || physical_uuid.isNull()) {
		return {};
	}
	return strip_->physicalTerminal(physical_uuid);
}

QVector<QSharedPointer<PhysicalTerminal>> TerminalNavigatorDockWidget::selectedBlocks() const
{
	QVector<QSharedPointer<PhysicalTerminal>> blocks_;
	for (QTreeWidgetItem *item_ : selectedTerminalTreeItems(ui->m_tree_view)) {
		const int type_ = item_->data(0, TypeRole).toInt();
		if (type_ == FreeTerminalItem) {
			continue;
		}
		const auto block_ = blockForUuids(item_->data(0, StripUuidRole).toUuid(),
										  item_->data(0, PhysicalUuidRole).toUuid());
		if (block_ && !blocks_.contains(block_)) {
			blocks_ << block_;
		}
	}
	return blocks_;
}

QVector<QSharedPointer<RealTerminal>> TerminalNavigatorDockWidget::selectedTerminals() const
{
	QVector<QSharedPointer<RealTerminal>> terminals_;
	if (!m_project) {
		return terminals_;
	}
	for (QTreeWidgetItem *item_ : selectedTerminalTreeItems(ui->m_tree_view))
	{
		const int type_ = item_->data(0, TypeRole).toInt();
		if (type_ == FreeTerminalItem) {
			if (Element *element_ = TerminalNavigator::freeTerminalElementForUuid(
						m_project, item_->data(0, UuidRole).toUuid())) {
				if (auto *terminal_ = qobject_cast<TerminalElement *>(element_)) {
					const auto real_ = terminal_->realTerminal();
					if (real_ && !terminals_.contains(real_)) {
						terminals_ << real_;
					}
				}
			}
			continue;
		}
		if (type_ == TerminalLevelItem) {
			const auto real_ = TerminalNavigator::realTerminalForUuid(
						m_project, item_->data(0, UuidRole).toUuid());
			if (real_ && !terminals_.contains(real_)) {
				terminals_ << real_;
			}
			continue;
		}
		const auto block_ = blockForUuids(item_->data(0, StripUuidRole).toUuid(),
										  item_->data(0, PhysicalUuidRole).toUuid());
		if (!block_) {
			continue;
		}
		for (const auto &real_ : block_->realTerminals()) {
			if (real_ && !terminals_.contains(real_)) {
				terminals_ << real_;
			}
		}
	}
	return terminals_;
}

QVector<Element *> TerminalNavigatorDockWidget::selectedFreeElements() const
{
	QVector<Element *> elements_;
	if (!m_project) {
		return elements_;
	}
	for (QTreeWidgetItem *item_ : selectedTerminalTreeItems(ui->m_tree_view)) {
		if (item_->data(0, TypeRole).toInt() != FreeTerminalItem) {
			continue;
		}
		if (Element *element_ = TerminalNavigator::freeTerminalElementForUuid(
					m_project, item_->data(0, UuidRole).toUuid())) {
			if (!elements_.contains(element_)) {
				elements_ << element_;
			}
		}
	}
	return elements_;
}

bool TerminalNavigatorDockWidget::isTerminalTreeItem(const QTreeWidgetItem *item) const
{
	if (!item) {
		return false;
	}
	const int type_ = item->data(0, TypeRole).toInt();
	return type_ == TerminalItem || type_ == TerminalLevelItem;
}

void TerminalNavigatorDockWidget::appendDragUuids(const QTreeWidgetItem *item,
												  QSet<QUuid> &seen,
												  QVector<QUuid> &uuids) const
{
	if (!item) {
		return;
	}
	const int type_ = item->data(0, TypeRole).toInt();
	if (type_ == TerminalLevelItem) {
		const QUuid uuid_ = item->data(0, UuidRole).toUuid();
		if (!uuid_.isNull() && !seen.contains(uuid_)) {
			seen.insert(uuid_);
			uuids << uuid_;
		}
		return;
	}
	if (type_ != TerminalItem) {
		return;
	}
	const auto block_ = blockForUuids(item->data(0, StripUuidRole).toUuid(),
									  item->data(0, PhysicalUuidRole).toUuid());
	if (!block_) {
		return;
	}
	for (const auto &real_ : block_->realTerminals()) {
		if (!real_) {
			continue;
		}
		const QUuid uuid_ = real_->elementUuid();
		if (!uuid_.isNull() && !seen.contains(uuid_)) {
			seen.insert(uuid_);
			uuids << uuid_;
		}
	}
}

void TerminalNavigatorDockWidget::appendSelectedDragUuids(
		const QTreeWidgetItem *item, QSet<QUuid> &seen, QVector<QUuid> &uuids) const
{
	if (!item) {
		return;
	}
	if (item->isSelected()) {
		appendDragUuids(item, seen, uuids);
	}
	for (int i_ = 0 ; i_ < item->childCount() ; ++i_) {
		appendSelectedDragUuids(item->child(i_), seen, uuids);
	}
}

QVector<QUuid> TerminalNavigatorDockWidget::dragUuidsForSelection() const
{
	QVector<QUuid> uuids_;
	QSet<QUuid> seen_;
	for (int i_ = 0 ; i_ < ui->m_tree_view->topLevelItemCount() ; ++i_) {
		appendSelectedDragUuids(ui->m_tree_view->topLevelItem(i_), seen_, uuids_);
	}
	return uuids_;
}

QVector<QUuid> TerminalNavigatorDockWidget::dragUuidsForItem(
		const QTreeWidgetItem *item) const
{
	QVector<QUuid> uuids_;
	QSet<QUuid> seen_;
	appendDragUuids(item, seen_, uuids_);
	return uuids_;
}

void TerminalNavigatorDockWidget::enforceSelectionScope()
{
	if (m_adjusting_selection) {
		return;
	}
	const auto selected_ = ui->m_tree_view->selectedItems();
	if (selected_.size() <= 1) {
		return;
	}
	QUuid strip_uuid_;
	bool valid_ = true;
	bool first_ = true;
	for (const QTreeWidgetItem *item_ : selected_) {
		if (!isTerminalTreeItem(item_)) {
			valid_ = false;
			break;
		}
		const QUuid item_strip_ = item_->data(0, StripUuidRole).toUuid();
		if (item_strip_.isNull()) {
			valid_ = false;
			break;
		}
		if (first_) {
			strip_uuid_ = item_strip_;
			first_ = false;
		} else if (item_strip_ != strip_uuid_) {
			valid_ = false;
			break;
		}
	}
	if (valid_) {
		return;
	}
	QTreeWidgetItem *target_ = ui->m_tree_view->currentItem();
	if (!target_ || !selected_.contains(target_)) {
		target_ = selected_.last();
	}
	m_adjusting_selection = true;
	ui->m_tree_view->clearSelection();
	if (target_) {
		target_->setSelected(true);
		ui->m_tree_view->setCurrentItem(target_);
	}
	m_adjusting_selection = false;
}

bool TerminalNavigatorDockWidget::eventFilter(QObject *watched, QEvent *event)
{
	if (watched != ui->m_tree_view->viewport()) {
		return QDockWidget::eventFilter(watched, event);
	}
	switch (event->type())
	{
		case QEvent::MouseButtonPress:
		{
			auto *me_ = static_cast<QMouseEvent *>(event);
			m_drag_candidate = false;
			m_drag_uuids.clear();
			if (me_->button() != Qt::LeftButton) {
				break;
			}
			QTreeWidgetItem *item_ = ui->m_tree_view->itemAt(me_->pos());
			if (!isTerminalTreeItem(item_)) {
				break;
			}
			m_drag_start_pos = me_->pos();
			m_drag_uuids = item_->isSelected()
					? dragUuidsForSelection() : dragUuidsForItem(item_);
			m_drag_candidate = !m_drag_uuids.isEmpty();
			break;
		}
		case QEvent::MouseMove:
		{
			auto *me_ = static_cast<QMouseEvent *>(event);
			if (!m_drag_candidate
				|| !(me_->buttons() & Qt::LeftButton)
				|| (me_->pos() - m_drag_start_pos).manhattanLength()
						< QApplication::startDragDistance()) {
				break;
			}
			const QVector<QUuid> drag_uuids_ = m_drag_uuids;
			m_drag_candidate = false;
			m_drag_uuids.clear();
			if (drag_uuids_.isEmpty()) {
				break;
			}
			auto *drag_ = new QDrag(ui->m_tree_view);
			drag_->setMimeData(TerminalNavigator::mimeDataForUuids(drag_uuids_));
			const auto drag_real_ = TerminalNavigator::realTerminalForUuid(
				m_project, drag_uuids_.first());
			drag_->setPixmap(drag_real_
							 ? TerminalIcons::terminal(drag_real_).pixmap(16, 16)
							 : QET::Icons::ElementTerminal.pixmap(16, 16));
			drag_->exec(Qt::CopyAction);
			return true;
		}
		default:
			break;
	}
	return QDockWidget::eventFilter(watched, event);
}

void TerminalNavigatorDockWidget::actionNewTerminal(QTreeWidgetItem *item_)
{
	if (!m_project || m_project->isReadOnly()) {
		return;
	}
	QString installation_, location_, group_;
	TerminalStrip *preset_strip_ = nullptr;
	if (item_) {
		const int type_ = item_->data(0, TypeRole).toInt();
		if (type_ == StripItem) {
			preset_strip_ = stripForUuid(item_->data(0, UuidRole).toUuid());
			if (preset_strip_) {
				installation_ = preset_strip_->installation();
				location_ = preset_strip_->location();
				group_ = preset_strip_->name();
			}
		} else if (type_ == LocationItem) {
			location_ = item_->data(0, RawRole).toString();
			if (item_->parent()) {
				installation_ = item_->parent()->data(0, RawRole).toString();
			}
		} else if (type_ == InstallationItem) {
			installation_ = item_->data(0, RawRole).toString();
		}
	}

		//A sheet which names its installation or location gives them to the dialog
	if (Diagram *diagram_ = activeDiagram()) {
		const QString sheet_installation_ =
				diagram_->border_and_titleblock.plant().trimmed();
		const QString sheet_location_ =
				diagram_->border_and_titleblock.locmach().trimmed();
		if (!sheet_installation_.isEmpty()) {
			installation_ = sheet_installation_;
		}
		if (!sheet_location_.isEmpty()) {
			location_ = sheet_location_;
		}
	}

	NewTerminalDialog dialog_(m_project, this, installation_, location_, preset_strip_);
	if (dialog_.exec() != QDialog::Accepted || dialog_.terminals().isEmpty()) {
		return;
	}
	auto *command_ = new CreateTerminalCommand(m_project,
											   dialog_.installation(),
											   dialog_.location(),
											   dialog_.groupName(),
											   dialog_.terminals(),
											   dialog_.existingStrip());
	m_project->undoStack()->push(command_);
}

void TerminalNavigatorDockWidget::actionNumberingFromClicked()
{
	actionNumbering(ui->m_tree_view->currentItem());
}

void TerminalNavigatorDockWidget::actionEditProperties()
{
	if (!m_project || m_project->isReadOnly()) {
		return;
	}
	const auto terminals_ = selectedTerminals();
	if (terminals_.isEmpty()) {
		return;
	}
	const bool single_ = terminals_.size() == 1;
	ElementData first_data_;
	if (terminals_.first()->isSpare()) {
		first_data_ = terminals_.first()->spareData();
	} else if (Element *element_ = terminals_.first()->element()) {
		first_data_ = element_->elementData();
	}
	TerminalPropertiesDialog dialog_(first_data_, single_, this);
	if (dialog_.exec() != QDialog::Accepted) {
		return;
	}

		//A label may not be used twice in the same terminal group
	QHash<RealTerminal *, QString> proposed_labels_;
	QSet<TerminalStrip *> affected_strips_;
	for (const auto &real_ : terminals_)
	{
		if (!real_ || !real_->parentStrip()) {
			continue;
		}
		const ElementData old_data_ = real_->isSpare()
				? real_->spareData()
				: (real_->element() ? real_->element()->elementData() : ElementData());
		const ElementData new_data_ = dialog_.applyTo(old_data_);
		const QString old_label_ = old_data_.m_informations.value(QStringLiteral("label")).toString();
		const QString new_label_ = new_data_.m_informations.value(QStringLiteral("label")).toString();
		if (old_label_ != new_label_) {
			proposed_labels_.insert(real_.data(), new_label_);
			affected_strips_.insert(real_->parentStrip());
		}
	}
	if (!proposed_labels_.isEmpty())
	{
		QVector<TerminalNumbering::LabelConflict> conflicts_;
		for (TerminalStrip *strip_ : std::as_const(affected_strips_)) {
			conflicts_ += TerminalNumbering::duplicateLabels(strip_, proposed_labels_);
		}
		if (!conflicts_.isEmpty())
		{
			QStringList lines_;
			for (int i_ = 0 ; i_ < conflicts_.size() && i_ < 5 ; ++i_) {
				const auto &conflict_ = conflicts_.at(i_);
				QString suggestion_;
				if (conflict_.strip) {
					QString prefix_ = conflict_.label;
					const int colon_ = prefix_.lastIndexOf(QLatin1Char(':'));
					prefix_ = colon_ >= 0 ? prefix_.left(colon_ + 1) : QString();
					if (!prefix_.isEmpty()) {
						suggestion_ = QStringLiteral(" (")
								+ tr("next free: %1")
									  .arg(TerminalNumbering::suggestedFreeLabel(
										  conflict_.strip, prefix_))
								+ QStringLiteral(")");
					}
				}
				lines_ << tr("\"%1\" in terminal group \"%2\"%3")
							  .arg(conflict_.label,
								   conflict_.strip ? conflict_.strip->name() : QString(),
								   suggestion_);
			}
			QMessageBox::warning(
				this, tr("Duplicate terminal label"),
				tr("The label is already used in the terminal group:") + QStringLiteral("\\n")
					+ lines_.join(QLatin1Char('\\n')));
			return;
		}
	}

	auto *macro_ = new QUndoCommand(tr("Modify terminal properties"));
	for (const auto &real_ : terminals_)
	{
		if (!real_) {
			continue;
		}
		Element *element_ = real_->element();
		if (real_->isSpare())
		{
			const auto old_data_ = real_->spareData();
			const auto new_data_ = dialog_.applyTo(old_data_);
			if (new_data_ != old_data_) {
				new ChangeSpareTerminalDataCommand(real_, new_data_, macro_);
			}
		} else if (element_) {
			const auto old_data_ = element_->elementData();
			const auto new_data_ = dialog_.applyTo(old_data_);
			if (new_data_ != old_data_) {
				new ChangeElementDataCommand(element_, new_data_, macro_);
			}
		}
	}
	if (macro_->childCount() > 0) {
		m_project->undoStack()->push(macro_);
	} else {
		delete macro_;
	}
}

void TerminalNavigatorDockWidget::actionNumbering(QTreeWidgetItem *item_)
{
	if (!m_project || m_project->isReadOnly()) {
		return;
	}
	TerminalStrip *context_strip_ = nullptr;
	if (item_) {
		const int type_ = item_->data(0, TypeRole).toInt();
		if (type_ == StripItem) {
			context_strip_ = stripForUuid(item_->data(0, UuidRole).toUuid());
		} else if (type_ == TerminalItem || type_ == TerminalLevelItem) {
			context_strip_ = stripForUuid(item_->data(0, StripUuidRole).toUuid());
		}
	}
	const auto selected_ = selectedTerminals();
	if (!context_strip_) {
		for (const auto &real_ : selected_) {
			if (real_ && real_->parentStrip()) {
				context_strip_ = real_->parentStrip();
				break;
			}
		}
	}
	NavigatorNumberingDialog dialog_(m_project, selected_, context_strip_, this);
	dialog_.exec();
}

void TerminalNavigatorDockWidget::actionShowOnFolio()
{
	const auto terminals_ = selectedTerminals();
	for (const auto &real_ : terminals_) {
		if (real_ && !real_->isSpare() && real_->element()) {
			TerminalNavigator::showElementOnFolio(real_->element());
			return;
		}
	}
}

void TerminalNavigatorDockWidget::actionOpenManager(QTreeWidgetItem *item_)
{
	if (!m_project) {
		return;
	}
	TerminalStrip *strip_ = nullptr;
	if (item_) {
		const int type_ = item_->data(0, TypeRole).toInt();
		if (type_ == StripItem) {
			strip_ = stripForUuid(item_->data(0, UuidRole).toUuid());
		} else if (type_ == TerminalItem || type_ == TerminalLevelItem) {
			strip_ = stripForUuid(item_->data(0, StripUuidRole).toUuid());
		}
	}
	if (!strip_) {
		for (const auto &block_ : selectedBlocks()) {
			if (block_ && block_->terminalStrip()) {
				strip_ = block_->terminalStrip();
				break;
			}
		}
	}
	if (!strip_) {
		return;
	}
	auto *window_ = TerminalStripEditorWindow::instance(m_project, window());
	if (window_) {
		window_->setCurrentStrip(strip_);
		window_->show();
		window_->raise();
	}
}

void TerminalNavigatorDockWidget::actionDeleteFromDrawing()
{
	if (!m_project || m_project->isReadOnly()) {
		return;
	}
	QList<QUndoCommand *> commands_;
	for (const auto &block_ : selectedBlocks())
	{
		if (!block_ || !TerminalNavigator::hasDrawing(block_)) {
			continue;
		}
		TerminalStrip *strip_ = block_->terminalStrip();
		if (!strip_) {
			continue;
		}
		commands_ << new DetachTerminalCommand(strip_, block_);
	}
	if (commands_.isEmpty()) {
		return;
	}
	if (commands_.size() == 1) {
		m_project->undoStack()->push(commands_.first());
	} else {
		m_project->undoStack()->push(new BatchCommand(commands_, tr("Delete terminals from the drawing")));
	}
}

void TerminalNavigatorDockWidget::actionAddToGroup()
{
	if (!m_project || m_project->isReadOnly()) {
		return;
	}
	const auto elements_ = selectedFreeElements();
	QVector<QSharedPointer<RealTerminal>> terminals_;
	for (Element *element_ : elements_) {
		if (auto *terminal_ = qobject_cast<TerminalElement *>(element_)) {
			if (terminal_->realTerminal()) {
				terminals_ << terminal_->realTerminal();
			}
		}
	}
	if (terminals_.isEmpty()) {
		return;
	}
	const auto strips_ = m_project->terminalStrip();
	if (strips_.isEmpty()) {
		QMessageBox::information(this, tr("Add to terminal group"),
								 tr("This project has no terminal group yet. "
									"Create a terminal first."));
		return;
	}
	QStringList names_;
	for (TerminalStrip *strip_ : strips_) {
		if (!strip_) {
			continue;
		}
		names_ << QStringLiteral("%1 / %2 / %3")
					  .arg(folderLabel(strip_->installation(), tr("(no installation)")),
						   folderLabel(strip_->location(), tr("(no location)")),
						   strip_->name());
	}
	bool ok_ = false;
	const QString chosen_ = QInputDialog::getItem(
		this, tr("Add to terminal group"), tr("Terminal group:"),
		names_, 0, false, &ok_);
	if (!ok_ || chosen_.isEmpty()) {
		return;
	}
	const int index_ = names_.indexOf(chosen_);
	if (index_ < 0 || index_ >= strips_.size()) {
		return;
	}
	m_project->undoStack()->push(new AddTerminalToStripCommand(terminals_, strips_.at(index_)));
}

void TerminalNavigatorDockWidget::actionEditInstallation(QTreeWidgetItem *item_)
{
	if (!m_project || m_project->isReadOnly() || !item_) {
		return;
	}
	const QString old_name_ = item_->data(0, RawRole).toString();
	bool accepted_ = false;
	const QString new_name_ = QInputDialog::getText(
		this, tr("Edit installation"), tr("Installation:"),
		QLineEdit::Normal, old_name_, &accepted_).trimmed();
	if (!accepted_ || new_name_ == old_name_.trimmed()) {
		return;
	}
	TerminalNavigator::renameInstallation(m_project, old_name_, new_name_);
}

void TerminalNavigatorDockWidget::actionEditLocation(QTreeWidgetItem *item_)
{
	if (!m_project || m_project->isReadOnly() || !item_) {
		return;
	}
	const QString installation_ = item_->parent()
			? item_->parent()->data(0, RawRole).toString() : QString();
	const QString old_name_ = item_->data(0, RawRole).toString();
	bool accepted_ = false;
	const QString new_name_ = QInputDialog::getText(
		this, tr("Edit location"), tr("Location:"),
		QLineEdit::Normal, old_name_, &accepted_).trimmed();
	if (!accepted_ || new_name_ == old_name_.trimmed()) {
		return;
	}
	TerminalNavigator::renameLocation(m_project, installation_, old_name_, new_name_);
}

void TerminalNavigatorDockWidget::actionEditStrip(QTreeWidgetItem *item_)
{
	if (!m_project || m_project->isReadOnly() || !item_) {
		return;
	}
	TerminalStrip *strip_ = stripForUuid(item_->data(0, UuidRole).toUuid());
	if (!strip_) {
		return;
	}
	const TerminalStripData old_data_ = strip_->data();
	TerminalStripEditDialog dialog_(old_data_, this);
	if (dialog_.exec() != QDialog::Accepted) {
		return;
	}
	const TerminalStripData new_data_ = dialog_.applyTo(old_data_);
	if (new_data_.name() == old_data_.name()
		&& new_data_.installation() == old_data_.installation()
		&& new_data_.location() == old_data_.location()
		&& new_data_.comment() == old_data_.comment()
		&& new_data_.description() == old_data_.description()) {
		return;
	}
	m_project->undoStack()->push(new ChangeTerminalStripData(strip_, new_data_));
}

void TerminalNavigatorDockWidget::actionResetTerminalElement()
{
	if (!m_project || m_project->isReadOnly()) {
		return;
	}
	m_project->setTerminalNavigatorElement(QString());
	TerminalNavigator::setGlobalTerminalElementPath(QString());
}

void TerminalNavigatorDockWidget::actionDeleteTerminal()
{
	if (!m_project || m_project->isReadOnly()) {
		return;
	}
	const auto blocks_ = selectedBlocks();
	const auto free_elements_ = selectedFreeElements();
	if (blocks_.isEmpty() && free_elements_.isEmpty()) {
		return;
	}

	int drawings_count_ = 0;
	for (const auto &block_ : blocks_) {
		drawings_count_ += TerminalNavigator::drawingsOf(block_).size();
	}
	drawings_count_ += free_elements_.size();

	QString question_;
	if (drawings_count_ > 1 || blocks_.size() + free_elements_.size() > 1) {
		question_ = tr("Delete the selected terminals completely: every drawing on every folio and the terminals in their groups?");
	} else if (drawings_count_ == 1) {
		question_ = tr("Delete the terminal completely: its drawing on the folio and the terminal in its group?");
	} else {
		question_ = tr("Delete the selected reserve terminals from their groups?");
	}
	if (QMessageBox::question(this, tr("Delete terminal"),
							  question_ + QStringLiteral("\n\n")
							  + tr("This action can be undone."),
							  QMessageBox::Yes | QMessageBox::No,
							  QMessageBox::No) != QMessageBox::Yes) {
		return;
	}

	QList<QUndoCommand *> commands_;
	for (const auto &block_ : blocks_) {
		if (!block_) {
			continue;
		}
		commands_ << new RemoveTerminalCommand(block_->terminalStrip(), block_);
	}
	if (!free_elements_.isEmpty()) {
		commands_ += TerminalNavigator::deleteElementCommands(free_elements_, nullptr);
	}
	if (commands_.isEmpty()) {
		return;
	}
	if (commands_.size() == 1) {
		m_project->undoStack()->push(commands_.first());
	} else {
		m_project->undoStack()->push(new BatchCommand(commands_, tr("Delete terminals")));
	}
}

void TerminalNavigatorDockWidget::showContextMenu(const QPoint &pos)
{
	if (!m_project) {
		return;
	}
	QTreeWidgetItem *clicked_ = ui->m_tree_view->itemAt(pos);
	if (clicked_ && !clicked_->isSelected()) {
		ui->m_tree_view->clearSelection();
		clicked_->setSelected(true);
		ui->m_tree_view->setCurrentItem(clicked_);
	}
	const bool editable_ = !m_project->isReadOnly();
	const int clicked_type_ = clicked_ ? clicked_->data(0, TypeRole).toInt() : 0;
		//A reload can replace the items while the context menu's event loop is
		//running, so keep a stable key instead of a raw QTreeWidgetItem pointer.
	const QString clicked_key_ = clicked_ ? itemKey(clicked_) : QString();
	const bool had_clicked_ = clicked_ != nullptr;

	QMenu menu_(this);
	if (editable_
		&& (clicked_type_ == RootItem || clicked_type_ == InstallationItem
			|| clicked_type_ == LocationItem || clicked_type_ == StripItem
			|| clicked_type_ == FreeGroupItem || clicked_type_ == 0)) {
		auto *new_action_ = menu_.addAction(TerminalIcons::newTerminal(),
											tr("New terminal..."));
		connect(new_action_, &QAction::triggered, this,
				[this, clicked_key_, had_clicked_] {
			QTreeWidgetItem *item_ = clicked_key_.isEmpty()
					? nullptr : itemForKey(clicked_key_);
			if (had_clicked_ && !item_) {
				return;
			}
			actionNewTerminal(item_);
		});
	}

	if (editable_ && clicked_)
	{
		if (clicked_type_ == InstallationItem) {
			auto *edit_action_ = menu_.addAction(tr("Edit installation..."));
			connect(edit_action_, &QAction::triggered, this, [this, clicked_key_] {
				if (QTreeWidgetItem *item_ = itemForKey(clicked_key_)) {
					actionEditInstallation(item_);
				}
			});
		} else if (clicked_type_ == LocationItem) {
			auto *edit_action_ = menu_.addAction(tr("Edit location..."));
			connect(edit_action_, &QAction::triggered, this, [this, clicked_key_] {
				if (QTreeWidgetItem *item_ = itemForKey(clicked_key_)) {
					actionEditLocation(item_);
				}
			});
		} else if (clicked_type_ == StripItem) {
			auto *edit_action_ = menu_.addAction(tr("Edit terminal group..."));
			connect(edit_action_, &QAction::triggered, this, [this, clicked_key_] {
				if (QTreeWidgetItem *item_ = itemForKey(clicked_key_)) {
					actionEditStrip(item_);
				}
			});
		}
	}

	if (clicked_) {
		const bool has_children_ = clicked_->childCount() > 0;
		const bool expanded_ = clicked_->isExpanded();
		auto *unfold_action_ = menu_.addAction(TerminalIcons::expand(),
											   tr("Unfold below"));
		unfold_action_->setEnabled(has_children_ && !expanded_);
		unfold_action_->setToolTip(
			tr("Unfold this item and everything below it"));
		connect(unfold_action_, &QAction::triggered, this, [this, clicked_key_] {
			if (QTreeWidgetItem *item_ = itemForKey(clicked_key_)) {
				setSubtreeExpanded(item_, true);
			}
		});
		auto *fold_action_ = menu_.addAction(TerminalIcons::collapse(),
											 tr("Fold below"));
		fold_action_->setEnabled(has_children_ && expanded_);
		fold_action_->setToolTip(
			tr("Fold this item and everything below it"));
		connect(fold_action_, &QAction::triggered, this, [this, clicked_key_] {
			if (QTreeWidgetItem *item_ = itemForKey(clicked_key_)) {
				setSubtreeExpanded(item_, false);
			}
		});
		menu_.addSeparator();
	}

	if (editable_
		&& (clicked_type_ == RootItem || clicked_type_ == InstallationItem
			|| clicked_type_ == LocationItem || clicked_type_ == StripItem
			|| clicked_type_ == FreeGroupItem || clicked_type_ == 0
			|| !selectedTerminals().isEmpty())) {
		auto *number_action_ = menu_.addAction(tr("Numbering..."));
		connect(number_action_, &QAction::triggered, this,
				[this, clicked_key_, had_clicked_] {
			QTreeWidgetItem *item_ = clicked_key_.isEmpty()
					? nullptr : itemForKey(clicked_key_);
			if (had_clicked_ && !item_) {
				return;
			}
			actionNumbering(item_);
		});
	}
	if (editable_) {
		menu_.addSeparator();
		auto *reset_action_ = menu_.addAction(tr("Reset terminal element"));
		reset_action_->setToolTip(
			tr("Forget the chosen terminal element and use the built-in terminal symbol"));
		connect(reset_action_, &QAction::triggered, this,
				&TerminalNavigatorDockWidget::actionResetTerminalElement);
	}

	if (editable_ && !selectedTerminals().isEmpty()) {
		auto *properties_action_ = menu_.addAction(tr("Properties..."));
		connect(properties_action_, &QAction::triggered, this,
				&TerminalNavigatorDockWidget::actionEditProperties);
	}

	bool has_drawn_ = false;
	for (const auto &real_ : selectedTerminals()) {
		if (real_ && !real_->isSpare() && real_->element()) {
			has_drawn_ = true;
			break;
		}
	}
	if (has_drawn_) {
		auto *show_action_ = menu_.addAction(tr("Show on folio"));
		connect(show_action_, &QAction::triggered, this,
				&TerminalNavigatorDockWidget::actionShowOnFolio);
	}

	if (clicked_type_ == StripItem || clicked_type_ == TerminalItem
		|| clicked_type_ == TerminalLevelItem) {
		auto *manager_action_ = menu_.addAction(QET::Icons::TerminalStrip,
												tr("Open in terminal block manager"));
		connect(manager_action_, &QAction::triggered, this, [this, clicked_key_] {
			if (QTreeWidgetItem *item_ = itemForKey(clicked_key_)) {
				actionOpenManager(item_);
			}
		});
	}

	const auto blocks_ = selectedBlocks();
	const auto free_elements_ = selectedFreeElements();
	if (editable_ && !free_elements_.isEmpty()) {
		auto *add_action_ = menu_.addAction(tr("Add to terminal group..."));
		connect(add_action_, &QAction::triggered, this,
				&TerminalNavigatorDockWidget::actionAddToGroup);
	}

	if (editable_ && (!blocks_.isEmpty() || !free_elements_.isEmpty()))
	{
		menu_.addSeparator();
		QMenu *delete_menu_ = menu_.addMenu(tr("Delete"));
		bool any_drawn_ = false;
		for (const auto &block_ : blocks_) {
			if (TerminalNavigator::hasDrawing(block_)) {
				any_drawn_ = true;
				break;
			}
		}
		auto *detach_action_ = delete_menu_->addAction(
			tr("Delete from drawing only"));
		detach_action_->setEnabled(any_drawn_);
		detach_action_->setToolTip(
			tr("Remove the symbol from the folio; the terminal stays in its group as reserve terminal"));
		connect(detach_action_, &QAction::triggered, this,
				&TerminalNavigatorDockWidget::actionDeleteFromDrawing);
		auto *delete_action_ = delete_menu_->addAction(tr("Delete terminal"));
		connect(delete_action_, &QAction::triggered, this,
				&TerminalNavigatorDockWidget::actionDeleteTerminal);
	}

	if (!menu_.isEmpty()) {
		menu_.exec(ui->m_tree_view->viewport()->mapToGlobal(pos));
	}
}
