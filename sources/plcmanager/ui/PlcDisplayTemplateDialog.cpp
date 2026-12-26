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
#include "PlcDisplayTemplateDialog.h"

#include "../../factory/elementpicturefactory.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPicture>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QTableWidget>
#include <QVBoxLayout>

#include <algorithm>

namespace {

enum BindingColumn {
	TargetColumn = 0,
	SourceColumn,
	SeparatorColumn,
	PrefixColumn,
	SuffixColumn,
	FormatColumn,
	EmptyTextColumn,
	ConditionColumn,
	OmitColumn,
	BindingColumnCount
};

QString kindLabel(const QString &kind)
{
	if (kind == QLatin1String("module_card"))
		return PlcDisplayTemplateDialog::tr("Module card");
	if (kind == QLatin1String("table"))
		return PlcDisplayTemplateDialog::tr("Table");
	if (kind == QLatin1String("rack_overview"))
		return PlcDisplayTemplateDialog::tr("Rack overview");
	if (kind == QLatin1String("channel_exploded"))
		return PlcDisplayTemplateDialog::tr("Channel symbol");
	if (kind == QLatin1String("summary"))
		return PlcDisplayTemplateDialog::tr("Summary");
	return kind;
}

void setItem(QTableWidget *table, int row, int column, const QString &text)
{
	table->setItem(row, column, new QTableWidgetItem(text));
}

QString itemText(const QTableWidget *table, int row, int column)
{
	const QTableWidgetItem *item = table->item(row, column);
	return item ? item->text() : QString();
}

} // namespace

