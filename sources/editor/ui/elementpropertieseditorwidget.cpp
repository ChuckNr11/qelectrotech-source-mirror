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
#include "elementpropertieseditorwidget.h"

#include <qet.h>
#include <qetapp.h>
#include <qetdiagrameditor.h>
#include <qetinformation.h>
#include <qetproject.h>
#include <drawinglayers/drawinglayers.h>
#include <TerminalStrip/terminalcatalog.h>
#include <TerminalStrip/terminalcolor.h>
#include "qetgraphicsitem/terminal.h"
#include <TerminalStrip/realterminal.h>
#include <editor/graphicspart/partterminal.h>
#include "ui_elementpropertieseditorwidget.h"

#include <qet.h>
#include <QItemDelegate>
#include <QComboBox>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QTableWidgetItem>
#include <QHeaderView>
#include <QScrollBar>
#include <QWheelEvent>
#include <QTableWidget>
#include <QGraphicsScene>
#include <QCheckBox>
#include <QGroupBox>
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QGridLayout>
#include <QStackedWidget>
#include <QScrollArea>
#include <QIcon>
#include <QLabel>
#include <QLocale>
#include <QRegularExpression>
#include <QPushButton>
#include <QClipboard>
#include <QApplication>
#include <QFontDialog>
#include <QFont>
#include <QLineEdit>
#include <QSplitter>
#include <QShortcut>
#include <QMenu>
#include <QRegularExpressionValidator>
#include <QInputDialog>
#include <QMessageBox>
#include <QTreeWidgetItem>

QWidget* EditorDelegate::createEditor(QWidget *parent,
		      const QStyleOptionViewItem &option,
			  const QModelIndex &index) const
{
	if(index.column() == 1)
	{
		const QString key = index.sibling(index.row(), 0)
								.data(Qt::UserRole).toString();
			if (QETInformation::isNumericInfoKey(key))
		{
			auto *line_edit = new QLineEdit(parent);
			auto *validator = new QETInformation::NumericInfoValidator(key, line_edit);
			line_edit->setValidator(validator);
			line_edit->setPlaceholderText(tr("e.g. 80.5"));
			line_edit->setToolTip(tr("Decimal number with a dot as separator (e.g. 80.5)"));
			return line_edit;
		}

		return QItemDelegate::createEditor(parent, option, index);
	}
	return nullptr;
}

namespace {
/**
 * @brief leadingNumber
 * Extract the first number of a text like "2,5 mm²" or "5.1 mm - WAGO".
 * The comma and the dot are both accepted as decimal separator.
 * @return the number, or 0 if the text is empty or has no number.
 */
double leadingNumber(const QString &text)
{
	static const QRegularExpression re(QStringLiteral("(\\d+(?:[.,]\\d+)?)"));
	const auto match = re.match(text);
	if (!match.hasMatch())
		return 0;
	auto number = match.captured(1);
	number.replace(QLatin1Char(','), QLatin1Char('.'));
	return number.toDouble();
}

/// The manufacturer combo box of the terminal group box, created by the code.
QComboBox *manufacturerCombo(QWidget *width_cb)
{
	return width_cb->parentWidget()->findChild<QComboBox *>(QStringLiteral("m_terminal_manufacturer_cb"));
}

/// Insert a "Manufacturer" row in the grid layout of the terminal group box, just before the width row.
QComboBox *createManufacturerCombo(QComboBox *width_cb)
{
	auto *parent_ = width_cb->parentWidget();
	auto *grid_ = qobject_cast<QGridLayout *>(parent_ ? parent_->layout() : nullptr);
	if (!grid_)
		return nullptr;

	int row_ = 0, column_ = 0, row_span_ = 0, column_span_ = 0;
	const auto index_ = grid_->indexOf(width_cb);
	if (index_ < 0)
		return nullptr;
	grid_->getItemPosition(index_, &row_, &column_, &row_span_, &column_span_);

	//Move down the rows from the width row
	QList<QPair<QWidget *, QPair<int,int>>> moved_;
	for (int i = 0; i < grid_->count(); ++i) {
		int r = 0, c = 0, rs = 0, cs = 0;
		grid_->getItemPosition(i, &r, &c, &rs, &cs);
		if (r >= row_ && grid_->itemAt(i)->widget()) {
			moved_.append({grid_->itemAt(i)->widget(), {r, c}});
		}
	}
	for (const auto &m : moved_) {
		grid_->removeWidget(m.first);
	}
	for (const auto &m : moved_) {
		grid_->addWidget(m.first, m.second.first + 1, m.second.second);
	}

	auto *label_ = new QLabel(QObject::tr("Manufacturer"), parent_);
	auto *cb_ = new QComboBox(parent_);
	cb_->setObjectName(QStringLiteral("m_terminal_manufacturer_cb"));
	grid_->addWidget(label_, row_, 0);
	grid_->addWidget(cb_, row_, 1);
	return cb_;
}

/// Value of a terminal size combo (picked in the list or typed).
double comboValue(const QComboBox *cb)
{
	return leadingNumber(cb->currentText());
}

/// Color of a terminal combo as "#rrggbb" or "#rrggbb/#rrggbb" (empty = none).
/// A text which is not understood keeps the value the combo was loaded with.
QString colorSpec(const QComboBox *cb)
{
	const auto index = cb->findText(cb->currentText());
	if (index >= 0)
		return cb->itemData(index).toString();

	QColor main_, stripe_;
	if (TerminalColor::parse(cb->currentText(), &main_, &stripe_))
		return TerminalColor::toSpec(main_, stripe_);
	return cb->property("origSpec").toString();
}

/// Role of the width combo items holding the label of the catalog entry
const int CatalogEntryRole = Qt::UserRole + 1;

/// Label of the catalog entry selected in the width combo,
/// empty if the width was typed or "None" is selected.
QString catalogEntry(const QComboBox *cb)
{
	const auto index = cb->findText(cb->currentText());
	return index > 0 ? cb->itemData(index, CatalogEntryRole).toString() : QString();
}

/// Select the item of the catalog entry @a label in the width combo.
/// @return false if the combo has no such item
bool selectCatalogEntry(QComboBox *cb, const QString &label)
{
	if (label.isEmpty())
		return false;
	const auto index = cb->findData(label, CatalogEntryRole);
	if (index < 0)
		return false;
	cb->setCurrentIndex(index);
	return true;
}

/// Set a width not tied to a terminal of the catalog (typed, or stored before
/// the catalog entry was) : written as text, so that it doesn't take the first
/// terminal of the catalog with the same width.
void setPlainWidth(QComboBox *cb, double width, const QString &suffix)
{
	if (width <= 0) {
		cb->setCurrentIndex(0);
		return;
	}
	cb->setCurrentText(QLocale().toString(width, 'g', 6) + suffix);
}

/// Set the text of an editable combo : select the item with this value or write the value.
void setComboValue(QComboBox *cb, double value, const QString &suffix)
{
	if (value <= 0) {
		cb->setCurrentIndex(0);
		return;
	}
	for (int i = 1; i < cb->count(); ++i) {
		if (qFuzzyCompare(1 + cb->itemData(i).toDouble(), 1 + value)) {
			cb->setCurrentIndex(i);
			return;
		}
	}
	cb->setCurrentText(QLocale().toString(value, 'g', 6) + suffix);
}
}

/**
 * @brief ElementPropertiesEditorWidget::ElementPropertiesEditorWidget
 * @param data
 * @param parent
 */
ElementPropertiesEditorWidget::ElementPropertiesEditorWidget(ElementData data, QWidget *parent) :
	QDialog(parent),
	ui(new Ui::ElementPropertiesEditorWidget),
	m_data(data)
{
	ui->setupUi(this);
	QET::trackDialogGeometry(this);
	setUpInterface();
	upDateInterface();

	// The size this dialog was remembered with may be older than
	// the settings it shows: never open more cramped than the
	// content asks for, and never larger than the screen
	const QSize hint = sizeHint();
	const QRect avail = screen() ? screen()->availableGeometry()
								 : QRect(0, 0, 1024, 768);
	const int wanted_w = qMin(hint.width(), avail.width() - 40);
	const int wanted_h = qMin(hint.height(), avail.height() - 80);
	if (width() < wanted_w || height() < wanted_h) {
		resize(qMax(width(), wanted_w), qMax(height(), wanted_h));
	}
}

/**
	@brief ElementPropertiesEditorWidget::~ElementPropertiesEditorWidget
	Default destructor
*/
ElementPropertiesEditorWidget::~ElementPropertiesEditorWidget()
{
	delete ui;
}

/**
	@brief ElementPropertiesEditorWidget::upDateInterface
	Update the interface with the current value
*/
void ElementPropertiesEditorWidget::upDateInterface()
{
	ui->m_base_type_cb->setCurrentIndex(
				ui->m_base_type_cb->findData(
					m_data.m_type));
	
	if (m_data.m_type == ElementData::Slave)
	{
		// If PLC Slave, select "Esclave PLC" in state combo (not in type combo)
		if (m_data.m_slave_type == ElementData::PLCSlave) {
			ui->m_state_cb->setCurrentIndex(
						ui->m_state_cb->findData(
							ElementData::PLCSlave));
		} else {
			ui->m_state_cb->setCurrentIndex(
						ui->m_state_cb->findData(
							m_data.m_slave_state));
		}
		ui->m_type_cb->setCurrentIndex (
					ui->m_type_cb->findData(
						m_data.m_slave_type));
		ui->m_number_ctc->setValue(m_data.m_contact_count);
	}
	else if (m_data.m_type == ElementData::Master) {
		ui->m_master_type_cb->setCurrentIndex(
			ui->m_master_type_cb->findData (
				m_data.m_master_type));

		// NEU: Checkbox und Zahlenbox für max_slaves einstellen
		if (m_data.m_max_slaves == -1) {
			ui->max_slaves_checkbox->setChecked(false);
			ui->max_slaves_spinbox->setEnabled(false);
		} else {
			ui->max_slaves_checkbox->setChecked(true);
			ui->max_slaves_spinbox->setEnabled(true);
			ui->max_slaves_spinbox->setValue(m_data.m_max_slaves);
		}

		// Slave contact groups checkbox
		ui->m_slave_groups_checkbox->setChecked(m_data.m_slave_contact_groups_enabled);
		ui->m_slave_groups_table->setEnabled(m_data.m_slave_contact_groups_enabled);
		if (m_data.m_slave_contact_groups_enabled) {
			populateSlaveGroupsTable();
		}

		// PLC configuration
		if (m_data.m_master_type == ElementData::PLC) {
			if (!m_plc_gb) {
				createPlcConfigWidgets();
			}
			m_plc_scroll->setVisible(true);
			ui->max_slaves_checkbox->setVisible(false);
			ui->max_slaves_spinbox->setVisible(false);
			ui->m_slave_groups_checkbox->setVisible(false);
			ui->m_slave_groups_table->setVisible(false);
			populatePlcTable();
		} else {
			if (m_plc_gb)
				m_plc_scroll->setVisible(false);
			ui->max_slaves_checkbox->setVisible(true);
			ui->max_slaves_spinbox->setVisible(true);
			ui->m_slave_groups_checkbox->setVisible(true);
			ui->m_slave_groups_table->setVisible(true);
		}
	} else if (m_data.m_type == ElementData::Terminal) {
		ui->m_terminal_type_cb->setCurrentIndex(
					ui->m_terminal_type_cb->findData(
						m_data.m_terminal_type));
		ui->m_terminal_func_cb->setCurrentIndex(
					ui->m_terminal_func_cb->findData(
						m_data.m_terminal_function));
		ui->m_terminal_form_cb->setCurrentIndex(
					ui->m_terminal_form_cb->findData(
						m_data.m_terminal_form));

		const DiagramContext &info = m_data.m_informations;
		ui->m_auto_num_locked_cb->setChecked(
			QET::infoFlagIsTrue(info.value(QStringLiteral("auto_num_locked")).toString()));
		ui->m_potential_isolating_cb->setChecked(
			QET::infoFlagIsTrue(info.value(QStringLiteral("potential_isolating")).toString()));

		//Section (mm2) and width (mm), stored with the dot as decimal separator
		populateTerminalSizeCombos(
			info.value(RealTerminal::sectionInfoKey()).toString().toDouble(),
			info.value(RealTerminal::widthInfoKey()).toString().toDouble(),
			info.value(RealTerminal::catalogEntryInfoKey()).toString());
		populateTerminalColorCombo(info.value(RealTerminal::colorInfoKey()).toString());
	}

	ui->m_exclude_from_bom_cb->setChecked(
		QET::infoFlagIsTrue(m_data.m_informations.value(QStringLiteral("exclude_from_bom")).toString()));
	const int layer_idx = ui->m_default_layer_cb->findData(m_data.m_default_layer);
	if (layer_idx >= 0) {
		ui->m_default_layer_cb->setCurrentIndex(layer_idx);
	} else {
		ui->m_default_layer_cb->setCurrentText(m_data.m_default_layer);
	}

	on_m_base_type_cb_currentIndexChanged(ui->m_base_type_cb->currentIndex());
}