PlcDisplayTemplateDialog::PlcDisplayTemplateDialog(
		const PlcDisplayTemplate &display_template,
		const PlcDisplayModule &sample_module,
		const PlcDisplayRack &sample_rack,
		QWidget *parent) :
	QDialog(parent),
	m_template(display_template),
	m_module(sample_module),
	m_rack(sample_rack)
{
	setObjectName(QStringLiteral("plc_display_template_dialog"));
	setModal(true);
	setWindowTitle(tr("PLC Display Template"));
	setMinimumSize(980, 620);

	auto *main_layout = new QVBoxLayout(this);
	auto *content_layout = new QHBoxLayout();
	main_layout->addLayout(content_layout, 1);

	auto *left_layout = new QVBoxLayout();
	content_layout->addLayout(left_layout, 3);

	auto *form = new QFormLayout();
	m_id = new QLineEdit(this);
	m_id->setObjectName(QStringLiteral("plc_display_template_id"));
	m_name = new QLineEdit(this);
	m_name->setObjectName(QStringLiteral("plc_display_template_name"));
	m_comment = new QLineEdit(this);
	m_comment->setObjectName(QStringLiteral("plc_display_template_comment"));
	m_kind = new QComboBox(this);
	m_kind->setObjectName(QStringLiteral("plc_display_template_kind"));
	for (const QString &kind : PlcDisplayTemplate::kinds())
		m_kind->addItem(kindLabel(kind), kind);
	form->addRow(tr("ID"), m_id);
	form->addRow(tr("Name"), m_name);
	form->addRow(tr("Kind"), m_kind);
	form->addRow(tr("Comment"), m_comment);
	left_layout->addLayout(form);

	auto *parameters = new QGroupBox(tr("Parameters"), this);
	auto *parameters_layout = new QHBoxLayout(parameters);
	const auto add_spin = [this, parameters](const QString &object_name,
											const QString &label, int minimum,
											int maximum, int value) {
		auto *box = new QWidget(parameters);
		auto *layout = new QVBoxLayout(box);
		layout->setContentsMargins(0, 0, 0, 0);
		layout->setSpacing(2);
		auto *caption = new QLabel(label, box);
		auto *spin = new QSpinBox(box);
		spin->setObjectName(object_name);
		spin->setRange(minimum, maximum);
		spin->setValue(value);
		layout->addWidget(caption);
		layout->addWidget(spin);
		return spin;
	};
	m_width = add_spin(QStringLiteral("plc_display_param_width"), tr("Width"),
					   80, 2000, 300);
	m_row_height = add_spin(QStringLiteral("plc_display_param_row_height"),
							tr("Row height"), 8, 120, 22);
	m_header_height = add_spin(QStringLiteral("plc_display_param_header_height"),
							   tr("Header"), 16, 400, 56);
	m_bottom_margin = add_spin(QStringLiteral("plc_display_param_bottom_margin"),
							   tr("Bottom margin"), 0, 200, 12);
	auto *check_layout = new QVBoxLayout();
	m_show_unused = new QCheckBox(tr("Show unused"), parameters);
	m_show_unused->setObjectName(QStringLiteral("plc_display_param_show_unused"));
	m_show_power = new QCheckBox(tr("Show power"), parameters);
	m_show_power->setObjectName(QStringLiteral("plc_display_param_show_power"));
	m_show_communication = new QCheckBox(tr("Show communication"), parameters);
	m_show_communication->setObjectName(QStringLiteral("plc_display_param_show_communication"));
	check_layout->addWidget(m_show_unused);
	check_layout->addWidget(m_show_power);
	check_layout->addWidget(m_show_communication);
	check_layout->addStretch(1);
	parameters_layout->addWidget(m_width);
	parameters_layout->addWidget(m_row_height);
	parameters_layout->addWidget(m_header_height);
	parameters_layout->addWidget(m_bottom_margin);
	parameters_layout->addLayout(check_layout);
	left_layout->addWidget(parameters);

	auto *bindings_group = new QGroupBox(tr("Bindings"), this);
	auto *bindings_layout = new QVBoxLayout(bindings_group);
	m_bindings = new QTableWidget(bindings_group);
	m_bindings->setObjectName(QStringLiteral("plc_display_bindings"));
	m_bindings->setColumnCount(BindingColumnCount);
	m_bindings->setHorizontalHeaderLabels({
		tr("Target"), tr("Source"), tr("Separator"), tr("Prefix"), tr("Suffix"),
		tr("Format"), tr("Empty text"), tr("Condition"), tr("Omit if empty")});
	m_bindings->horizontalHeader()->setStretchLastSection(false);
	m_bindings->horizontalHeader()->setSectionResizeMode(QHeaderView::Interactive);
	m_bindings->setColumnWidth(TargetColumn, 90);
	m_bindings->setColumnWidth(SourceColumn, 170);
	m_bindings->setColumnWidth(SeparatorColumn, 60);
	m_bindings->setColumnWidth(PrefixColumn, 55);
	m_bindings->setColumnWidth(SuffixColumn, 55);
	m_bindings->setColumnWidth(FormatColumn, 65);
	m_bindings->setColumnWidth(EmptyTextColumn, 80);
	m_bindings->setColumnWidth(ConditionColumn, 100);
	m_bindings->setColumnWidth(OmitColumn, 55);
	m_bindings->verticalHeader()->setVisible(false);
	m_bindings->setSelectionBehavior(QAbstractItemView::SelectRows);
	bindings_layout->addWidget(m_bindings, 1);

	auto *binding_buttons = new QHBoxLayout();
	auto *add = new QPushButton(tr("Add binding"), bindings_group);
	add->setObjectName(QStringLiteral("plc_display_binding_add"));
	auto *remove = new QPushButton(tr("Remove binding"), bindings_group);
	remove->setObjectName(QStringLiteral("plc_display_binding_remove"));
	auto *up = new QPushButton(tr("Up"), bindings_group);
	up->setObjectName(QStringLiteral("plc_display_binding_up"));
	auto *down = new QPushButton(tr("Down"), bindings_group);
	down->setObjectName(QStringLiteral("plc_display_binding_down"));
	binding_buttons->addWidget(add);
	binding_buttons->addWidget(remove);
	binding_buttons->addWidget(up);
	binding_buttons->addWidget(down);
	binding_buttons->addStretch(1);
	bindings_layout->addLayout(binding_buttons);
	left_layout->addWidget(bindings_group, 1);

	auto *preview_group = new QGroupBox(tr("Preview"), this);
	auto *preview_layout = new QVBoxLayout(preview_group);
	m_preview = new QLabel(preview_group);
	m_preview->setObjectName(QStringLiteral("plc_display_preview"));
	m_preview->setMinimumSize(440, 400);
	m_preview->setAlignment(Qt::AlignCenter);
	m_preview->setStyleSheet(QStringLiteral(
			"QLabel { background-color: #ffffff; border: 1px solid #b0b0b0; }"));
	preview_layout->addWidget(m_preview, 1);
	content_layout->addWidget(preview_group, 2);

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons, &QDialogButtonBox::accepted, this, &QDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
	main_layout->addWidget(buttons);

	connect(add, &QPushButton::clicked, this, &PlcDisplayTemplateDialog::addBinding);
	connect(remove, &QPushButton::clicked, this, &PlcDisplayTemplateDialog::removeBinding);
	connect(up, &QPushButton::clicked, this, &PlcDisplayTemplateDialog::moveBindingUp);
	connect(down, &QPushButton::clicked, this, &PlcDisplayTemplateDialog::moveBindingDown);
	connect(m_bindings, &QTableWidget::cellChanged,
			this, [this](int, int) { if (!m_loading) updatePreview(); });
	connect(m_bindings, &QTableWidget::itemChanged,
			this, [this](QTableWidgetItem *) { if (!m_loading) updatePreview(); });
	for (QLineEdit *edit : {m_id, m_name, m_comment})
		connect(edit, &QLineEdit::textChanged,
				this, [this](const QString &) { if (!m_loading) updatePreview(); });
	connect(m_kind, &QComboBox::currentIndexChanged,
			this, [this](int) { if (!m_loading) updatePreview(); });
	for (QSpinBox *spin : {m_width, m_row_height, m_header_height, m_bottom_margin})
		connect(spin, qOverload<int>(&QSpinBox::valueChanged),
				this, [this](int) { if (!m_loading) updatePreview(); });
	for (QCheckBox *check : {m_show_unused, m_show_power, m_show_communication})
		connect(check, &QCheckBox::toggled,
				this, [this](bool) { if (!m_loading) updatePreview(); });

	loadTemplate(display_template);
	updatePreview();
}

PlcDisplayTemplate PlcDisplayTemplateDialog::displayTemplate() const
{
	PlcDisplayTemplate item = m_template;
	item.id = m_id->text();
	item.name = m_name->text();
	item.comment = m_comment->text();
	item.kind = m_kind->currentData().toString();
	item.parameters.insert(QStringLiteral("width"), QString::number(m_width->value()));
	item.parameters.insert(QStringLiteral("row_height"), QString::number(m_row_height->value()));
	item.parameters.insert(QStringLiteral("header_height"), QString::number(m_header_height->value()));
	item.parameters.insert(QStringLiteral("bottom_margin"), QString::number(m_bottom_margin->value()));
	item.parameters.insert(QStringLiteral("show_unused"),
						   m_show_unused->isChecked() ? QStringLiteral("true")
													  : QStringLiteral("false"));
	item.parameters.insert(QStringLiteral("show_power"),
						   m_show_power->isChecked() ? QStringLiteral("true")
													 : QStringLiteral("false"));
	item.parameters.insert(QStringLiteral("show_communication"),
						   m_show_communication->isChecked() ? QStringLiteral("true")
															 : QStringLiteral("false"));
	item.bindings = editedBindings();
	return item;
}

void PlcDisplayTemplateDialog::loadTemplate(const PlcDisplayTemplate &display_template)
{
	m_loading = true;
	m_template = display_template;
	m_id->setText(display_template.id);
	m_name->setText(display_template.name);
	m_comment->setText(display_template.comment);
	const int kind_index = m_kind->findData(display_template.kind);
	if (kind_index >= 0)
		m_kind->setCurrentIndex(kind_index);
	m_width->setValue(display_template.intParameter(QStringLiteral("width"), 300));
	m_row_height->setValue(display_template.intParameter(QStringLiteral("row_height"), 22));
	m_header_height->setValue(display_template.intParameter(QStringLiteral("header_height"), 56));
	m_bottom_margin->setValue(display_template.intParameter(QStringLiteral("bottom_margin"), 12));
	m_show_unused->setChecked(display_template.boolParameter(QStringLiteral("show_unused"), true));
	m_show_power->setChecked(display_template.boolParameter(QStringLiteral("show_power"), true));
	m_show_communication->setChecked(
				display_template.boolParameter(QStringLiteral("show_communication"), true));
	fillBindings(display_template.bindings);
	m_loading = false;
}