/**
	@brief ElementPropertiesEditorWidget::setUpInterface
*/
void ElementPropertiesEditorWidget::setUpInterface()
{
		// Type combo box
	ui->m_base_type_cb->addItem (tr("Simple"),  ElementData::Simple);
	ui->m_base_type_cb->addItem (tr("Master"),  ElementData::Master);
	ui->m_base_type_cb->addItem (tr("Slave"), ElementData::Slave);
	ui->m_base_type_cb->addItem (tr("Next sheet reference"),   ElementData::NextReport);
	ui->m_base_type_cb->addItem (tr("Previous sheet reference"), ElementData::PreviousReport);
	ui->m_base_type_cb->addItem (tr("Terminal block"), ElementData::Terminal);
	ui->m_base_type_cb->addItem (tr("Junction"), ElementData::Junction);
	ui->m_base_type_cb->addItem (tr("Thumbnail"), ElementData::Thumbnail);
	ui->m_base_type_cb->addItem (tr("Conductor definition"), ElementData::ConductorDefinition);

		// Default layer combo box (optional, populated from open project(s) + standard layers, editable for new custom layers)
	ui->m_default_layer_cb->setEditable(true);
	ui->m_default_layer_cb->setInsertPolicy(QComboBox::NoInsert);
	ui->m_default_layer_cb->addItem(QString(), QString());

	QSet<QString> seen_layers;
	auto addLayerChoice = [this, &seen_layers](const QString &name, const QString &desc) {
		if (name.isEmpty() || seen_layers.contains(name)) return;
		const DrawingLayers::FixedKind fk = DrawingLayers::fixedKindOf(name);
		if (fk == DrawingLayers::FixedKind::FrameAndTitleBlock ||
			fk == DrawingLayers::FixedKind::WireNumbers ||
			fk == DrawingLayers::FixedKind::SymbolTexts ||
			fk == DrawingLayers::FixedKind::CrossReferences) {
			return;
		}
		seen_layers.insert(name);
		const QString display = desc.isEmpty()
			? name
			: QStringLiteral("%1 - %2").arg(name, desc);
		ui->m_default_layer_cb->addItem(display, name);
	};

	// First collect layers from the currently active project, then other open projects
	for (QETDiagramEditor *ed : QETApp::diagramEditors()) {
		if (QETProject *proj = ed ? ed->currentProject() : nullptr) {
			for (const auto &choice : DrawingLayers::availableLayerChoices(proj->drawingLayers())) {
				addLayerChoice(choice.first, choice.second);
			}
		}
	}
	for (QETProject *proj : QETApp::registeredProjects().values()) {
		if (!proj) continue;
		for (const auto &choice : DrawingLayers::availableLayerChoices(proj->drawingLayers())) {
			addLayerChoice(choice.first, choice.second);
		}
	}
	// Always offer standard fixed layers (50 Graphics, 60 Pictures, 70 Installation symbols, 80 Building)
	for (const DrawingLayers::Layer &fl : DrawingLayers::defaultFixedLayers()) {
		addLayerChoice(fl.name, fl.description);
	}

	if (auto *le = ui->m_default_layer_cb->lineEdit()) {
		le->setPlaceholderText(tr("None (optional, e.g. 70, 80, EDV)"));
		le->setClearButtonEnabled(true);
	}

		// Slave option
	ui->m_state_cb->addItem(tr("Switch normally open"),       ElementData::NO);
	ui->m_state_cb->addItem(tr("Switch normally closed"),        ElementData::NC);
	ui->m_state_cb->addItem(tr("switch"),                ElementData::SW);
	ui->m_state_cb->addItem(tr("Other"),                    ElementData::Other);
	ui->m_state_cb->addItem(tr("PLC slave"),              ElementData::PLCSlave);
	ui->m_type_cb->addItem(tr("Simple"),                    ElementData::SSimple);
	ui->m_type_cb->addItem(tr("Power switch"),                 ElementData::Power);
	ui->m_type_cb->addItem(tr("Switch-on delayed"),         ElementData::DelayOn);
	ui->m_type_cb->addItem(tr("Switch-off delayed"),           ElementData::DelayOff);
	ui->m_type_cb->addItem(tr("Switch-on  and off delayed"), ElementData::delayOnOff);

		//Master option
	ui->m_master_type_cb->addItem(tr("coil"),               ElementData::Coil);
	ui->m_master_type_cb->addItem(tr("Organ of protection"), ElementData::Protection);
	ui->m_master_type_cb->addItem(tr("Switch / button"), ElementData::Commutator);
	ui->m_master_type_cb->addItem(tr("PLC module"),           ElementData::PLC);
	ui->m_master_type_cb->setMinimumWidth(150);

		//Terminal option
	ui->m_terminal_type_cb->addItem(tr("Generic"),    ElementData::TTGeneric);
	ui->m_terminal_type_cb->addItem(tr("Fuse"),      ElementData::TTFuse);
	ui->m_terminal_type_cb->addItem(tr("Sectionable"), ElementData::TTSectional);
	ui->m_terminal_type_cb->addItem(tr("Diode"),        ElementData::TTDiode);
	ui->m_terminal_type_cb->addItem(tr("Ground"),        ElementData::TTGround);
	ui->m_terminal_type_cb->addItem(tr("Anti-parallel diodes"), ElementData::TTAntiParallelDiodes);
	ui->m_terminal_type_cb->addItem(tr("Resistor"),      ElementData::TTResistor);
	ui->m_terminal_type_cb->addItem(tr("Varistor"),      ElementData::TTVaristor);
	ui->m_terminal_type_cb->addItem(tr("Test socket"),   ElementData::TTTestSocket);
	ui->m_terminal_type_cb->addItem(tr("Diode (reversed)"), ElementData::TTDiodeReversed);

	ui->m_terminal_func_cb->addItem(tr("Generic"), ElementData::TFGeneric);
	ui->m_terminal_func_cb->addItem(tr("Phase"),     ElementData::TFPhase);
	ui->m_terminal_func_cb->addItem(tr("Neutral"),    ElementData::TFNeutral);

		//The form the terminal is built as (feed-through, multi-level...),
		//a second choice beside the function type
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormNone),         ElementData::TFormNone);
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormFeedThrough2), ElementData::TFormFeedThrough2);
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormFeedThrough3), ElementData::TFormFeedThrough3);
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormFeedThrough4), ElementData::TFormFeedThrough4);
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormMultiLevel),   ElementData::TFormMultiLevel);
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormSectionable),  ElementData::TFormSectionable);
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormFuse),         ElementData::TFormFuse);
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormBlock),        ElementData::TFormBlock);
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormSensorActuator), ElementData::TFormSensorActuator);
	ui->m_terminal_form_cb->addItem(ElementData::translatedTerminalForm(ElementData::TFormPluggable),    ElementData::TFormPluggable);

	//Disable the edition of the first column of the information tree
	//by this little workaround
	ui->m_tree->setItemDelegate(new EditorDelegate(this));

	// NEU: Checkbox mit der Zahlenbox verbinden (Aktivieren/Deaktivieren)
	connect(ui->max_slaves_checkbox, &QCheckBox::toggled, ui->max_slaves_spinbox, &QWidget::setEnabled);
	connect(ui->max_slaves_spinbox, QOverload<int>::of(&QSpinBox::valueChanged), [this](int) {
		if (ui->m_slave_groups_checkbox->isChecked()) {
			populateSlaveGroupsTable();
		}
	});

	// Connect master type combo box to show/hide PLC configuration
	connect(ui->m_master_type_cb, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int index) {
		auto master_type = ui->m_master_type_cb->itemData(index).value<ElementData::MasterType>();
		if (master_type == ElementData::PLC) {
			if (!m_plc_gb) {
				createPlcConfigWidgets();
			}
			m_plc_scroll->setVisible(true);
			ui->max_slaves_checkbox->setVisible(false);
			ui->max_slaves_spinbox->setVisible(false);
			ui->m_slave_groups_checkbox->setVisible(false);
			ui->m_slave_groups_table->setVisible(false);
			populatePlcTable();
		} else {
			if (m_plc_gb)
				m_plc_scroll->setVisible(false);
			ui->max_slaves_checkbox->setVisible(true);
			ui->max_slaves_spinbox->setVisible(true);
			ui->m_slave_groups_checkbox->setVisible(true);
			ui->m_slave_groups_table->setVisible(true);
		}
	});

	// When "Esclave PLC" is selected in state combo, disable type combo
	connect(ui->m_state_cb, QOverload<int>::of(&QComboBox::currentIndexChanged), [this](int index) {
		bool is_plc = (ui->m_state_cb->itemData(index) == ElementData::PLCSlave);
		ui->m_type_cb->setEnabled(!is_plc);
		if (is_plc) {
			ui->m_type_cb->setCurrentIndex(0);
		}
	});

	// A click on a row of the junction roles points at the connection it is
	// about in the drawing: the row names it in words as well, but the one
	// marked in the symbol is the one which cannot be mistaken (#1500)
	connect(ui->m_junction_roles, &QTableWidget::cellClicked,
		this, [this](int row, int) { junctionConnectionChosen(row); });

	setUpCustomInfo();
	populateTree();
}

/**
	@brief ElementPropertiesEditorWidget::setUpCustomInfo
	The buttons under the information tree that add and remove the
	custom properties of this symbol (discussion #561): every placed
	copy shows them, filled in or not.
*/
void ElementPropertiesEditorWidget::setUpCustomInfo()
{
	m_custom_info_w = new QWidget(this);
	auto *layout = new QHBoxLayout(m_custom_info_w);
	layout->setContentsMargins(0, 0, 0, 0);
	auto *add_pb = new QPushButton(tr("Add a custom property"), m_custom_info_w);
	auto *remove_pb = new QPushButton(tr("Remove the custom property"), m_custom_info_w);
	remove_pb->setEnabled(false);
	layout->addWidget(add_pb);
	layout->addWidget(remove_pb);
	layout->addStretch();
	ui->verticalLayout_4->addWidget(m_custom_info_w);

	connect(add_pb, &QPushButton::clicked,
			this, &ElementPropertiesEditorWidget::addCustomInfo);
	connect(ui->m_tree, &QTreeWidget::currentItemChanged,
			remove_pb, [remove_pb](QTreeWidgetItem *item) {
		remove_pb->setEnabled(item && item->data(0, Qt::UserRole + 1).toBool());
	});
	connect(remove_pb, &QPushButton::clicked, this, [this]() {
		QTreeWidgetItem *item = ui->m_tree->currentItem();
		if (item && item->data(0, Qt::UserRole + 1).toBool())
			delete item;
	});
}

/**
	@brief ElementPropertiesEditorWidget::addCustomInfoRow
	@return a new row of the information tree for the custom property
	@p key, its default value @p value editable
*/
QTreeWidgetItem *ElementPropertiesEditorWidget::addCustomInfoRow(
		const QString &key, const QString &value)
{
	auto *qtwi = new QTreeWidgetItem(ui->m_tree);
	qtwi->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsEditable);
	qtwi->setData(0, Qt::DisplayRole, key);
	qtwi->setData(0, Qt::UserRole, key);
	qtwi->setData(0, Qt::UserRole + 1, true);
	qtwi->setToolTip(0, tr("Custom property: every placed copy of this symbol has it"));
	qtwi->setText(1, value);
	return qtwi;
}

/**
	@brief ElementPropertiesEditorWidget::addCustomInfo
	Ask for the name of a new custom property and add its row. The name
	is turned into a key every version can open: "Address A" is
	"address_a" (@sa QETInformation::toInfoKey)
*/
void ElementPropertiesEditorWidget::addCustomInfo()
{
	bool ok = false;
	const QString name = QInputDialog::getText(
				this, tr("Add a custom property"),
				tr("Name of the property:"), QLineEdit::Normal, QString(), &ok);
	if (!ok) {
		return;
	}
	const QString key = QETInformation::toInfoKey(name);
	if (key.isEmpty()) {
		QMessageBox::warning(this, tr("Add a custom property"),
							 tr("Use letters, numbers, \"-\" or \"_\" in the name."));
		return;
	}

	bool taken = QETInformation::elementCustomInfoKeys({key}).isEmpty();
	for (int i = 0; !taken && i < ui->m_tree->topLevelItemCount(); ++i) {
		taken = ui->m_tree->topLevelItem(i)->data(0, Qt::UserRole).toString() == key;
	}
	if (taken) {
		QMessageBox::warning(this, tr("Add a custom property"),
							 tr("This symbol already has a property \"%1\".").arg(key));
		return;
	}

	QTreeWidgetItem *qtwi = addCustomInfoRow(key, QString());
	ui->m_tree->setCurrentItem(qtwi);
	ui->m_tree->editItem(qtwi, 1);
}

void ElementPropertiesEditorWidget::updateTree()
{
	auto type_ = ui->m_base_type_cb->currentData().value<ElementData::Type>();

	switch (type_) {
		case ElementData::Simple:
			ui->m_tree->setEnabled(true);
			break;
		case ElementData::Thumbnail:
			ui->m_tree->setEnabled(true);
			break;
		case ElementData::NextReport:
			ui->m_tree->setDisabled(true);
			break;
		case ElementData::PreviousReport:
			ui->m_tree->setDisabled(true);
			break;
		case ElementData::ConductorDefinition:
			ui->m_tree->setDisabled(true);
			break;
		case ElementData::Master:
			ui->m_tree->setEnabled(true);
			break;
		case ElementData::Slave:
			ui->m_tree->setEnabled(true);
			break;
		case ElementData::Terminal:
			ui->m_tree->setEnabled(true);
			break;
		case ElementData::Junction:
			ui->m_tree->setEnabled(true);
			break;
		default:
			ui->m_tree->setDisabled(true);
			break;
	}
	if (m_custom_info_w) {
		m_custom_info_w->setEnabled(ui->m_tree->isEnabled());
	}
}

/**
	@brief ElementPropertiesEditorWidget::populateTree
	Create QTreeWidgetItem of the tree widget and populate it
*/
void ElementPropertiesEditorWidget::populateTree()
{	
	const auto keys = QETInformation::elementEditorElementInfoKeys();

	// For PLC Slave: add PLC-specific info keys at the top
	if (m_data.m_type == ElementData::Slave
		&& m_data.m_slave_type == ElementData::PLCSlave)
	{
		QStringList plc_keys = {
			QETInformation::ELMT_PLC_TYPE,
			QETInformation::ELMT_PLC_ADDRESS,
			QETInformation::ELMT_PLC_FUNCTION,
			QETInformation::ELMT_PLC_COMMENT,
			QETInformation::ELMT_PLC_CROSSREF
		};
		for (const QString &key : plc_keys)
		{
			QTreeWidgetItem *qtwi = new QTreeWidgetItem(ui->m_tree);
			qtwi->setFlags(Qt::ItemIsEnabled | Qt::ItemIsEditable);
			qtwi->setData(0, Qt::DisplayRole,
						  QETInformation::translatedInfoKey(key));
			qtwi->setData(0, Qt::UserRole, key);
			qtwi->setText(1, m_data.m_informations.value(key).toString());
			qtwi->setForeground(0, QColor(0, 100, 180));
		}
	}

	for(const QString& key : keys)
	{
		QTreeWidgetItem *qtwi = new QTreeWidgetItem(ui->m_tree);
		qtwi->setFlags(Qt::ItemIsEnabled | Qt::ItemIsEditable);
		qtwi->setData(0, Qt::DisplayRole,
					  QETInformation::translatedInfoKey(key));
		qtwi->setData(0, Qt::UserRole, key);
		qtwi->setText(1, m_data.m_informations.value(key).toString());
		// Adjust column width
		ui->m_tree->resizeColumnToContents(0);
	}

	for (const QString &key : std::as_const(m_data.m_custom_info_keys)) {
		addCustomInfoRow(key, m_data.m_informations.value(key).toString());
	}
}

/**
	@brief ElementPropertiesEditorWidget::populateTerminalSizeCombos
	Fill the section and width combo boxes of the terminal group box
	and select @a section (mm2) and @a width (mm), 0 means "none".
	If the width was chosen in the catalog, @a catalog_entry is the label
	of the entry : its manufacturer and the entry itself are selected,
	not only the first terminal of the catalog with the same width.
	The combo boxes are editable : a value not in the list can be typed.
*/
void ElementPropertiesEditorWidget::populateTerminalSizeCombos(double section, double width, const QString &catalog_entry)
{
	QSignalBlocker blocker(ui->m_terminal_section_cb);
	ui->m_terminal_section_cb->clear();
	ui->m_terminal_section_cb->addItem(tr("None (default)"), 0.0);
	for (const auto section_ : TerminalCatalog::sections()) {
		ui->m_terminal_section_cb->addItem(
			TerminalCatalog::sectionText(section_, tr("%1 mm²").arg(QLocale().toString(section_, 'g', 6))),
			section_);
	}
	setComboValue(ui->m_terminal_section_cb, section, tr(" mm²"));

	auto *man_cb = manufacturerCombo(ui->m_terminal_width_cb);
	if (!man_cb) {
		man_cb = createManufacturerCombo(ui->m_terminal_width_cb);
		if (man_cb) {
			connect(man_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
					this, [this]() { refreshTerminalWidthCombo(); });
		}
	}
	if (man_cb) {
		QSignalBlocker man_blocker(man_cb);
		man_cb->clear();
		man_cb->addItem(tr("All manufacturers"), QString());
		for (const auto &name_ : TerminalCatalog::manufacturers()) {
			man_cb->addItem(name_, name_);
		}
			//Select the manufacturer of the terminal chosen in the catalog
		const auto *entry_ = TerminalCatalog::entryByLabel(catalog_entry);
		const auto entry_index_ = entry_ ? man_cb->findData(QString::fromUtf8(entry_->manufacturer)) : -1;
		man_cb->setCurrentIndex(entry_index_ > 0 ? entry_index_ : 0);
	}
	connect(ui->m_terminal_section_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, [this]() { refreshTerminalWidthCombo(); });
	connect(ui->m_terminal_section_cb->lineEdit(), &QLineEdit::editingFinished,
			this, [this]() { refreshTerminalWidthCombo(); });

	refreshTerminalWidthCombo();
	if (!selectCatalogEntry(ui->m_terminal_width_cb, catalog_entry)) {
		setPlainWidth(ui->m_terminal_width_cb, width, tr(" mm"));
	}
}

/**
	@brief ElementPropertiesEditorWidget::populateTerminalColorCombo
	Fill the color combo box with the palette of the terminal strip
	and select @a spec ("#rrggbb" or "#rrggbb/#rrggbb", empty = none).
	The combo box is editable : a color can be typed as a name or as "#rrggbb".
*/
void ElementPropertiesEditorWidget::populateTerminalColorCombo(const QString &spec)
{
	auto *cb = ui->m_terminal_color_cb;
	cb->setProperty("origSpec", spec);
	cb->clear();
	cb->addItem(tr("None (default)"), QString());
	for (const auto &entry : TerminalColor::palette())
	{
		QColor main_, stripe_;
		TerminalColor::parse(TerminalColor::specOf(entry), &main_, &stripe_);
		cb->addItem(QIcon(TerminalColor::swatch(main_, stripe_)),
					TerminalColor::translatedName(entry),
					TerminalColor::specOf(entry));
	}

	if (spec.isEmpty()) {
		cb->setCurrentIndex(0);
		return;
	}
	const auto index = cb->findData(spec);
	if (index >= 0) {
		cb->setCurrentIndex(index);
	} else {
		//The color is not in the palette, keep it in the list
		QColor main_, stripe_;
		TerminalColor::parse(spec, &main_, &stripe_);
		cb->addItem(QIcon(TerminalColor::swatch(main_, stripe_)), spec, spec);
		cb->setCurrentIndex(cb->count() - 1);
	}
}

/**
	@brief ElementPropertiesEditorWidget::refreshTerminalWidthCombo
	List the manufacturer terminals compatible with the selected section.
	If the section has no match in the catalog (or is not set),
	all the widths are listed. The current width is kept.
*/
void ElementPropertiesEditorWidget::refreshTerminalWidthCombo()
{
	const auto current_width = comboValue(ui->m_terminal_width_cb);
	const auto current_entry = catalogEntry(ui->m_terminal_width_cb);
	const auto section = comboValue(ui->m_terminal_section_cb);

	auto item_text = [](const TerminalCatalog::WidthEntry &entry) {
		return tr("%1 mm").arg(QLocale().toString(entry.mm, 'g', 6))
			   + QStringLiteral(" - ") + QString::fromUtf8(entry.label);
	};

	const auto *man_cb = manufacturerCombo(ui->m_terminal_width_cb);
	const auto manufacturer = man_cb ? man_cb->currentData().toString() : QString();
	auto manufacturer_ok = [&manufacturer](const TerminalCatalog::WidthEntry &entry) {
		return manufacturer.isEmpty() || manufacturer == QString::fromUtf8(entry.manufacturer);
	};

	//Prefer the terminals of the selected section, if the selected manufacturer has some
	bool has_compatible_entry = false;
	if (section > 0) {
		for (const auto &entry : TerminalCatalog::widthEntries()) {
			if (manufacturer_ok(entry) && qFuzzyCompare(1 + entry.section, 1 + section)) {
				has_compatible_entry = true;
				break;
			}
		}
	}

	QSignalBlocker blocker(ui->m_terminal_width_cb);
	ui->m_terminal_width_cb->clear();
	ui->m_terminal_width_cb->addItem(tr("None (default)"), 0.0);
	for (const auto &entry : TerminalCatalog::widthEntries()) {
		if (manufacturer_ok(entry)
			&& (!has_compatible_entry || qFuzzyCompare(1 + entry.section, 1 + section))) {
			ui->m_terminal_width_cb->addItem(item_text(entry), entry.mm);
			ui->m_terminal_width_cb->setItemData(ui->m_terminal_width_cb->count() - 1,
												  QString::fromUtf8(entry.label), CatalogEntryRole);
		}
	}
	if (!selectCatalogEntry(ui->m_terminal_width_cb, current_entry)) {
		setPlainWidth(ui->m_terminal_width_cb, current_width, tr(" mm"));
	}
}

/**
	@brief ElementPropertiesEditorWidget::setConnections
	Tell the dialog which connections the symbol has, so that a junction can
	ask which of them the wire comes in at. The dialog is modal and the symbol
	is edited nowhere else while it is open, so the list is read once, here.
	@param connections the symbol's connections, in any order
*/
void ElementPropertiesEditorWidget::setConnections(const QList<Connection> &connections)
{
	m_connections = connections;
	populateJunctionRoles();
}

/**
	@brief sortConnections
	The rows read as the symbol was drawn: by name, so that the numbered
	connections of a shipped symbol come out "1", "2", "3" rather than in the
	order the file happened to store them, and by position for the ties and
	for the connections a symbol left unnamed.
*/
static void sortConnections(QList<ElementPropertiesEditorWidget::Connection> &connections)
{
	const auto before = [](const ElementPropertiesEditorWidget::Connection &a,
			       const ElementPropertiesEditorWidget::Connection &b) {
		if (a.name != b.name)
		{
			if (a.name.isEmpty()) return false;
			if (b.name.isEmpty()) return true;
				//Numbered names in their number, so that "10" is not
				//read between "1" and "2"
			bool a_number = false, b_number = false;
			const int a_value = a.name.toInt(&a_number);
			const int b_value = b.name.toInt(&b_number);
			if (a_number && b_number && a_value != b_value)
				return a_value < b_value;
			const int by_name = QString::localeAwareCompare(a.name, b.name);
			if (by_name != 0) return by_name < 0;
		}
		if (a.pos.x() != b.pos.x()) return a.pos.x() < b.pos.x();
		return a.pos.y() < b.pos.y();
	};
	std::sort(connections.begin(), connections.end(), before);
}

/**
	@brief ElementPropertiesEditorWidget::populateJunctionRoles
	One row per connection of the symbol, with the role the user gives it:
	which connection the wire comes in at, and which ones it goes on to.
	Nothing is assigned until the user chooses it, so that a junction left
	as it is stays out of the way rather than guessing a source.
*/
void ElementPropertiesEditorWidget::populateJunctionRoles()
{
	ui->m_junction_roles->setRowCount(0);
	if (m_connections.isEmpty()) {
		return;
	}

	QList<Connection> connections = m_connections;
	sortConnections(connections);

		//Which connection holds which role. The role belongs to the symbol
		//and not to this one copy of it, so it is read from the symbol's own
		//kind information; symbols written before the roles moved there still
		//keep them among their element information, which is read as a
		//fallback so they open as they were saved (#1500).
	const auto roleOf = [this](const QString &key) {
		for (const auto &other : std::as_const(m_data.m_other_kind_informations))
			if (other.first == key) return other.second;
		return m_data.m_informations.value(key).toString();
	};
	QHash<QString, QString> role_of;
	for (const QString &key : junctionRoleKeys()) {
		const QString uuid = roleOf(key);
		if (!uuid.isEmpty()) role_of.insert(uuid, key);
	}

		//A name several connections share would not tell them apart, so
		//those rows carry their position too
	QHash<QString, int> names;
	for (const Connection &connection : std::as_const(connections))
		if (!connection.name.isEmpty()) ++names[connection.name];

	ui->m_junction_roles->setRowCount(connections.size());
	int row = 0;
	for (const Connection &connection : std::as_const(connections))
	{
			//The side it sits on, so a row reads as the connection in the
			//drawing it is about even where the symbol draws no names
		QString side;
		if (connection.side == QLatin1String("n")) side = tr("top");
		else if (connection.side == QLatin1String("e")) side = tr("right");
		else if (connection.side == QLatin1String("s")) side = tr("bottom");
		else if (connection.side == QLatin1String("w")) side = tr("left");

		QString text = connection.name;
		if (text.isEmpty()) {
			text = QString::number(row + 1);
		} else if (names.value(connection.name) > 1) {
				//A name several connections share: their position tells
				//them apart where their side may not
			text += QStringLiteral(" (%1, %2)").arg(
				QLocale().toString(connection.pos.x()),
				QLocale().toString(connection.pos.y()));
		} else if (!side.isEmpty()) {
			text += QStringLiteral(" (%1)").arg(side);
		}
		auto *connection_item = new QTableWidgetItem(text);
		connection_item->setFlags(connection_item->flags() & ~Qt::ItemIsEditable);
		connection_item->setData(Qt::UserRole, connection.uuid.toString());
		ui->m_junction_roles->setItem(row, 0, connection_item);

		auto *role = new QComboBox(ui->m_junction_roles);
		role->addItem(tr("Not assigned"), QString());
		const QStringList target_keys = junctionTargetKeys();
		role->addItem(tr("Source"), junctionSourceKey());
		role->addItem(tr("Target 1"), target_keys.at(0));
		role->addItem(tr("Target 2"), target_keys.at(1));
		role->addItem(tr("Target 3"), target_keys.at(2));
		const QString held = role_of.value(connection.uuid.toString());
		if (!held.isEmpty()) {
			role->setCurrentIndex(role->findData(held));
		}
		connect(role, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, [this, row](int) { junctionRoleChanged(row); });
		ui->m_junction_roles->setCellWidget(row, 1, role);
		++row;
	}
	ui->m_junction_roles->resizeColumnsToContents();
}

/**
	@brief ElementPropertiesEditorWidget::junctionConnectionChosen
	Point at the connection the row is about, in the drawing: the dialog sits
	over the symbol, so the row names it in words as well, but the one marked
	in the symbol is the one which cannot be mistaken (#1500).
	@param row the row that was clicked
*/
void ElementPropertiesEditorWidget::junctionConnectionChosen(int row)
{
	const QTableWidgetItem *connection_item = ui->m_junction_roles->item(row, 0);
	if (!connection_item) {
		return;
	}
	const QString uuid = connection_item->data(Qt::UserRole).toString();

	for (const Connection &connection : std::as_const(m_connections))
	{
		if (connection.uuid.toString() != uuid || !connection.item) continue;
			//One at a time: whatever was marked before belongs to nobody
		if (QGraphicsScene *scene = connection.item->scene()) {
			scene->clearSelection();
		}
		connection.item->setSelected(true);
		return;
	}
}

/**
	@brief ElementPropertiesEditorWidget::junctionRoleChanged
	A role belongs to one connection only: the row which has just taken it
	takes it off every other row, so that the wiring list never follows two
	sources. The other combos are set with their signals blocked, so the
	other rows do not answer back.
	@param row the row whose role was changed
*/
void ElementPropertiesEditorWidget::junctionRoleChanged(int row)
{
	auto *given = qobject_cast<QComboBox *>(ui->m_junction_roles->cellWidget(row, 1));
	if (!given) {
		return;
	}
	const QString key = given->currentData().toString();
	if (key.isEmpty()) {
		return;
	}

	for (int other_row = 0 ; other_row < ui->m_junction_roles->rowCount() ; ++other_row)
	{
		if (other_row == row) continue;
		auto *other = qobject_cast<QComboBox *>(ui->m_junction_roles->cellWidget(other_row, 1));
		if (other && other->currentData().toString() == key) {
			const QSignalBlocker blocker(other);
			other->setCurrentIndex(0);
		}
	}

		//And point at the connection it was given to: whoever assigns a
		//role sees which connection of the symbol it belongs to, so the
		//row and the drawing cannot be read as two different things
	junctionConnectionChosen(row);
}