void PlcDisplayTemplateDialog::fillBindings(
		const QList<PlcDisplayTemplateBinding> &bindings)
{
	const QSignalBlocker blocker(m_bindings);
	m_bindings->setRowCount(0);
	for (const PlcDisplayTemplateBinding &binding : bindings) {
		const int row = m_bindings->rowCount();
		m_bindings->insertRow(row);
		setItem(m_bindings, row, TargetColumn, binding.target);
		setItem(m_bindings, row, SourceColumn, binding.source);
		setItem(m_bindings, row, SeparatorColumn, binding.separator);
		setItem(m_bindings, row, PrefixColumn, binding.prefix);
		setItem(m_bindings, row, SuffixColumn, binding.suffix);
		setItem(m_bindings, row, FormatColumn, binding.format);
		setItem(m_bindings, row, EmptyTextColumn, binding.empty_text);
		setItem(m_bindings, row, ConditionColumn, binding.condition);
		auto *omit = new QTableWidgetItem();
		omit->setFlags(omit->flags() | Qt::ItemIsUserCheckable);
		omit->setCheckState(binding.omit_if_empty ? Qt::Checked : Qt::Unchecked);
		m_bindings->setItem(row, OmitColumn, omit);
	}
}

QList<PlcDisplayTemplateBinding> PlcDisplayTemplateDialog::editedBindings() const
{
	QList<PlcDisplayTemplateBinding> result;
	for (int row = 0 ; row < m_bindings->rowCount() ; ++row) {
		PlcDisplayTemplateBinding binding;
		binding.target = itemText(m_bindings, row, TargetColumn);
		binding.source = itemText(m_bindings, row, SourceColumn);
		if (binding.target.isEmpty() && binding.source.isEmpty())
			continue;
		binding.separator = itemText(m_bindings, row, SeparatorColumn);
		binding.prefix = itemText(m_bindings, row, PrefixColumn);
		binding.suffix = itemText(m_bindings, row, SuffixColumn);
		binding.format = itemText(m_bindings, row, FormatColumn);
		binding.empty_text = itemText(m_bindings, row, EmptyTextColumn);
		binding.condition = itemText(m_bindings, row, ConditionColumn);
		const QTableWidgetItem *omit = m_bindings->item(row, OmitColumn);
		binding.omit_if_empty = omit
				? omit->checkState() == Qt::Checked : true;
		result.append(binding);
	}
	return result;
}

void PlcDisplayTemplateDialog::addBinding()
{
	const int row = m_bindings->rowCount();
	m_bindings->insertRow(row);
	setItem(m_bindings, row, TargetColumn, QStringLiteral("row"));
	setItem(m_bindings, row, SourceColumn, QStringLiteral("%{channel.address}"));
	setItem(m_bindings, row, SeparatorColumn, QStringLiteral("  "));
	for (int column : {PrefixColumn, SuffixColumn, FormatColumn,
					   EmptyTextColumn, ConditionColumn})
		setItem(m_bindings, row, column, QString());
	auto *omit = new QTableWidgetItem();
	omit->setFlags(omit->flags() | Qt::ItemIsUserCheckable);
	omit->setCheckState(Qt::Checked);
	m_bindings->setItem(row, OmitColumn, omit);
	m_bindings->selectRow(row);
	updatePreview();
}

void PlcDisplayTemplateDialog::removeBinding()
{
	QList<int> rows;
	if (m_bindings->selectionModel()) {
		for (const QModelIndex &index : m_bindings->selectionModel()->selectedRows())
			rows << index.row();
	}
	if (rows.isEmpty() && m_bindings->currentRow() >= 0)
		rows << m_bindings->currentRow();
	std::sort(rows.begin(), rows.end(), std::greater<int>());
	for (const int row : rows)
		if (row >= 0 && row < m_bindings->rowCount())
			m_bindings->removeRow(row);
	updatePreview();
}

void PlcDisplayTemplateDialog::moveBindingUp()
{
	moveSelectedBinding(-1);
}

void PlcDisplayTemplateDialog::moveBindingDown()
{
	moveSelectedBinding(1);
}