/**
	@brief ElementPropertiesEditorWidget::on_m_buttonBox_accepted
	Action on button accepted : the new information is set
*/
void ElementPropertiesEditorWidget::on_m_buttonBox_accepted()
{
	m_data.m_type = ui->m_base_type_cb->currentData().value<ElementData::Type>();
	const QString typed_layer = ui->m_default_layer_cb->currentText().trimmed();
	const int matched_idx = ui->m_default_layer_cb->findText(typed_layer);
	if (matched_idx >= 0) {
		m_data.m_default_layer = ui->m_default_layer_cb->itemData(matched_idx).toString().trimmed();
	} else {
		m_data.m_default_layer = typed_layer;
	}

	if (m_data.m_type == ElementData::Slave)
	{
		auto state_val = ui->m_state_cb->currentData();
		if (state_val == ElementData::PLCSlave) {
			m_data.m_slave_type = ElementData::PLCSlave;
			m_data.m_slave_state = ElementData::Other;
		} else {
			m_data.m_slave_state = state_val.value<ElementData::SlaveState>();
			m_data.m_slave_type  = ui->m_type_cb->currentData().value<ElementData::SlaveType>();
		}
		m_data.m_contact_count = ui->m_number_ctc->value();
	} else if (m_data.m_type == ElementData::Master)
	{
		m_data.m_master_type = ui->m_master_type_cb->currentData().value<ElementData::MasterType>();

		//If the checkbox is checked, save the number; otherwise, -1 (infinity)
		if ((m_data.m_master_type == ElementData::Coil || m_data.m_master_type == ElementData::Protection || m_data.m_master_type == ElementData::Commutator) && ui->max_slaves_checkbox->isChecked()) {
			m_data.m_max_slaves = ui->max_slaves_spinbox->value();
		} else {
			m_data.m_max_slaves = -1;
		}

		if (m_data.m_master_type == ElementData::PLC) {
			readPlcTable();
		} else {
			readSlaveGroupsFromTable();
		}
	} else if (m_data.m_type == ElementData::Terminal)
	{
		m_data.m_terminal_type = ui->m_terminal_type_cb->currentData().value<ElementData::TerminalType>();
		m_data.m_terminal_function = ui->m_terminal_func_cb->currentData().value<ElementData::TerminalFunction>();
		m_data.m_terminal_form = ui->m_terminal_form_cb->currentData().value<ElementData::TerminalForm>();
	}

		//A junction's roles belong to the symbol and not to this one copy of
		//it, so they are written as kind information -- what a definition
		//carries for every copy of it -- and taken away from the element
		//information, where symbols written before the move kept them: an
		//older symbol is carried over the moment it is saved again (#1500).
		const QStringList role_keys = junctionRoleKeys();
		for (int i = m_data.m_other_kind_informations.size() - 1 ; i >= 0 ; --i) {
			if (role_keys.contains(m_data.m_other_kind_informations.at(i).first)) {
				m_data.m_other_kind_informations.removeAt(i);
			}
		}
		for (const QString &key : role_keys) {
			m_data.m_informations.remove(key);
		}
		if (m_data.m_type == ElementData::Junction)
		{
			for (int row = 0 ; row < ui->m_junction_roles->rowCount() ; ++row)
			{
				const QTableWidgetItem *connection_item = ui->m_junction_roles->item(row, 0);
				auto *role = qobject_cast<QComboBox *>(ui->m_junction_roles->cellWidget(row, 1));
				if (!connection_item || !role) continue;
				const QString key = role->currentData().toString();
				if (key.isEmpty()) continue;
					//The connection's own uuid, which a rename does not touch
				m_data.m_other_kind_informations.append(qMakePair(
					key, connection_item->data(Qt::UserRole).toString()));
			}
		}

	const QStringList old_custom_keys = m_data.m_custom_info_keys;
	m_data.m_custom_info_keys.clear();
	for (QTreeWidgetItem *qtwi : ui->m_tree->invisibleRootItem()->takeChildren())
	{
		if (qtwi->data(0, Qt::UserRole + 1).toBool()) {
			m_data.m_custom_info_keys << qtwi->data(0, Qt::UserRole).toString();
		}
			//Kept as it is, line breaks included: every entry is
			//written back on OK, so taking them out here lost them
			//even when nothing was edited (bugtracker #348).
		m_data.m_informations.addValue(qtwi->data(0, Qt::UserRole).toString(),
									   qtwi->text(1));
	}
		//A custom property removed from the symbol takes its default with it
	for (const QString &key : old_custom_keys) {
		if (!m_data.m_custom_info_keys.contains(key)) {
			m_data.m_informations.remove(key);
		}
	}

	if (m_data.m_type == ElementData::Terminal)
	{
		if (ui->m_auto_num_locked_cb->isChecked())
			m_data.m_informations.addValue(QStringLiteral("auto_num_locked"), QStringLiteral("true"));
		else
			m_data.m_informations.remove(QStringLiteral("auto_num_locked"));

		if (ui->m_potential_isolating_cb->isChecked())
			m_data.m_informations.addValue(QStringLiteral("potential_isolating"), QStringLiteral("true"));
		else
			m_data.m_informations.remove(QStringLiteral("potential_isolating"));

		//Section and width : stored with the dot as decimal separator, whatever the locale
		const auto section_ = comboValue(ui->m_terminal_section_cb);
		if (section_ > 0)
			m_data.m_informations.addValue(RealTerminal::sectionInfoKey(), QString::number(section_, 'g', 6));
		else
			m_data.m_informations.remove(RealTerminal::sectionInfoKey());

		const auto width_ = comboValue(ui->m_terminal_width_cb);
		if (width_ > 0)
			m_data.m_informations.addValue(RealTerminal::widthInfoKey(), QString::number(width_, 'g', 6));
		else
			m_data.m_informations.remove(RealTerminal::widthInfoKey());

			//The terminal chosen in the catalog, its manufacturer and its reference
			//(written only if the user didn't type them, after the tree is read)
		RealTerminal::applyCatalogEntry(m_data.m_informations,
										width_ > 0 ? catalogEntry(ui->m_terminal_width_cb) : QString());

		const auto color_ = colorSpec(ui->m_terminal_color_cb);
		if (!color_.isEmpty())
			m_data.m_informations.addValue(RealTerminal::colorInfoKey(), color_);
		else
			m_data.m_informations.remove(RealTerminal::colorInfoKey());
	}

	if (ui->m_exclude_from_bom_cb->isChecked())
		m_data.m_informations.addValue(QStringLiteral("exclude_from_bom"), QStringLiteral("true"));
	else
		m_data.m_informations.remove(QStringLiteral("exclude_from_bom"));

	this->close();
}

/**
	@brief ElementPropertiesEditorWidget::on_m_base_type_cb_currentIndexChanged
	@param index : Action when combo-box base type index change
*/
void ElementPropertiesEditorWidget::on_m_base_type_cb_currentIndexChanged(int index)
{
	bool slave = false , master = false, terminal = false;

	auto type_ = ui->m_base_type_cb->itemData(index).value<ElementData::Type>();
	if (type_ == ElementData::Slave)
		slave  = true;
	else if (type_ == ElementData::Master)
		master = true;
	else if (type_ == ElementData::Terminal)
		terminal = true;

	ui->m_slave_gb->setVisible(slave);
	ui->m_master_gb->setVisible(master);
	ui->m_terminal_gb->setVisible(terminal);
	ui->m_junction_gb->setVisible(type_ == ElementData::Junction);

		//Every base type whose tree updateTree() enables and whose data
		//ElementScene::toXml() writes. These three checks were never
		//reconciled, which is how Terminal and Thumbnail ended up with a
		//working tree and write path behind a hidden tab.
	ui->tabWidget->setTabVisible(1,
								 (type_ == ElementData::Simple ||
								  type_ == ElementData::Master ||
								  type_ == ElementData::Slave ||
								  type_ == ElementData::Terminal ||
								  type_ == ElementData::Junction ||
								  type_ == ElementData::Thumbnail));

	updateTree();
}

/**
 * @brief ElementPropertiesEditorWidget::on_max_slaves_checkbox_toggled
 * When max_slaves checkbox is unchecked, also uncheck slave groups checkbox
 */
void ElementPropertiesEditorWidget::on_max_slaves_checkbox_toggled(bool checked)
{
	if (!checked && ui->m_slave_groups_checkbox->isChecked()) {
		ui->m_slave_groups_checkbox->setChecked(false);
	}
}

/**
 * @brief ElementPropertiesEditorWidget::on_m_slave_groups_checkbox_toggled
 * When slave groups checkbox is toggled, enable/disable the table
 * Also ensure max_slaves checkbox is checked when enabling groups
 */
void ElementPropertiesEditorWidget::on_m_slave_groups_checkbox_toggled(bool checked)
{
	ui->m_slave_groups_table->setEnabled(checked);

	if (checked && !ui->max_slaves_checkbox->isChecked()) {
		ui->max_slaves_checkbox->setChecked(true);
		if (!m_data.m_slave_contact_groups.isEmpty()) {
			ui->max_slaves_spinbox->setValue(m_data.m_slave_contact_groups.size());
		}
	}

	if (checked) {
		populateSlaveGroupsTable();
	}
}

/**
 * @brief ElementPropertiesEditorWidget::populateSlaveGroupsTable
 * Fill the slave contact groups table from m_data
 */
void ElementPropertiesEditorWidget::populateSlaveGroupsTable()
{
	QSignalBlocker blocker_table(ui->m_slave_groups_table);
	QSignalBlocker blocker_spinbox(ui->max_slaves_spinbox);
	ui->m_slave_groups_table->setRowCount(0);

	int row_count = ui->max_slaves_checkbox->isChecked()
		? ui->max_slaves_spinbox->value() : 0;

	// Adjust the groups list to match the spinbox value
	while (m_data.m_slave_contact_groups.size() < row_count) {
		ElementData::SlaveContactGroup group;
		group.type = ElementData::NO;
		group.subtype = ElementData::SSimple;
		group.contactCount = 1;
		group.terminalCount = 2;
		m_data.m_slave_contact_groups.append(group);
	}
	while (m_data.m_slave_contact_groups.size() > row_count) {
		m_data.m_slave_contact_groups.removeLast();
	}

	// Find max terminal count across all groups to determine T columns
	int max_tc = 0;
	for (const auto &g : m_data.m_slave_contact_groups) {
		max_tc = qMax(max_tc, g.terminalCount);
	}
	max_tc = qMax(max_tc, 2); // at least T1, T2

	// Set up 4 fixed columns + max_tc label columns
	int total_cols = 4 + max_tc;
	ui->m_slave_groups_table->setColumnCount(total_cols);

	// Set T column headers
	for (int t = 0; t < max_tc; ++t) {
		ui->m_slave_groups_table->setHorizontalHeaderItem(
			4 + t, new QTableWidgetItem(tr("T%1").arg(t + 1)));
	}

	// Set column widths for readability
	ui->m_slave_groups_table->horizontalHeader()->setSectionResizeMode(QHeaderView::ResizeToContents);
	ui->m_slave_groups_table->horizontalHeader()->setMinimumSectionSize(60);
	ui->m_slave_groups_table->setColumnWidth(0, 180); // Type
	ui->m_slave_groups_table->setColumnWidth(1, 180); // Subtype
	ui->m_slave_groups_table->setColumnWidth(2, 80);  // Contacts
	ui->m_slave_groups_table->setColumnWidth(3, 80);  // Bornes

	ui->m_slave_groups_table->setRowCount(m_data.m_slave_contact_groups.size());

	for (int i = 0; i < m_data.m_slave_contact_groups.size(); ++i) {
		auto &group = m_data.m_slave_contact_groups[i];

		// Type column
		auto *type_cb = new QComboBox(ui->m_slave_groups_table);
		type_cb->addItem(tr("Switch normally open"), ElementData::NO);
		type_cb->addItem(tr("Switch normally closed"), ElementData::NC);
		type_cb->addItem(tr("switch"), ElementData::SW);
		type_cb->addItem(tr("Other", "fr: Autre"), ElementData::Other);
		type_cb->setCurrentIndex(type_cb->findData(group.type));
		ui->m_slave_groups_table->setCellWidget(i, 0, type_cb);

		// Subtype column
		auto *subtype_cb = new QComboBox(ui->m_slave_groups_table);
		subtype_cb->addItem(tr("Simple"), ElementData::SSimple);
		subtype_cb->addItem(tr("Power switch"), ElementData::Power);
		subtype_cb->addItem(tr("Switch-on delayed"), ElementData::DelayOn);
		subtype_cb->addItem(tr("Switch-off delayed"), ElementData::DelayOff);
		subtype_cb->addItem(tr("Switch-on  and off delayed"), ElementData::delayOnOff);
		subtype_cb->setCurrentIndex(subtype_cb->findData(group.subtype));
		ui->m_slave_groups_table->setCellWidget(i, 1, subtype_cb);

		// Contact count
		auto *contact_ct = new QSpinBox(ui->m_slave_groups_table);
		contact_ct->setMinimum(1);
		contact_ct->setMaximum(20);
		contact_ct->setValue(group.contactCount);
		ui->m_slave_groups_table->setCellWidget(i, 2, contact_ct);

		// When the contact count changes, keep the terminal count in step
		// with it, otherwise the two drift apart (both are edited
		// independently): the stored terminals-per-contact ratio is kept,
		// or the contact type default (2, 3 for a switch) is used when the
		// stored values don't divide evenly (inconsistent legacy data).
		const int old_contacts = group.contactCount;
		const int old_terminals = group.terminalCount;
		connect(contact_ct, QOverload<int>::of(&QSpinBox::valueChanged),
			this, [this, i, old_contacts, old_terminals](int val) {
				if (i < m_data.m_slave_contact_groups.size()) {
					readSlaveGroupsFromTable();
					auto &group = m_data.m_slave_contact_groups[i];
					int per_pole = old_terminals / qMax(1, old_contacts);
					if (per_pole < 1 || old_terminals % qMax(1, old_contacts) != 0)
						per_pole = group.type == ElementData::SW ? 3 : 2;
					else if (group.type == ElementData::SW && per_pole < 3)
						per_pole = 3; //a switch needs common, NC and NO
					group.contactCount = val;
					group.terminalCount = val * per_pole;
					populateSlaveGroupsTable();
				}
		});

		// Terminal count
		auto *terminal_ct = new QSpinBox(ui->m_slave_groups_table);
		terminal_ct->setMinimum(1);
		terminal_ct->setMaximum(20);
		terminal_ct->setValue(group.terminalCount);
		ui->m_slave_groups_table->setCellWidget(i, 3, terminal_ct);

		// When terminal count changes, rebuild the table to update T columns
		connect(terminal_ct, QOverload<int>::of(&QSpinBox::valueChanged),
			this, [this, terminal_ct, i](int val) {
				if (i < m_data.m_slave_contact_groups.size()) {
					m_data.m_slave_contact_groups[i].terminalCount = val;
					readSlaveGroupsFromTable();
					populateSlaveGroupsTable();
				}
			});

		// Auto-generate labels if empty
		QStringList labels = group.labels;
		while (labels.size() < group.terminalCount) {
			labels << tr("T%1").arg(labels.size() + 1);
		}

		// Fill T1..TN columns
		for (int t = 0; t < max_tc; ++t) {
			auto *item = new QTableWidgetItem(
				t < labels.size() ? labels.at(t) : QString());
			if (t >= group.terminalCount) {
				item->setFlags(item->flags() & ~Qt::ItemIsEditable);
				item->setBackground(QBrush(QColor(240, 240, 240)));
			}
			ui->m_slave_groups_table->setItem(i, 4 + t, item);
		}

		// Store updated labels back
		group.labels = labels;
	}
}

/**
 * @brief ElementPropertiesEditorWidget::readSlaveGroupsFromTable
 * Read the slave contact groups from the table back into m_data
 */
void ElementPropertiesEditorWidget::readSlaveGroupsFromTable()
{
	m_data.m_slave_contact_groups.clear();

	if (!ui->m_slave_groups_checkbox->isChecked()) {
		m_data.m_slave_contact_groups_enabled = false;
		return;
	}

	m_data.m_slave_contact_groups_enabled = true;

	for (int i = 0; i < ui->m_slave_groups_table->rowCount(); ++i) {
		ElementData::SlaveContactGroup group;

		auto *type_cb = qobject_cast<QComboBox *>(
			ui->m_slave_groups_table->cellWidget(i, 0));
		if (type_cb) {
			group.type = type_cb->currentData().value<ElementData::SlaveState>();
		}

		auto *subtype_cb = qobject_cast<QComboBox *>(
			ui->m_slave_groups_table->cellWidget(i, 1));
		if (subtype_cb) {
			group.subtype = subtype_cb->currentData().value<ElementData::SlaveType>();
		}

		auto *contact_ct = qobject_cast<QSpinBox *>(
			ui->m_slave_groups_table->cellWidget(i, 2));
		if (contact_ct) {
			group.contactCount = contact_ct->value();
		}

		auto *terminal_ct = qobject_cast<QSpinBox *>(
			ui->m_slave_groups_table->cellWidget(i, 3));
		if (terminal_ct) {
			group.terminalCount = terminal_ct->value();
		}

		// Read labels from T1..TN columns
		for (int t = 0; t < group.terminalCount; ++t) {
			int col = 4 + t;
			if (col < ui->m_slave_groups_table->columnCount()) {
				auto *item = ui->m_slave_groups_table->item(i, col);
				if (item && !item->text().isEmpty()) {
					group.labels.append(item->text());
				} else {
					group.labels << tr("T%1").arg(t + 1);
				}
			} else {
				group.labels << tr("T%1").arg(t + 1);
			}
		}

		m_data.m_slave_contact_groups.append(group);
	}
}

/**
 * @brief ElementPropertiesEditorWidget::createPlcConfigWidgets
 * Create the PLC configuration widgets programmatically and add them to m_master_gb
 */
void ElementPropertiesEditorWidget::createPlcConfigWidgets()
{
	// Create PLC group box
	m_plc_gb = new QGroupBox(tr("PLC Configuration"), ui->m_master_gb);
	auto *plc_layout = new QVBoxLayout(m_plc_gb);

	// Toolbar
	auto *toolbar = new QHBoxLayout();
	auto *add_btn = new QPushButton(tr("+"), m_plc_gb);
	auto *remove_btn = new QPushButton(tr("-"), m_plc_gb);
	auto *up_btn = new QPushButton(tr("Up"), m_plc_gb);
	auto *down_btn = new QPushButton(tr("Down"), m_plc_gb);

	add_btn->setMaximumWidth(30);
	remove_btn->setMaximumWidth(30);
	up_btn->setToolTip(tr("Move the selected rows up"));
	down_btn->setToolTip(tr("Move the selected rows down"));

	toolbar->addStretch();
	toolbar->addWidget(up_btn);
	toolbar->addWidget(down_btn);
	toolbar->addWidget(add_btn);
	toolbar->addWidget(remove_btn);
	plc_layout->addLayout(toolbar);

	// Tables side by side: IO table (left) + Terminal table (right)
	// Both share a single vertical scrollbar on the right
	auto *tables_container = new QWidget(m_plc_gb);
	auto *tables_layout = new QHBoxLayout(tables_container);
	tables_layout->setContentsMargins(0, 0, 0, 0);

	auto *splitter = new QSplitter(Qt::Horizontal, tables_container);

	// IO Table
	m_plc_table = new QTableWidget(splitter);
	m_plc_table->setColumnCount(8);
	m_plc_table->setHorizontalHeaderLabels({
		tr("Type"), tr("Address"), tr("Function"),
		tr("Annotation"), tr("Cross-reference"),
		tr("Module"), tr("Side"), tr("Show")
	});
	m_plc_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
	m_plc_table->horizontalHeader()->setSectionsMovable(true);
	m_plc_table->horizontalHeader()->setSectionsClickable(true);
	m_plc_table->horizontalHeader()->resizeSection(0, 120);
	m_plc_table->horizontalHeader()->resizeSection(1, 100);
	m_plc_table->horizontalHeader()->resizeSection(2, 150);
	m_plc_table->horizontalHeader()->resizeSection(3, 150);
	m_plc_table->horizontalHeader()->resizeSection(4, 100);
	m_plc_table->horizontalHeader()->resizeSection(5, 60);
	m_plc_table->horizontalHeader()->resizeSection(6, 70);
	m_plc_table->horizontalHeader()->resizeSection(7, 50);
	m_plc_table->setSelectionBehavior(QAbstractItemView::SelectRows);
	m_plc_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
	m_plc_table->setMinimumHeight(200);
	m_plc_table->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	// Terminal table (per IO: Nb + T1-T4)
	m_plc_terminal_table = new QTableWidget(splitter);
	m_plc_terminal_table->setColumnCount(2);
	m_plc_terminal_table->setHorizontalHeaderLabels({
		tr("Nb."), tr("T1")
	});
	m_plc_terminal_table->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
	m_plc_terminal_table->horizontalHeader()->resizeSection(0, 50);
	m_plc_terminal_table->horizontalHeader()->resizeSection(1, 80);
	m_plc_terminal_table->setSelectionBehavior(QAbstractItemView::SelectItems);
	m_plc_terminal_table->setSelectionMode(QAbstractItemView::ExtendedSelection);
	m_plc_terminal_table->setMinimumHeight(200);
	m_plc_terminal_table->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);

	// Shared vertical scrollbar
	m_plc_shared_scrollbar = new QScrollBar(Qt::Vertical, tables_container);
	m_plc_shared_scrollbar->setMinimum(0);

	splitter->addWidget(m_plc_table);
	splitter->addWidget(m_plc_terminal_table);
	splitter->setStretchFactor(0, 3);
	splitter->setStretchFactor(1, 1);

	tables_layout->addWidget(splitter);
	tables_layout->addWidget(m_plc_shared_scrollbar);

	// Bidirectional sync between tables and shared scrollbar
	// Use flag to prevent infinite loops
	connect(m_plc_shared_scrollbar, &QScrollBar::valueChanged,
		this, [this](int value) {
			if (m_plc_scroll_sync) return;
			m_plc_scroll_sync = true;
			m_plc_table->verticalScrollBar()->setValue(value);
			m_plc_terminal_table->verticalScrollBar()->setValue(value);
			m_plc_scroll_sync = false;
		});
	connect(m_plc_table->verticalScrollBar(), &QScrollBar::valueChanged,
		this, [this](int value) {
			if (m_plc_scroll_sync) return;
			m_plc_scroll_sync = true;
			m_plc_shared_scrollbar->setValue(value);
			m_plc_terminal_table->verticalScrollBar()->setValue(value);
			m_plc_scroll_sync = false;
		});
	connect(m_plc_terminal_table->verticalScrollBar(), &QScrollBar::valueChanged,
		this, [this](int value) {
			if (m_plc_scroll_sync) return;
			m_plc_scroll_sync = true;
			m_plc_shared_scrollbar->setValue(value);
			m_plc_table->verticalScrollBar()->setValue(value);
			m_plc_scroll_sync = false;
		});

	// Update shared scrollbar range from both tables
	auto syncRange = [this]() {
		int max = qMax(m_plc_table->verticalScrollBar()->maximum(),
				   m_plc_terminal_table->verticalScrollBar()->maximum());
		m_plc_shared_scrollbar->blockSignals(true);
		m_plc_shared_scrollbar->setMaximum(max);
		m_plc_shared_scrollbar->blockSignals(false);
	};
	connect(m_plc_table->verticalScrollBar(), &QScrollBar::rangeChanged,
		this, syncRange);
	connect(m_plc_terminal_table->verticalScrollBar(), &QScrollBar::rangeChanged,
		this, syncRange);

	plc_layout->addWidget(tables_container);

	// Font settings
	auto *font_layout = new QHBoxLayout();

	m_plc_header_font_btn = new QPushButton(tr("Header font"), m_plc_gb);
	m_plc_header_font_btn->setToolTip(tr("Set the font for column headers"));
	connect(m_plc_header_font_btn, &QPushButton::clicked, this, &ElementPropertiesEditorWidget::plcSelectHeaderFont);
	font_layout->addWidget(m_plc_header_font_btn);

	m_plc_cell_font_btn = new QPushButton(tr("Text font"), m_plc_gb);
	m_plc_cell_font_btn->setToolTip(tr("Set the text font in the cells"));
	connect(m_plc_cell_font_btn, &QPushButton::clicked, this, &ElementPropertiesEditorWidget::plcSelectCellFont);
	font_layout->addWidget(m_plc_cell_font_btn);

	m_plc_show_headers_cb = new QCheckBox(tr("Show headers on the sheet"), m_plc_gb);
	m_plc_show_headers_cb->setToolTip(tr("Show or hide the column headings of the PLC table on the sheet"));
	m_plc_show_headers_cb->setChecked(true);
	font_layout->addWidget(m_plc_show_headers_cb);

	font_layout->addStretch();
	plc_layout->addLayout(font_layout);

	// Display settings
	auto *settings_layout = new QGridLayout();

	for (int i = 0; i < 4; ++i) {
		m_plc_break_checkboxes[i] = new QCheckBox(
			tr("Jump to %1 after:").arg(i + 1), m_plc_gb);
		settings_layout->addWidget(m_plc_break_checkboxes[i], i, 0);

		m_plc_break_spinboxes[i] = new QSpinBox(m_plc_gb);
		m_plc_break_spinboxes[i]->setMinimum(0);
		m_plc_break_spinboxes[i]->setMaximum(128);
		m_plc_break_spinboxes[i]->setSpecialValueText(tr("None"));
		m_plc_break_spinboxes[i]->setEnabled(false);
		settings_layout->addWidget(m_plc_break_spinboxes[i], i, 1);

		connect(m_plc_break_checkboxes[i], &QCheckBox::toggled,
			m_plc_break_spinboxes[i], &QSpinBox::setEnabled);
	}

	settings_layout->addWidget(new QLabel(tr("Line H:"), m_plc_gb), 4, 0);
	m_plc_row_height_spinbox = new QSpinBox(m_plc_gb);
	m_plc_row_height_spinbox->setMinimum(4);
	m_plc_row_height_spinbox->setMaximum(30);
	m_plc_row_height_spinbox->setValue(8);
	m_plc_row_height_spinbox->setSuffix(tr(" mm"));
	settings_layout->addWidget(m_plc_row_height_spinbox, 4, 1);

	settings_layout->setColumnStretch(2, 1);
	plc_layout->addLayout(settings_layout);

	// Column name, visibility and width
	auto *col_layout = new QHBoxLayout();
	QStringList col_names = {tr("Type"), tr("Address"), tr("Function"),
							 tr("Annotation"), tr("Ref.")};

	for (int i = 0; i < 5; ++i) {
		auto *col_widget = new QVBoxLayout();

		auto *le = new QLineEdit(m_plc_gb);
		le->setPlaceholderText(col_names.at(i));
		le->setToolTip(tr("Custom column name (blank = default)"));
		m_plc_col_name_edits.append(le);
		col_widget->addWidget(le);

		auto *cb = new QCheckBox(tr("Visible"), m_plc_gb);
		cb->setChecked(true);
		m_plc_col_visibility_checkboxes.append(cb);
		col_widget->addWidget(cb);

		auto *sb = new QSpinBox(m_plc_gb);
		sb->setMinimum(10);
		sb->setMaximum(500);
		sb->setValue(40);
		sb->setSuffix(tr(" mm"));
		m_plc_col_width_spinboxes.append(sb);
		col_widget->addWidget(sb);

		col_layout->addLayout(col_widget);
	}
	plc_layout->addLayout(col_layout);

	// Display mode: the table as always, the module box or the rack
	// overview, with the layout settings of the chosen display
	auto *display_layout = new QHBoxLayout();
	display_layout->addWidget(new QLabel(tr("Display:"), m_plc_gb));
	m_plc_display_cb = new QComboBox(m_plc_gb);
	m_plc_display_cb->addItem(tr("Table"), ElementData::PlcDisplayTable);
	m_plc_display_cb->addItem(tr("Module box"), ElementData::PlcDisplayBox);
	m_plc_display_cb->addItem(tr("Rack overview"), ElementData::PlcDisplayRack);
	m_plc_display_cb->setToolTip(tr("How the entries are drawn on the sheet"));
	display_layout->addWidget(m_plc_display_cb);
	display_layout->addStretch();
	plc_layout->addLayout(display_layout);

	m_plc_display_stack = new QStackedWidget(m_plc_gb);
	m_plc_display_stack->addWidget(new QWidget(m_plc_gb));

	const QString plc_placeholders = tr("Placeholders: %1")
		.arg(QStringLiteral("%address, %function, %comment, %type, "
						   "%label, %xref, %rang, %module, %slot, %%"));

	// Module box layout: the frame, the text zones of a card
	// overview beside and inside it, the marks on the border and
	// the supply terminals -- grouped so the settings keep their
	// height instead of being squeezed at the bottom of the dialog
	auto *box_page = new QWidget(m_plc_gb);
	auto *box_layout = new QVBoxLayout(box_page);

	const QString zone_tip =
		tr("Text beside the box. A | in the template splits it into "
		   "the block at the outer edge and the block against the "
		   "border.\n%1").arg(plc_placeholders);

	// The frame
	auto *frame_group = new QGroupBox(tr("Frame"), box_page);
	auto *frame_layout = new QGridLayout(frame_group);
	frame_layout->addWidget(new QLabel(tr("Width:"), frame_group), 0, 0);
	m_plc_box_width_spinbox = new QSpinBox(frame_group);
	m_plc_box_width_spinbox->setRange(10, 500);
	m_plc_box_width_spinbox->setValue(120);
	m_plc_box_width_spinbox->setSuffix(tr(" mm"));
	frame_layout->addWidget(m_plc_box_width_spinbox, 0, 1);
	frame_layout->addWidget(new QLabel(tr("Title height:"), frame_group), 0, 2);
	m_plc_box_header_spinbox = new QSpinBox(frame_group);
	m_plc_box_header_spinbox->setRange(0, 50);
	m_plc_box_header_spinbox->setValue(10);
	m_plc_box_header_spinbox->setSuffix(tr(" mm"));
	frame_layout->addWidget(m_plc_box_header_spinbox, 0, 3);
	frame_layout->addWidget(new QLabel(tr("Title:"), frame_group), 1, 0);
	m_plc_box_title_edit = new QLineEdit(frame_group);
	m_plc_box_title_edit->setPlaceholderText(QStringLiteral("%module"));
	m_plc_box_title_edit->setToolTip(plc_placeholders);
	frame_layout->addWidget(m_plc_box_title_edit, 1, 1, 1, 3);
	frame_layout->addWidget(new QLabel(tr("Footer:"), frame_group), 2, 0);
	m_plc_box_footer_edit = new QLineEdit(frame_group);
	m_plc_box_footer_edit->setToolTip(
		tr("Text in the footer band, e.g. the order number"));
	frame_layout->addWidget(m_plc_box_footer_edit, 2, 1, 1, 3);
	m_plc_box_supply_cb = new QCheckBox(tr("Supply row"), frame_group);
	m_plc_box_supply_cb->setChecked(true);
	frame_layout->addWidget(m_plc_box_supply_cb, 3, 0, 1, 2);
	m_plc_box_split_cb = new QCheckBox(
		tr("Inputs left, outputs right"), frame_group);
	m_plc_box_split_cb->setChecked(true);
	frame_layout->addWidget(m_plc_box_split_cb, 3, 2, 1, 2);
	box_layout->addWidget(frame_group);

	// The text zones beside and inside the frame
	auto *zones_group = new QGroupBox(tr("Text zones"), box_page);
	auto *zones_layout = new QGridLayout(zones_group);
	zones_layout->addWidget(new QLabel(tr("Row:"), zones_group), 0, 0);
	m_plc_box_row_edit = new QLineEdit(zones_group);
	m_plc_box_row_edit->setPlaceholderText(
		QStringLiteral("%label  %address  %function"));
	m_plc_box_row_edit->setToolTip(plc_placeholders);
	zones_layout->addWidget(m_plc_box_row_edit, 0, 1, 1, 3);
	zones_layout->addWidget(new QLabel(tr("Outside left:"), zones_group), 1, 0);
	m_plc_box_left_outer_edit = new QLineEdit(zones_group);
	m_plc_box_left_outer_edit->setToolTip(zone_tip);
	zones_layout->addWidget(m_plc_box_left_outer_edit, 1, 1);
	zones_layout->addWidget(new QLabel(tr("Inside left:"), zones_group), 1, 2);
	m_plc_box_left_inner_edit = new QLineEdit(zones_group);
	m_plc_box_left_inner_edit->setPlaceholderText(
		QStringLiteral("%label  %address  %function"));
	m_plc_box_left_inner_edit->setToolTip(plc_placeholders);
	zones_layout->addWidget(m_plc_box_left_inner_edit, 1, 3);
	zones_layout->addWidget(new QLabel(tr("Outside right:"), zones_group), 2, 0);
	m_plc_box_right_outer_edit = new QLineEdit(zones_group);
	m_plc_box_right_outer_edit->setToolTip(zone_tip);
	zones_layout->addWidget(m_plc_box_right_outer_edit, 2, 1);
	zones_layout->addWidget(new QLabel(tr("Inside right:"), zones_group), 2, 2);
	m_plc_box_right_inner_edit = new QLineEdit(zones_group);
	m_plc_box_right_inner_edit->setPlaceholderText(
		QStringLiteral("%label  %address  %function"));
	m_plc_box_right_inner_edit->setToolTip(plc_placeholders);
	zones_layout->addWidget(m_plc_box_right_inner_edit, 2, 3);
	zones_layout->addWidget(new QLabel(tr("Outside width:"), zones_group), 3, 0);
	m_plc_box_outer_width_spinbox = new QSpinBox(zones_group);
	m_plc_box_outer_width_spinbox->setRange(0, 300);
	m_plc_box_outer_width_spinbox->setValue(60);
	m_plc_box_outer_width_spinbox->setSuffix(tr(" mm"));
	m_plc_box_outer_width_spinbox->setToolTip(
		tr("Width of the text zones beside the box"));
	zones_layout->addWidget(m_plc_box_outer_width_spinbox, 3, 1);
	zones_layout->addWidget(new QLabel(tr("Columns per side:"), zones_group), 3, 2);
	m_plc_box_columns_spinbox = new QSpinBox(zones_group);
	m_plc_box_columns_spinbox->setRange(1, 2);
	m_plc_box_columns_spinbox->setValue(1);
	m_plc_box_columns_spinbox->setToolTip(
		tr("Channel columns per side, for high-count modules"));
	zones_layout->addWidget(m_plc_box_columns_spinbox, 3, 3);
	box_layout->addWidget(zones_group);

	// The marks on the border
	auto *marks_group = new QGroupBox(tr("Marks"), box_page);
	auto *marks_layout = new QGridLayout(marks_group);
	marks_layout->addWidget(new QLabel(tr("Terminal mark:"), marks_group), 0, 0);
	m_plc_box_terminal_mark_cb = new QComboBox(marks_group);
	m_plc_box_terminal_mark_cb->addItem(tr("Stub"), ElementData::BoxMarkNone);
	m_plc_box_terminal_mark_cb->addItem(tr("Circle"), ElementData::BoxMarkCircle);
	m_plc_box_terminal_mark_cb->addItem(tr("Square"), ElementData::BoxMarkSquare);
	m_plc_box_terminal_mark_cb->setToolTip(
		tr("What is drawn on the border where a channel's terminal sits"));
	marks_layout->addWidget(m_plc_box_terminal_mark_cb, 0, 1);
	marks_layout->addWidget(new QLabel(tr("Channel mark:"), marks_group), 0, 2);
	m_plc_box_channel_mark_cb = new QComboBox(marks_group);
	m_plc_box_channel_mark_cb->addItem(tr("None"), ElementData::BoxChannelMarkNone);
	m_plc_box_channel_mark_cb->addItem(tr("Contact"), ElementData::BoxChannelMarkContact);
	m_plc_box_channel_mark_cb->setToolTip(
		tr("A small contact mark beside a channel's terminal"));
	marks_layout->addWidget(m_plc_box_channel_mark_cb, 0, 3);
	box_layout->addWidget(marks_group);

	// The supply terminals
	auto *supply_group = new QGroupBox(tr("Supply terminals"), box_page);
	auto *supply_layout = new QGridLayout(supply_group);
	supply_layout->addWidget(new QLabel(tr("Supply row text:"), supply_group), 0, 0);
	m_plc_box_supply_edit = new QLineEdit(supply_group);
	m_plc_box_supply_edit->setToolTip(
		tr("Text of the supply row (blank = the built-in one)"));
	supply_layout->addWidget(m_plc_box_supply_edit, 0, 1, 1, 3);
	m_plc_box_supply_rows = new QTableWidget(supply_group);
	m_plc_box_supply_rows->setColumnCount(4);
	m_plc_box_supply_rows->setHorizontalHeaderLabels({
		tr("Terminal"), tr("Text"), tr("Reference"), tr("Side")
	});
	m_plc_box_supply_rows->horizontalHeader()->setSectionResizeMode(
		QHeaderView::Stretch);
	m_plc_box_supply_rows->setMaximumHeight(120);
	m_plc_box_supply_rows->setToolTip(
		tr("The box's supply terminals (L+, M, PE...). Leave the list "
		   "empty to use the single supply row above."));
	supply_layout->addWidget(m_plc_box_supply_rows, 1, 0, 1, 4);
	auto *supply_add = new QPushButton(tr("+"), supply_group);
	auto *supply_remove = new QPushButton(tr("-"), supply_group);
	supply_add->setMaximumWidth(30);
	supply_remove->setMaximumWidth(30);
	supply_add->setToolTip(tr("Add a supply terminal"));
	supply_remove->setToolTip(tr("Remove the selected supply terminal"));
	supply_layout->addWidget(supply_add, 2, 0);
	supply_layout->addWidget(supply_remove, 2, 1);
	box_layout->addWidget(supply_group);

	m_plc_display_stack->addWidget(box_page);

	// Rack overview layout
	auto *rack_page = new QWidget(m_plc_gb);
	auto *rack_layout = new QGridLayout(rack_page);
	rack_layout->addWidget(new QLabel(tr("Plate width:"), rack_page), 0, 0);
	m_plc_rack_slot_w_spinbox = new QSpinBox(rack_page);
	m_plc_rack_slot_w_spinbox->setRange(10, 200);
	m_plc_rack_slot_w_spinbox->setValue(30);
	m_plc_rack_slot_w_spinbox->setSuffix(tr(" mm"));
	rack_layout->addWidget(m_plc_rack_slot_w_spinbox, 0, 1);
	rack_layout->addWidget(new QLabel(tr("Plate height:"), rack_page), 0, 2);
	m_plc_rack_slot_h_spinbox = new QSpinBox(rack_page);
	m_plc_rack_slot_h_spinbox->setRange(10, 200);
	m_plc_rack_slot_h_spinbox->setValue(45);
	m_plc_rack_slot_h_spinbox->setSuffix(tr(" mm"));
	rack_layout->addWidget(m_plc_rack_slot_h_spinbox, 0, 3);

	m_plc_rack_range_cb = new QCheckBox(tr("Address range on the plates"), rack_page);
	m_plc_rack_range_cb->setChecked(true);
	rack_layout->addWidget(m_plc_rack_range_cb, 1, 0, 1, 4);

	rack_layout->addWidget(new QLabel(tr("Title:"), rack_page), 2, 0);
	m_plc_rack_title_edit = new QLineEdit(rack_page);
	m_plc_rack_title_edit->setPlaceholderText(QStringLiteral("%module"));
	m_plc_rack_title_edit->setToolTip(plc_placeholders);
	rack_layout->addWidget(m_plc_rack_title_edit, 2, 1, 1, 3);
	rack_layout->addWidget(new QLabel(tr("Plate:"), rack_page), 3, 0);
	m_plc_rack_plate_edit = new QLineEdit(rack_page);
	m_plc_rack_plate_edit->setPlaceholderText(QStringLiteral("%module"));
	m_plc_rack_plate_edit->setToolTip(plc_placeholders);
	rack_layout->addWidget(m_plc_rack_plate_edit, 3, 1, 1, 3);

	rack_layout->addWidget(new QLabel(tr("Module labels:"), rack_page), 4, 0);
	m_plc_module_labels = new QTableWidget(rack_page);
	m_plc_module_labels->setColumnCount(2);
	m_plc_module_labels->setHorizontalHeaderLabels({
		tr("Module"), tr("Label")
	});
	m_plc_module_labels->horizontalHeader()->setSectionResizeMode(
		QHeaderView::Stretch);
	m_plc_module_labels->setMaximumHeight(120);
	rack_layout->addWidget(m_plc_module_labels, 4, 1, 1, 3);
	auto *label_add = new QPushButton(tr("+"), rack_page);
	auto *label_remove = new QPushButton(tr("-"), rack_page);
	label_add->setMaximumWidth(30);
	label_remove->setMaximumWidth(30);
	label_add->setToolTip(tr("Add a module label"));
	label_remove->setToolTip(tr("Remove the selected module label"));
	rack_layout->addWidget(label_add, 5, 1);
	rack_layout->addWidget(label_remove, 5, 2);
	auto *labels_hint = new QLabel(
		tr("Names for the modules of the entries (column Module). "
		   "Shown on the rack's plates and as %module."), rack_page);
	labels_hint->setWordWrap(true);
	rack_layout->addWidget(labels_hint, 6, 0, 1, 4);
	rack_layout->setColumnStretch(4, 1);
	m_plc_display_stack->addWidget(rack_page);

	plc_layout->addWidget(m_plc_display_stack);

	// Add to master group box - row 4, full width, in a scroll
	// area: the settings take the height they need and are never
	// squeezed together, on a small screen they scroll
	auto *gl = qobject_cast<QGridLayout*>(ui->m_master_gb->layout());
	m_plc_scroll = new QScrollArea(ui->m_master_gb);
	m_plc_scroll->setWidget(m_plc_gb);
	m_plc_scroll->setWidgetResizable(true);
	m_plc_scroll->setFrameShape(QFrame::NoFrame);
	gl->addWidget(m_plc_scroll, 4, 0, 1, 2);

	// Connect signals
	connect(add_btn, &QPushButton::clicked, this, &ElementPropertiesEditorWidget::plcAddRow);
	connect(remove_btn, &QPushButton::clicked, this, &ElementPropertiesEditorWidget::plcRemoveRow);
	connect(up_btn, &QPushButton::clicked, this, &ElementPropertiesEditorWidget::plcMoveRowUp);
	connect(down_btn, &QPushButton::clicked, this, &ElementPropertiesEditorWidget::plcMoveRowDown);
	connect(m_plc_display_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
		this, &ElementPropertiesEditorWidget::plcDisplayModeChanged);
	connect(label_add, &QPushButton::clicked, this, [this]() {
		// Suggest the next module number no label exists for yet,
		// and start editing the name right away
		int module = 0;
		for (int row = 0; row < m_plc_module_labels->rowCount(); ++row) {
			auto *sb = qobject_cast<QSpinBox *>(
				m_plc_module_labels->cellWidget(row, 0));
			if (sb)
				module = qMax(module, sb->value() + 1);
		}
		plcAddModuleLabelRow(module, QString());
		int row = m_plc_module_labels->rowCount() - 1;
		m_plc_module_labels->selectRow(row);
		if (m_plc_module_labels->item(row, 1))
			m_plc_module_labels->editItem(m_plc_module_labels->item(row, 1));
	});
	connect(label_remove, &QPushButton::clicked, this, [this]() {
		int row = m_plc_module_labels->currentRow();
		if (row >= 0)
			m_plc_module_labels->removeRow(row);
	});
	connect(supply_add, &QPushButton::clicked, this, [this]() {
		plcAddBoxSupplyRow(ElementData::PlcSupplyRow());
	});
	connect(supply_remove, &QPushButton::clicked, this, [this]() {
		int row = m_plc_box_supply_rows->currentRow();
		if (row >= 0)
			m_plc_box_supply_rows->removeRow(row);
	});

	// Ctrl+V shortcut for paste
	auto *paste_shortcut = new QShortcut(QKeySequence::Paste, m_plc_table);
	connect(paste_shortcut, &QShortcut::activated, this, &ElementPropertiesEditorWidget::plcPasteFromClipboard);

	// Context menu for the PLC table
	m_plc_table->setContextMenuPolicy(Qt::CustomContextMenu);
	connect(m_plc_table, &QTableWidget::customContextMenuRequested, this, [this](const QPoint &pos) {
		QMenu menu;
		menu.addAction(tr("Paste from the clipboard"), this, &ElementPropertiesEditorWidget::plcPasteFromClipboard);
		menu.exec(m_plc_table->mapToGlobal(pos));
	});
}