void PlcDisplayTemplateDialog::moveSelectedBinding(int delta)
{
	const int row = m_bindings->currentRow();
	const int target = row + delta;
	if (row < 0 || target < 0 || target >= m_bindings->rowCount())
		return;
	const QSignalBlocker blocker(m_bindings);
	for (int column = 0 ; column < m_bindings->columnCount() ; ++column) {
		QTableWidgetItem *first = m_bindings->takeItem(row, column);
		QTableWidgetItem *second = m_bindings->takeItem(target, column);
		m_bindings->setItem(row, column, second);
		m_bindings->setItem(target, column, first);
	}
	m_bindings->setCurrentCell(target, SourceColumn);
	updatePreview();
}

QDomDocument PlcDisplayTemplateDialog::previewDefinition(
		const PlcDisplayTemplate &display_template) const
{
	if (display_template.kind == QLatin1String("rack_overview")
			|| display_template.kind == QLatin1String("summary")) {
		PlcDisplayRack rack = m_rack;
		if (rack.modules.isEmpty()) {
			rack.stationName = m_module.stationName;
			rack.stationPlant = m_module.stationPlant;
			rack.stationLocation = m_module.stationLocation;
			rack.deviceKind = m_module.deviceKind;
			rack.deviceName = m_module.deviceName;
			rack.deviceLabel = m_module.deviceLabel;
			rack.deviceType = m_module.deviceType;
			rack.deviceOrderNumber = m_module.deviceOrderNumber;
			if (m_module.module_uuid.isNull() && m_module.title.isEmpty()
					&& m_module.channels.isEmpty() && m_module.terminals.isEmpty()) {
				rack.modules = {};
			} else {
				rack.modules = {m_module};
			}
		}
		if (display_template.kind == QLatin1String("rack_overview"))
			return PlcDisplayRenderer::rackOverviewDefinition(display_template, rack);
		return PlcDisplayRenderer::summaryDefinition(display_template, rack);
	}
	if (m_module.module_uuid.isNull() && m_module.title.isEmpty()
			&& m_module.channels.isEmpty() && m_module.terminals.isEmpty())
		return QDomDocument();
	return PlcDisplayRenderer::definition(display_template, m_module);
}

void PlcDisplayTemplateDialog::updatePreview()
{
	if (!m_preview || m_loading)
		return;
	const PlcDisplayTemplate item = displayTemplate();
	const QDomDocument document = previewDefinition(item);
	const QDomElement definition = document.documentElement();
	if (definition.isNull()) {
		m_preview->setPixmap(QPixmap());
		m_preview->setText(tr("No preview data"));
		return;
	}
	const int width = qMax(1, definition.attribute(QStringLiteral("width")).toInt());
	const int height = qMax(1, definition.attribute(QStringLiteral("height")).toInt());
	const int hotspot_x = definition.attribute(QStringLiteral("hotspot_x")).toInt();
	const int hotspot_y = definition.attribute(QStringLiteral("hotspot_y")).toInt();
	const QPicture picture =
			ElementPictureFactory::instance()->pictureFromDefinition(definition);
	QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
	image.fill(Qt::white);
	QPainter painter(&image);
	painter.setRenderHint(QPainter::Antialiasing, true);
	painter.translate(hotspot_x, hotspot_y);
	painter.drawPicture(0, 0, picture);
	const QDomElement description =
			definition.firstChildElement(QStringLiteral("description"));
	for (QDomElement terminal =
		 description.firstChildElement(QStringLiteral("terminal"));
		 !terminal.isNull();
		 terminal = terminal.nextSiblingElement(QStringLiteral("terminal"))) {
		const QPointF point(terminal.attribute(QStringLiteral("x")).toDouble(),
							terminal.attribute(QStringLiteral("y")).toDouble());
		painter.setPen(QPen(QColor(QStringLiteral("#c0392b")), 1));
		painter.setBrush(QColor(QStringLiteral("#f5b7b1")));
		painter.drawEllipse(point, 3.0, 3.0);
	}
	painter.end();
	QPixmap preview = QPixmap::fromImage(image);
	const QSize target = m_preview->size() - QSize(8, 8);
	if (target.width() > 0 && target.height() > 0
			&& (preview.width() > target.width() || preview.height() > target.height())) {
		preview = preview.scaled(target, Qt::KeepAspectRatio,
								 Qt::SmoothTransformation);
	}
	m_preview->setPixmap(preview);
}