/**
 * @brief ElementPropertiesEditorWidget::plcSetupExtraColumns
 * Fill the three layout columns of one IO row: the rack module the
 * entry belongs to, the side its terminal is drawn on in the module
 * box, and whether the entry is drawn at all -- an unused channel is
 * kept in the data and left out of the drawing.
 * @param row the row to set up
 * @param io the values to show
 */
void ElementPropertiesEditorWidget::plcSetupExtraColumns(int row, const ElementData::PlcIO &io)
{
	if (!m_plc_table)
		return;

	auto *module_sb = new QSpinBox(m_plc_table);
	module_sb->setMinimum(-1);
	module_sb->setMaximum(64);
	module_sb->setSpecialValueText(tr("-"));
	module_sb->setValue(io.moduleIndex);
	module_sb->setToolTip(tr("Rack module this entry belongs to"));
	m_plc_table->setCellWidget(row, 5, module_sb);

	auto *side_cb = new QComboBox(m_plc_table);
	side_cb->addItem(tr("Auto"), QString());
	side_cb->addItem(tr("Left"), QStringLiteral("left"));
	side_cb->addItem(tr("Right"), QStringLiteral("right"));
	int side_idx = side_cb->findData(io.side);
	side_cb->setCurrentIndex(side_idx < 0 ? 0 : side_idx);
	side_cb->setToolTip(tr("Side of the module box this entry's terminal is drawn on"));
	m_plc_table->setCellWidget(row, 6, side_cb);

	auto *show_item = new QTableWidgetItem();
	show_item->setFlags((show_item->flags() | Qt::ItemIsUserCheckable)
						& ~Qt::ItemIsEditable);
	show_item->setCheckState(io.hidden ? Qt::Unchecked : Qt::Checked);
	show_item->setToolTip(tr("Uncheck to keep the entry but leave it out of the drawing"));
	m_plc_table->setItem(row, 7, show_item);
}

/**
 * @brief ElementPropertiesEditorWidget::plcAddModuleLabelRow
 * Add one row to the module labels table, with the spinner the
 * dialog reads the module number back from -- without it the label
 * would be lost when the dialog is accepted.
 * @param module the module number the label names
 * @param label the name, empty for a new row
 */
void ElementPropertiesEditorWidget::plcAddModuleLabelRow(int module, const QString &label)
{
	if (!m_plc_module_labels)
		return;

	int row = m_plc_module_labels->rowCount();
	m_plc_module_labels->insertRow(row);

	auto *module_sb = new QSpinBox(m_plc_module_labels);
	module_sb->setMinimum(0);
	module_sb->setMaximum(64);
	module_sb->setValue(module);
	m_plc_module_labels->setCellWidget(row, 0, module_sb);
	m_plc_module_labels->setItem(row, 1, new QTableWidgetItem(label));
}

/**
 * @brief ElementPropertiesEditorWidget::plcAddBoxSupplyRow
 * Add one row to the module box's supply terminals table, with the
 * side combo the dialog reads back.
 * @param supply the values to show, empty for a new row
 */
void ElementPropertiesEditorWidget::plcAddBoxSupplyRow(const ElementData::PlcSupplyRow &supply)
{
	if (!m_plc_box_supply_rows)
		return;

	int row = m_plc_box_supply_rows->rowCount();
	m_plc_box_supply_rows->insertRow(row);
	m_plc_box_supply_rows->setItem(row, 0, new QTableWidgetItem(supply.terminal));
	m_plc_box_supply_rows->setItem(row, 1, new QTableWidgetItem(supply.text));
	m_plc_box_supply_rows->setItem(row, 2, new QTableWidgetItem(supply.crossRef));

	auto *side_cb = new QComboBox(m_plc_box_supply_rows);
	side_cb->addItem(tr("Left"), QStringLiteral("left"));
	side_cb->addItem(tr("Right"), QStringLiteral("right"));
	const QString side = supply.side.isEmpty()
		? QStringLiteral("left") : supply.side;
	int side_idx = side_cb->findData(side);
	side_cb->setCurrentIndex(side_idx < 0 ? 0 : side_idx);
	m_plc_box_supply_rows->setCellWidget(row, 3, side_cb);
}

/**
 * @brief ElementPropertiesEditorWidget::populatePlcTable
 * Fill the PLC table from m_data
 */
void ElementPropertiesEditorWidget::populatePlcTable()
{
	if (!m_plc_table)
		return;

	m_plc_table->setRowCount(0);
	if (m_plc_terminal_table)
		m_plc_terminal_table->setRowCount(0);

	const auto &plc_data = m_data.m_plc_master_data;
	m_plc_table->setRowCount(plc_data.ios.size());
	if (m_plc_terminal_table)
		m_plc_terminal_table->setRowCount(plc_data.ios.size());

	for (int row = 0; row < plc_data.ios.size(); ++row) {
		const auto &io = plc_data.ios.at(row);

		// --- IO Table ---
		auto *type_cb = new QComboBox(m_plc_table);
		QStringList plc_types = ElementData::plcIOTypeList();
		for (int t = 0; t < plc_types.size(); ++t) {
			type_cb->addItem(plc_types.at(t), t);
		}
		type_cb->setCurrentIndex(static_cast<int>(io.type));
		m_plc_table->setCellWidget(row, 0, type_cb);

		m_plc_table->setItem(row, 1, new QTableWidgetItem(io.address));
		m_plc_table->setItem(row, 2, new QTableWidgetItem(io.functionText));
		m_plc_table->setItem(row, 3, new QTableWidgetItem(io.comment));

		auto *crossref_item = new QTableWidgetItem(io.crossRef);
		crossref_item->setFlags(crossref_item->flags() & ~Qt::ItemIsEditable);
		m_plc_table->setItem(row, 4, crossref_item);

		// Module, side and visibility of the row
		plcSetupExtraColumns(row, io);

		// --- Terminal Table ---
		if (m_plc_terminal_table) {
			int tc = qMax(1, io.terminalCount);

			// Ensure enough columns
			while (m_plc_terminal_table->columnCount() < tc + 1)
				m_plc_terminal_table->insertColumn(m_plc_terminal_table->columnCount());

			auto *tc_sb = new QSpinBox(m_plc_terminal_table);
			tc_sb->setMinimum(1);
			tc_sb->setMaximum(4);
			tc_sb->setValue(tc);
			m_plc_terminal_table->setCellWidget(row, 0, tc_sb);
			connect(tc_sb, QOverload<int>::of(&QSpinBox::valueChanged),
				this, [this, row](int val) { plcTerminalCountChanged(row, val); });

			for (int i = 0; i < m_plc_terminal_table->columnCount() - 1; ++i) {
				QString val = (i < io.terminals.size()) ? io.terminals.at(i) : QString();
				auto *item = new QTableWidgetItem(val);
				if (i >= tc) {
					item->setFlags(item->flags() & ~Qt::ItemIsEditable);
					item->setBackground(QColor(230, 230, 230));
				}
				m_plc_terminal_table->setItem(row, i + 1, item);
			}
		}
	}

	// Load display settings
	for (int i = 0; i < 4; ++i) {
		int val = plc_data.breakPositions.value(i, 0);
		bool enabled = (val > 0);
		m_plc_break_checkboxes[i]->setChecked(enabled);
		m_plc_break_spinboxes[i]->setValue(enabled ? val : 0);
	}
	m_plc_row_height_spinbox->setValue(static_cast<int>(plc_data.rowHeight));

	// Load fonts
	m_plc_header_font = plc_data.headerFont;
	m_plc_cell_font = plc_data.cellFont;
	if (m_plc_header_font.family().isEmpty()) {
		m_plc_header_font = QETApp::diagramTextsFont();
		m_plc_header_font.setBold(true);
		m_plc_header_font.setPointSize(8);
	}
	if (m_plc_cell_font.family().isEmpty()) {
		m_plc_cell_font = QETApp::diagramTextsFont();
		m_plc_cell_font.setPointSize(8);
	}
	m_plc_header_font_btn->setText(tr("Heading font size: %1 %2pt")
		.arg(m_plc_header_font.family()).arg(m_plc_header_font.pointSize()));
	m_plc_cell_font_btn->setText(tr("Font size: %1 %2pt")
		.arg(m_plc_cell_font.family()).arg(m_plc_cell_font.pointSize()));
	m_plc_show_headers_cb->setChecked(plc_data.showHeaders);

	// Load the display mode and its layouts
	const int mode_idx = m_plc_display_cb->findData(plc_data.displayMode);
	m_plc_display_cb->setCurrentIndex(mode_idx < 0 ? 0 : mode_idx);
	m_plc_display_stack->setCurrentIndex(m_plc_display_cb->currentIndex());
	m_plc_box_width_spinbox->setValue(static_cast<int>(plc_data.box_settings.width));
	m_plc_box_header_spinbox->setValue(static_cast<int>(plc_data.box_settings.headerHeight));
	m_plc_box_supply_cb->setChecked(plc_data.box_settings.showSupplyRow);
	m_plc_box_split_cb->setChecked(plc_data.box_settings.splitSides);
	m_plc_box_title_edit->setText(plc_data.box_settings.titleTemplate);
	m_plc_box_row_edit->setText(plc_data.box_settings.rowTemplate);
	m_plc_box_supply_edit->setText(plc_data.box_settings.supplyLabel);
	m_plc_box_left_outer_edit->setText(plc_data.box_settings.leftOuterTemplate);
	m_plc_box_left_inner_edit->setText(plc_data.box_settings.leftInnerTemplate);
	m_plc_box_right_inner_edit->setText(plc_data.box_settings.rightInnerTemplate);
	m_plc_box_right_outer_edit->setText(plc_data.box_settings.rightOuterTemplate);
	m_plc_box_outer_width_spinbox->setValue(
		static_cast<int>(plc_data.box_settings.outerZoneWidth));
	m_plc_box_columns_spinbox->setValue(plc_data.box_settings.columnsPerSide);
	int mark_idx = m_plc_box_terminal_mark_cb->findData(
		plc_data.box_settings.terminalMark);
	m_plc_box_terminal_mark_cb->setCurrentIndex(mark_idx < 0 ? 0 : mark_idx);
	int channel_idx = m_plc_box_channel_mark_cb->findData(
		plc_data.box_settings.channelMark);
	m_plc_box_channel_mark_cb->setCurrentIndex(channel_idx < 0 ? 0 : channel_idx);
	m_plc_box_footer_edit->setText(plc_data.box_settings.footerTemplate);
	m_plc_box_supply_rows->setRowCount(0);
	for (const auto &supply : plc_data.box_settings.supply_rows) {
		plcAddBoxSupplyRow(supply);
	}
	m_plc_rack_slot_w_spinbox->setValue(static_cast<int>(plc_data.rack_settings.slotWidth));
	m_plc_rack_slot_h_spinbox->setValue(static_cast<int>(plc_data.rack_settings.slotHeight));
	m_plc_rack_range_cb->setChecked(plc_data.rack_settings.showAddressRange);
	m_plc_rack_title_edit->setText(plc_data.rack_settings.titleTemplate);
	m_plc_rack_plate_edit->setText(plc_data.rack_settings.plateTemplate);

	m_plc_module_labels->setRowCount(0);
	for (auto it = plc_data.moduleLabels.constBegin();
		 it != plc_data.moduleLabels.constEnd(); ++it) {
		plcAddModuleLabelRow(it.key(), it.value());
	}

	// UI columns 0-4 map to data model indices 0,1,2,3,4
	const int ui_to_data[] = {0, 1, 2, 3, 4};

	for (int i = 0; i < 5; ++i) {
		int di = ui_to_data[i];
		m_plc_col_visibility_checkboxes.at(i)->setChecked(
			plc_data.colVisible.value(di, true));
		m_plc_col_width_spinboxes.at(i)->setValue(
			static_cast<int>(plc_data.colWidths.value(di, 40)));

		if (i < plc_data.columnNames.size())
			m_plc_col_name_edits.at(i)->setText(plc_data.columnNames.at(i));
		else
			m_plc_col_name_edits.at(i)->clear();
	}

	// Restore column visual order (translate data model index → table col index)
	QHeaderView *hdr = m_plc_table->horizontalHeader();
	if (!plc_data.columnOrder.isEmpty()) {
		const int data_to_table[] = {0, 1, 2, 3, 4};
		for (int visual = 0; visual < plc_data.columnOrder.size(); ++visual) {
			int data_idx = plc_data.columnOrder.at(visual);
			if (data_idx < 0 || data_idx > 4) continue;
			int logical = data_to_table[data_idx];
			if (logical < 0 || logical >= 5) continue;
			if (hdr->visualIndex(logical) != visual)
				hdr->moveSection(hdr->visualIndex(logical), visual);
		}
	}

	// Ensure scrollbars stay hidden and sync shared scrollbar range
	if (m_plc_table) {
		m_plc_table->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		m_plc_table->verticalScrollBar()->setVisible(false);
	}
	if (m_plc_terminal_table) {
		m_plc_terminal_table->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		m_plc_terminal_table->verticalScrollBar()->setVisible(false);
	}
	if (m_plc_shared_scrollbar && m_plc_table) {
		int max = qMax(m_plc_table->verticalScrollBar()->maximum(),
				   m_plc_terminal_table->verticalScrollBar()->maximum());
		m_plc_shared_scrollbar->setMaximum(max);
	}
}

/**
 * @brief ElementPropertiesEditorWidget::readPlcTable
 * Read the PLC data from the table back into m_data
 */
void ElementPropertiesEditorWidget::readPlcTable()
{
	if (!m_plc_table)
		return;

	ElementData::PlcMasterData plc_data;

	for (int row = 0; row < m_plc_table->rowCount(); ++row) {
		ElementData::PlcIO io;

		auto *type_cb = qobject_cast<QComboBox *>(m_plc_table->cellWidget(row, 0));
		if (type_cb)
			io.type = static_cast<ElementData::PlcIOType>(type_cb->currentData().toInt());

		auto *addr_item = m_plc_table->item(row, 1);
		if (addr_item)
			io.address = addr_item->text();

		auto *func_item = m_plc_table->item(row, 2);
		if (func_item)
			io.functionText = func_item->text();

		auto *comment_item = m_plc_table->item(row, 3);
		if (comment_item)
			io.comment = comment_item->text();

		auto *crossref_item = m_plc_table->item(row, 4);
		if (crossref_item)
			io.crossRef = crossref_item->text();

		// Read the layout columns: module, side and visibility
		if (m_plc_table->columnCount() > 7) {
			auto *module_sb = qobject_cast<QSpinBox *>(m_plc_table->cellWidget(row, 5));
			if (module_sb)
				io.moduleIndex = module_sb->value();
			auto *side_cb = qobject_cast<QComboBox *>(m_plc_table->cellWidget(row, 6));
			if (side_cb)
				io.side = side_cb->currentData().toString();
			auto *show_item = m_plc_table->item(row, 7);
			if (show_item)
				io.hidden = show_item->checkState() != Qt::Checked;
		}

		// Read terminal data from terminal table
		if (m_plc_terminal_table && row < m_plc_terminal_table->rowCount()) {
			auto *tc_sb = qobject_cast<QSpinBox *>(m_plc_terminal_table->cellWidget(row, 0));
			if (tc_sb) {
				io.terminalCount = tc_sb->value();
				for (int i = 0; i < io.terminalCount && i < 4; ++i) {
					auto *term_item = m_plc_terminal_table->item(row, i + 1);
					io.terminals.append(term_item ? term_item->text() : QString());
				}
			}
		}

		plc_data.ios.append(io);
	}

	plc_data.rowHeight = m_plc_row_height_spinbox->value();

	// Save break positions
	for (int i = 0; i < 4; ++i) {
		if (m_plc_break_checkboxes[i]->isChecked())
			plc_data.breakPositions.append(m_plc_break_spinboxes[i]->value());
		else
			plc_data.breakPositions.append(0);
	}

	// UI columns 0-4 map to data model indices 0,1,2,3,4
	const int ui_to_data[] = {0, 1, 2, 3, 4};

	for (int i = 0; i < 5; ++i) {
		int di = ui_to_data[i];
		plc_data.colVisible[di] = m_plc_col_visibility_checkboxes.at(i)->isChecked();
		plc_data.colWidths[di] = m_plc_col_width_spinboxes.at(i)->value();

		QString name = m_plc_col_name_edits.at(i)->text().trimmed();
		if (!name.isEmpty())
			plc_data.columnNames.append(name);
		else
			plc_data.columnNames.append(QString());
	}

	// Save current column visual order (translate table col index → data model index)
	QHeaderView *hdr = m_plc_table->horizontalHeader();
	const int table_to_data[] = {0, 1, 2, 3, 4};
	for (int visual = 0; visual < 5; ++visual) {
		int table_col = hdr->logicalIndex(visual);
		plc_data.columnOrder.append(table_to_data[table_col]);
	}

	plc_data.headerFont = m_plc_header_font;
	plc_data.cellFont = m_plc_cell_font;
	plc_data.showHeaders = m_plc_show_headers_cb->isChecked();

	// Display mode and the layouts of the module box and the rack
	plc_data.displayMode = static_cast<ElementData::PlcDisplayMode>(
		m_plc_display_cb->currentData().toInt());
	plc_data.box_settings.width = m_plc_box_width_spinbox->value();
	plc_data.box_settings.headerHeight = m_plc_box_header_spinbox->value();
	plc_data.box_settings.showSupplyRow = m_plc_box_supply_cb->isChecked();
	plc_data.box_settings.splitSides = m_plc_box_split_cb->isChecked();
	plc_data.box_settings.titleTemplate = m_plc_box_title_edit->text();
	plc_data.box_settings.rowTemplate = m_plc_box_row_edit->text();
	plc_data.box_settings.supplyLabel = m_plc_box_supply_edit->text();
	plc_data.box_settings.leftOuterTemplate = m_plc_box_left_outer_edit->text();
	plc_data.box_settings.leftInnerTemplate = m_plc_box_left_inner_edit->text();
	plc_data.box_settings.rightInnerTemplate = m_plc_box_right_inner_edit->text();
	plc_data.box_settings.rightOuterTemplate = m_plc_box_right_outer_edit->text();
	plc_data.box_settings.outerZoneWidth = m_plc_box_outer_width_spinbox->value();
	plc_data.box_settings.columnsPerSide = m_plc_box_columns_spinbox->value();
	plc_data.box_settings.terminalMark =
		static_cast<ElementData::PlcBoxTerminalMark>(
			m_plc_box_terminal_mark_cb->currentData().toInt());
	plc_data.box_settings.channelMark =
		static_cast<ElementData::PlcBoxChannelMark>(
			m_plc_box_channel_mark_cb->currentData().toInt());
	plc_data.box_settings.footerTemplate = m_plc_box_footer_edit->text();
	for (int row = 0; row < m_plc_box_supply_rows->rowCount(); ++row) {
		ElementData::PlcSupplyRow supply;
		auto *terminal_item = m_plc_box_supply_rows->item(row, 0);
		if (terminal_item)
			supply.terminal = terminal_item->text();
		auto *text_item = m_plc_box_supply_rows->item(row, 1);
		if (text_item)
			supply.text = text_item->text();
		auto *ref_item = m_plc_box_supply_rows->item(row, 2);
		if (ref_item)
			supply.crossRef = ref_item->text();
		auto *side_cb = qobject_cast<QComboBox *>(
			m_plc_box_supply_rows->cellWidget(row, 3));
		if (side_cb)
			supply.side = side_cb->currentData().toString();
		plc_data.box_settings.supply_rows.append(supply);
	}
	plc_data.rack_settings.slotWidth = m_plc_rack_slot_w_spinbox->value();
	plc_data.rack_settings.slotHeight = m_plc_rack_slot_h_spinbox->value();
	plc_data.rack_settings.showAddressRange = m_plc_rack_range_cb->isChecked();
	plc_data.rack_settings.titleTemplate = m_plc_rack_title_edit->text();
	plc_data.rack_settings.plateTemplate = m_plc_rack_plate_edit->text();

	for (int row = 0; row < m_plc_module_labels->rowCount(); ++row) {
		auto *module_sb = qobject_cast<QSpinBox *>(
			m_plc_module_labels->cellWidget(row, 0));
		auto *label_item = m_plc_module_labels->item(row, 1);
		if (module_sb && module_sb->value() >= 0 && label_item
			&& !label_item->text().isEmpty()) {
			plc_data.moduleLabels.insert(module_sb->value(), label_item->text());
		}
	}

	m_data.setPlcMasterData(plc_data);
}

/**
 * @brief ElementPropertiesEditorWidget::plcAddRow
 * Add a new empty row to the PLC IO table
 */
void ElementPropertiesEditorWidget::plcAddRow()
{
	if (!m_plc_table)
		return;

	int row = m_plc_table->rowCount();
	m_plc_table->insertRow(row);

	// Type combo
	auto *type_cb = new QComboBox(m_plc_table);
	QStringList plc_types = ElementData::plcIOTypeList();
	for (int t = 0; t < plc_types.size(); ++t) {
		type_cb->addItem(plc_types.at(t), t);
	}
	m_plc_table->setCellWidget(row, 0, type_cb);

	m_plc_table->setItem(row, 1, new QTableWidgetItem());
	m_plc_table->setItem(row, 2, new QTableWidgetItem());
	m_plc_table->setItem(row, 3, new QTableWidgetItem());

	auto *crossref_item = new QTableWidgetItem();
	crossref_item->setFlags(crossref_item->flags() & ~Qt::ItemIsEditable);
	m_plc_table->setItem(row, 4, crossref_item);

	// Module, side and visibility of the row
	plcSetupExtraColumns(row, ElementData::PlcIO());

	// Terminal table row
	if (m_plc_terminal_table) {
		m_plc_terminal_table->insertRow(row);

		// Ensure enough columns (at least Nb + T1)
		while (m_plc_terminal_table->columnCount() < 2)
			m_plc_terminal_table->insertColumn(m_plc_terminal_table->columnCount());

		auto *tc_sb = new QSpinBox(m_plc_terminal_table);
		tc_sb->setMinimum(1);
		tc_sb->setMaximum(4);
		tc_sb->setValue(1);
		m_plc_terminal_table->setCellWidget(row, 0, tc_sb);
		connect(tc_sb, QOverload<int>::of(&QSpinBox::valueChanged),
			this, [this, row](int val) { plcTerminalCountChanged(row, val); });

		// T1 editable, rest gray
		auto *t1_item = new QTableWidgetItem();
		m_plc_terminal_table->setItem(row, 1, t1_item);

		for (int i = 2; i < m_plc_terminal_table->columnCount(); ++i) {
			auto *item = new QTableWidgetItem();
			item->setFlags(item->flags() & ~Qt::ItemIsEditable);
			item->setBackground(QColor(230, 230, 230));
			m_plc_terminal_table->setItem(row, i, item);
		}
	}
}

/**
 * @brief ElementPropertiesEditorWidget::plcTerminalCountChanged
 * Enable/disable T1-T4 cells and grow columns based on terminal count spinner for a row
 */
void ElementPropertiesEditorWidget::plcTerminalCountChanged(int row, int count)
{
	Q_UNUSED(row)
	Q_UNUSED(count)
	if (!m_plc_terminal_table)
		return;

	// Find max terminal count across all rows
	int max_tc = 1;
	for (int r = 0; r < m_plc_terminal_table->rowCount(); ++r) {
		auto *sb = qobject_cast<QSpinBox *>(m_plc_terminal_table->cellWidget(r, 0));
		if (sb && sb->value() > max_tc)
			max_tc = sb->value();
	}

	// Ensure enough columns
	int needed = max_tc + 1; // +1 for Nb column
	while (m_plc_terminal_table->columnCount() < needed)
		m_plc_terminal_table->insertColumn(m_plc_terminal_table->columnCount());

	// Rebuild headers
	QStringList th;
	th << tr("Nb.");
	for (int i = 1; i < m_plc_terminal_table->columnCount(); ++i)
		th << tr("T%1").arg(i);
	m_plc_terminal_table->setHorizontalHeaderLabels(th);

	// Enable/disable cells per row
	for (int r = 0; r < m_plc_terminal_table->rowCount(); ++r) {
		auto *sb = qobject_cast<QSpinBox *>(m_plc_terminal_table->cellWidget(r, 0));
		int tc = sb ? sb->value() : 1;
		for (int c = 1; c < m_plc_terminal_table->columnCount(); ++c) {
			auto *item = m_plc_terminal_table->item(r, c);
			if (!item) {
				item = new QTableWidgetItem();
				m_plc_terminal_table->setItem(r, c, item);
			}
			if (c <= tc) {
				item->setFlags(item->flags() | Qt::ItemIsEditable);
				item->setBackground(Qt::NoBrush);
			} else {
				item->setFlags(item->flags() & ~Qt::ItemIsEditable);
				item->setText(QString());
				item->setBackground(QColor(230, 230, 230));
			}
		}
	}
}

/**
 * @brief ElementPropertiesEditorWidget::plcRemoveRow
 * Remove selected rows from the PLC IO table
 */
void ElementPropertiesEditorWidget::plcRemoveRow()
{
	if (!m_plc_table)
		return;

	QModelIndexList selected = m_plc_table->selectionModel()->selectedRows();
	if (selected.isEmpty())
		return;

	// Remove from bottom to top
	std::sort(selected.begin(), selected.end(),
		[](const QModelIndex &a, const QModelIndex &b) { return a.row() > b.row(); });

	for (const QModelIndex &idx : selected) {
		m_plc_table->removeRow(idx.row());
		if (m_plc_terminal_table && idx.row() < m_plc_terminal_table->rowCount())
			m_plc_terminal_table->removeRow(idx.row());
	}
}

/**
 * @brief ElementPropertiesEditorWidget::plcMoveRowUp
 * Move the selected rows one row up. The IO table and the terminal
 * table are rebuilt from the dialog's own data, so both stay in step.
 */
void ElementPropertiesEditorWidget::plcMoveRowUp()
{
	if (!m_plc_table)
		return;

	QModelIndexList selected = m_plc_table->selectionModel()->selectedRows();
	if (selected.isEmpty())
		return;
	QList<int> rows;
	for (const QModelIndex &idx : selected)
		rows << idx.row();
	std::sort(rows.begin(), rows.end());
	if (rows.first() == 0)
		rows.removeFirst();
	if (rows.isEmpty())
		return;

	readPlcTable();
	auto &ios = m_data.m_plc_master_data.ios;
	QVector<bool> moving(ios.size(), false);
	for (int row : rows) {
		if (row < ios.size())
			moving[row] = true;
	}
	QList<int> moved;
	for (int row : rows) {
		if (row <= 0 || row >= ios.size() || moving.at(row - 1))
			continue;
		ios.swapItemsAt(row, row - 1);
		std::swap(moving[row], moving[row - 1]);
		moved << row - 1;
	}
	if (moved.isEmpty())
		return;

	populatePlcTable();
	m_plc_table->clearSelection();
	for (int row : moved)
		m_plc_table->selectRow(row);
}

/**
 * @brief ElementPropertiesEditorWidget::plcMoveRowDown
 * Move the selected rows one row down.
 */
void ElementPropertiesEditorWidget::plcMoveRowDown()
{
	if (!m_plc_table)
		return;

	QModelIndexList selected = m_plc_table->selectionModel()->selectedRows();
	if (selected.isEmpty())
		return;
	QList<int> rows;
	for (const QModelIndex &idx : selected)
		rows << idx.row();
	std::sort(rows.begin(), rows.end());
	if (rows.last() >= m_plc_table->rowCount() - 1)
		rows.removeLast();
	if (rows.isEmpty())
		return;

	readPlcTable();
	auto &ios = m_data.m_plc_master_data.ios;
	QVector<bool> moving(ios.size(), false);
	for (int row : rows) {
		if (row < ios.size())
			moving[row] = true;
	}
	QList<int> moved;
	for (int i = rows.size() - 1; i >= 0; --i) {
		int row = rows.at(i);
		if (row < 0 || row + 1 >= ios.size() || moving.at(row + 1))
			continue;
		ios.swapItemsAt(row, row + 1);
		std::swap(moving[row], moving[row + 1]);
		moved << row + 1;
	}
	if (moved.isEmpty())
		return;

	populatePlcTable();
	m_plc_table->clearSelection();
	for (int row : moved)
		m_plc_table->selectRow(row);
}

/**
 * @brief ElementPropertiesEditorWidget::plcDisplayModeChanged
 * Show the layout settings of the chosen display.
 */
void ElementPropertiesEditorWidget::plcDisplayModeChanged(int index)
{
	if (m_plc_display_stack)
		m_plc_display_stack->setCurrentIndex(index);
}

/**
 * @brief ElementPropertiesEditorWidget::plcPasteFromClipboard
 * Paste IO data from clipboard (tab-separated, e.g. from Excel)
 */
void ElementPropertiesEditorWidget::plcPasteFromClipboard()
{
	if (!m_plc_table)
		return;

	QString clipboard_text = QApplication::clipboard()->text();
	if (clipboard_text.isEmpty())
		return;

	QStringList lines = clipboard_text.split('\n', Qt::SkipEmptyParts);
	if (lines.isEmpty())
		return;

	bool has_tabs = false;
	for (const QString &line : lines) {
		if (line.contains('\t')) {
			has_tabs = true;
			break;
		}
	}

	if (!has_tabs) {
		// Vertical paste: values go down the same column
		int target_col = m_plc_table->currentColumn();
		if (target_col < 0) target_col = 0;
		int target_row = m_plc_table->currentRow();
		if (target_row < 0) target_row = 0;
		int max_rows = m_plc_table->rowCount();

		for (int i = 0; i < lines.size(); ++i) {
			int row = target_row + i;
			if (row >= max_rows) break;
			plcSetCellFromValue(row, target_col, lines.at(i).trimmed());
		}
	} else {
		// Horizontal paste: each line is a separate IO row
		int target_row = m_plc_table->currentRow();
		if (target_row < 0) target_row = 0;
		int max_rows = m_plc_table->rowCount();

		for (int i = 0; i < lines.size(); ++i) {
			int row = target_row + i;
			if (row >= max_rows) break;
			QStringList cells = lines.at(i).split('\t');
			for (int c = 0; c < cells.size(); ++c) {
				if (c > 4) break;
				plcSetCellFromValue(row, c, cells.at(c).trimmed());
			}
		}
	}
}

/**
 * @brief ElementPropertiesEditorWidget::plcSetCellFromValue
 * Set a single table cell value, respecting the column widget type.
 */
void ElementPropertiesEditorWidget::plcSetCellFromValue(int row, int col, const QString &val)
{
	if (!m_plc_table || row < 0 || col < 0 || col > 4)
		return;

	if (col == 0) {
		auto *type_cb = qobject_cast<QComboBox*>(m_plc_table->cellWidget(row, col));
		if (!type_cb)
			return;
		if (!val.isEmpty()) {
			QStringList plc_types = ElementData::plcIOTypeList();
			for (int t = 0; t < plc_types.size(); ++t) {
				if (plc_types.at(t).compare(val, Qt::CaseInsensitive) == 0) {
					type_cb->setCurrentIndex(t);
					return;
				}
			}
		}
	}
	else if (col == 4) {
		// CrossRef - read-only
		auto *item = new QTableWidgetItem(val);
		item->setFlags(item->flags() & ~Qt::ItemIsEditable);
		m_plc_table->setItem(row, col, item);
	}
	else {
		// Text columns: Address, Function, Comment
		m_plc_table->setItem(row, col, new QTableWidgetItem(val));
	}
}

/**
 * @brief ElementPropertiesEditorWidget::plcSelectHeaderFont
 * Open font dialog to select column header font
 */
void ElementPropertiesEditorWidget::plcSelectHeaderFont()
{
	bool ok;
	QFont font = QFontDialog::getFont(&ok, m_plc_header_font, this,
		tr("Column header formatting"), QFontDialog::DontUseNativeDialog);
	if (ok) {
		m_plc_header_font = font;
		m_plc_header_font_btn->setText(tr("Heading font size: %1 %2pt")
			.arg(font.family()).arg(font.pointSize()));
	}
}

/**
 * @brief ElementPropertiesEditorWidget::plcSelectCellFont
 * Open font dialog to select cell text font
 */
void ElementPropertiesEditorWidget::plcSelectCellFont()
{
	bool ok;
	QFont font = QFontDialog::getFont(&ok, m_plc_cell_font, this,
		tr("Cell text font"), QFontDialog::DontUseNativeDialog);
	if (ok) {
		m_plc_cell_font = font;
		m_plc_cell_font_btn->setText(tr("Font size: %1 %2pt")
			.arg(font.family()).arg(font.pointSize()));
	}
}
