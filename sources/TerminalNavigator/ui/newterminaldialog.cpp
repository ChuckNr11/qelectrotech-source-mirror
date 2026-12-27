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
#include "newterminaldialog.h"
#include "terminalnavigatorpropertieswidget.h"

#include <TerminalNavigator/terminalnavigator.h>
#include <TerminalNavigator/terminalnumbering.h>
#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalstrip.h>
#include <ElementsCollection/elementslocation.h>
#include <placesuggestions.h>
#include <qetproject.h>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QSignalBlocker>
#include <QSizePolicy>
#include <QSpinBox>
#include <QVBoxLayout>

NewTerminalDialog::NewTerminalDialog(QETProject *project,
									 QWidget *parent,
									 const QString &installation,
									 const QString &location,
									 TerminalStrip *strip) :
	QDialog(parent),
	m_project(project),
	m_existing_strip(strip)
{
	setWindowTitle(tr("New terminal"));
	setMinimumWidth(460);

	QSet<QString> groups_;
	QStringList installations_, locations_;
	if (project) {
		const auto places_ = PlaceSuggestions::places(project);
		installations_ = PlaceSuggestions::plants(places_);
		locations_ = PlaceSuggestions::locations(places_, QString());
		for (TerminalStrip *strip_ : project->terminalStrip()) {
			if (!strip_) {
				continue;
			}
			installations_ = PlaceSuggestions::merged(
				installations_, QStringList{strip_->installation()});
			locations_ = PlaceSuggestions::merged(
				locations_, QStringList{strip_->location()});
			groups_.insert(strip_->name());
		}
	}
	installations_ = PlaceSuggestions::merged(
		installations_, QStringList{installation, strip ? strip->installation() : QString()});
	locations_ = PlaceSuggestions::merged(
		locations_, QStringList{location, strip ? strip->location() : QString()});
	auto sorted_ = [](const QSet<QString> &set_) {
		QStringList list_ = set_.values();
		list_.sort(Qt::CaseInsensitive);
		return list_;
	};

	m_installation_cb = new QComboBox(this);
	m_installation_cb->setObjectName(QStringLiteral("installation_combo"));
	m_installation_cb->setEditable(true);
	for (const auto &text_ : installations_) {
		m_installation_cb->addItem(text_);
	}
	QString installation_;
	QString location_;
	if (strip) {
		installation_ = strip->installation();
		location_ = strip->location();
	}
	if (!installation.trimmed().isEmpty()) {
		installation_ = installation.trimmed();
	}
	if (!location.trimmed().isEmpty()) {
		location_ = location.trimmed();
	}
	m_installation_cb->setCurrentText(installation_);

	m_location_cb = new QComboBox(this);
	m_location_cb->setObjectName(QStringLiteral("location_combo"));
	m_location_cb->setEditable(true);
	for (const auto &text_ : locations_) {
		m_location_cb->addItem(text_);
	}
	m_location_cb->setCurrentText(location_);

	m_group_cb = new QComboBox(this);
	m_group_cb->setObjectName(QStringLiteral("group_combo"));
	m_group_cb->setEditable(true);
	for (const auto &text_ : sorted_(groups_)) {
		m_group_cb->addItem(text_);
	}
	const QString group_ = strip ? strip->name() : QString();
	m_group_cb->setCurrentText(group_);
	connect(m_group_cb, QOverload<int>::of(&QComboBox::activated),
			this, &NewTerminalDialog::groupActivated);

	m_count_sb = new QSpinBox(this);
	m_count_sb->setRange(1, 999);
	m_count_sb->setValue(1);

	m_number_cb = new QCheckBox(tr("Number the labels"), this);
	m_number_cb->setChecked(true);

	m_prefix_edit = new QLineEdit(this);
	m_prefix_edit->setObjectName(QStringLiteral("prefix_edit"));
	m_prefix_edit->setText(group_.isEmpty() ? QStringLiteral("X1:")
											: group_ + QLatin1Char(':'));
	m_prefix_edit->setToolTip(tr("Prefix of the labels, for example \"X1:\" for X1:1, X1:2..."));

	m_start_sb = new QSpinBox(this);
	m_start_sb->setObjectName(QStringLiteral("start_number_spin"));
	m_start_sb->setRange(0, 999999);
	m_start_sb->setValue(1);

	m_step_sb = new QSpinBox(this);
	m_step_sb->setRange(1, 9999);
	m_step_sb->setValue(1);

	m_digits_sb = new QSpinBox(this);
	m_digits_sb->setRange(0, 8);
	m_digits_sb->setValue(0);
	m_digits_sb->setSpecialValueText(tr("none"));

	m_preview_label = new QLabel(this);
	m_preview_label->setWordWrap(true);

	connect(m_count_sb, QOverload<int>::of(&QSpinBox::valueChanged),
			this, &NewTerminalDialog::updatePreview);
	connect(m_prefix_edit, &QLineEdit::textChanged,
			this, &NewTerminalDialog::updateFirstNumber);
	connect(m_installation_cb, &QComboBox::currentTextChanged,
			this, &NewTerminalDialog::updateFirstNumber);
	connect(m_location_cb, &QComboBox::currentTextChanged,
			this, &NewTerminalDialog::updateFirstNumber);
	connect(m_group_cb, &QComboBox::currentTextChanged,
			this, &NewTerminalDialog::updateFirstNumber);
	connect(m_number_cb, &QCheckBox::toggled, this, [this](bool on) {
		m_prefix_edit->setEnabled(on);
		m_start_sb->setEnabled(on);
		m_step_sb->setEnabled(on);
		m_digits_sb->setEnabled(on);
		updateFirstNumber();
		updatePreview();
	});
	connect(m_prefix_edit, &QLineEdit::textChanged,
			this, &NewTerminalDialog::updatePreview);
	connect(m_start_sb, QOverload<int>::of(&QSpinBox::valueChanged),
			this, &NewTerminalDialog::updatePreview);
	connect(m_step_sb, QOverload<int>::of(&QSpinBox::valueChanged),
			this, &NewTerminalDialog::updatePreview);
	connect(m_digits_sb, QOverload<int>::of(&QSpinBox::valueChanged),
			this, &NewTerminalDialog::updatePreview);

	m_properties = new TerminalNavigatorPropertiesWidget(this);
	connect(m_properties, &TerminalNavigatorPropertiesWidget::changed,
			this, &NewTerminalDialog::updatePreview);

	auto *terminal_box_ = new QGroupBox(tr("Terminal element"), this);
	auto *terminal_layout_ = new QHBoxLayout(terminal_box_);
	m_terminal_element_cb = new QComboBox(terminal_box_);
	m_terminal_element_cb->setObjectName(QStringLiteral("terminal_element_combo"));
	m_terminal_element_cb->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
	m_terminal_element_cb->setToolTip(
		tr("Terminal element used when placing terminals"));
	m_terminal_element_button = new QPushButton(tr("..."), terminal_box_);
	m_terminal_element_button->setObjectName(QStringLiteral("terminal_element_button"));
	m_terminal_element_button->setToolTip(
		tr("Choose the terminal element used when placing terminals"));
	m_terminal_element_button->setAccessibleName(
		tr("Choose the terminal element used when placing terminals"));
	terminal_layout_->addWidget(m_terminal_element_cb, 1);
	terminal_layout_->addWidget(m_terminal_element_button);
	connect(m_terminal_element_cb, QOverload<int>::of(&QComboBox::activated),
			this, &NewTerminalDialog::terminalElementActivated);
	connect(m_terminal_element_button, &QPushButton::clicked,
			this, &NewTerminalDialog::chooseTerminalElement);

	auto *place_box_ = new QGroupBox(tr("Installation and terminal group"), this);
	auto *place_layout_ = new QFormLayout(place_box_);
	place_layout_->addRow(tr("Installation :"), m_installation_cb);
	place_layout_->addRow(tr("Location :"), m_location_cb);
	place_layout_->addRow(tr("Terminal group :"), m_group_cb);

	auto *number_box_ = new QGroupBox(tr("Number and numbering"), this);
	auto *number_layout_ = new QFormLayout(number_box_);
	number_layout_->addRow(tr("Number of terminals :"), m_count_sb);
	number_layout_->addRow(QString(), m_number_cb);
	number_layout_->addRow(tr("Label prefix :"), m_prefix_edit);
	number_layout_->addRow(tr("First number :"), m_start_sb);
	number_layout_->addRow(tr("Step :"), m_step_sb);
	number_layout_->addRow(tr("Digits :"), m_digits_sb);
	number_layout_->addRow(tr("Preview :"), m_preview_label);

	auto *properties_box_ = new QGroupBox(tr("Properties"), this);
	auto *properties_layout_ = new QVBoxLayout(properties_box_);
	properties_layout_->addWidget(m_properties);

	auto *buttons_ = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel,
										  this);
	connect(buttons_, &QDialogButtonBox::accepted, this, &NewTerminalDialog::accept);
	connect(buttons_, &QDialogButtonBox::rejected, this, &QDialog::reject);

	auto *layout_ = new QVBoxLayout(this);
	layout_->addWidget(terminal_box_);
	layout_->addWidget(place_box_);
	layout_->addWidget(number_box_);
	layout_->addWidget(properties_box_);
	layout_->addWidget(buttons_);

	reloadTerminalElements();
	updateFirstNumber();
	updatePreview();
}

void NewTerminalDialog::reloadTerminalElements()
{
	const QSignalBlocker blocker_(m_terminal_element_cb);
	m_terminal_element_cb->clear();
	const bool editable_ = m_project && !m_project->isReadOnly();
	m_terminal_element_cb->setEnabled(editable_);
	m_terminal_element_button->setEnabled(editable_);
	if (!m_project) {
		return;
	}
	const auto symbols_ = TerminalNavigator::terminalElementsInProject(m_project);
	for (const ElementsLocation &location_ : symbols_) {
		QString name_ = location_.name();
		if (name_.isEmpty()) {
			name_ = location_.baseName();
		}
		const QString path_ = location_.collectionPath();
		m_terminal_element_cb->addItem(location_.icon(), name_, path_);
		m_terminal_element_cb->setItemData(
			m_terminal_element_cb->count() - 1, path_, Qt::ToolTipRole);
	}
	const ElementsLocation current_ = TerminalNavigator::terminalSymbolFor(m_project);
	const int index_ = m_terminal_element_cb->findData(current_.collectionPath());
	if (index_ >= 0) {
		m_terminal_element_cb->setCurrentIndex(index_);
	} else if (m_terminal_element_cb->count() > 0) {
		m_terminal_element_cb->setCurrentIndex(0);
	}
}

void NewTerminalDialog::terminalElementActivated(int index)
{
	if (!m_project || m_project->isReadOnly() || index < 0) {
		return;
	}
	const QString path_ = m_terminal_element_cb->itemData(index).toString();
	if (!path_.isEmpty() && path_ != m_project->terminalNavigatorElement()) {
		m_project->setTerminalNavigatorElement(path_);
	}
}

void NewTerminalDialog::chooseTerminalElement()
{
	if (TerminalNavigator::chooseTerminalElement(m_project, this)) {
		reloadTerminalElements();
	}
}

void NewTerminalDialog::updateFirstNumber()
{
	if (!m_project) {
		return;
	}
	const int next_ = TerminalNumbering::nextFreeNumber(
		m_project, m_installation_cb->currentText(),
		m_location_cb->currentText(), m_group_cb->currentText(),
		m_prefix_edit->text());
	const QSignalBlocker blocker_(m_start_sb);
	m_start_sb->setValue(next_);
	updatePreview();
}

void NewTerminalDialog::groupActivated(int index)
{
	if (!m_project) {
		return;
	}
	const auto name_ = m_group_cb->itemText(index);
	for (TerminalStrip *strip_ : m_project->terminalStrip()) {
		if (!strip_ || strip_->name() != name_) {
			continue;
		}
		m_installation_cb->setCurrentText(strip_->installation());
		m_location_cb->setCurrentText(strip_->location());
		break;
	}
}

void NewTerminalDialog::updatePreview()
{
	const int count_ = m_count_sb->value();
	const QString label_ = m_properties->apply(ElementData(), true)
			.m_informations.value(QStringLiteral("label")).toString();
	QStringList labels_;
	if (!m_number_cb->isChecked()) {
		if (label_.isEmpty()) {
			m_preview_label->setText(tr("(no label)"));
		} else {
			m_preview_label->setText(count_ > 1
									 ? tr("%1 (for all %2 terminals)").arg(label_).arg(count_)
									 : label_);
		}
		return;
	}
	const QString prefix_ = m_prefix_edit->text();
	const int steps_ = qMax(1, m_step_sb->value());
	for (int i = 0 ; i < qMin(count_, 4) ; ++i) {
		QString number_ = QString::number(m_start_sb->value() + i * steps_);
		if (m_digits_sb->value() > 0) {
			number_ = number_.rightJustified(m_digits_sb->value(), QLatin1Char('0'));
		}
		labels_ << prefix_ + number_;
	}
	if (count_ > 4) {
		labels_ << QStringLiteral("...");
	}
	m_preview_label->setText(labels_.join(QStringLiteral(", ")));
}

void NewTerminalDialog::accept()
{
	if (!m_project) {
		QDialog::reject();
		return;
	}
	m_installation = m_installation_cb->currentText().trimmed();
	m_location = m_location_cb->currentText().trimmed();
	m_group_name = m_group_cb->currentText().trimmed();

	m_existing_strip.clear();
	m_existing_strip = TerminalNumbering::stripForPlace(
		m_project, m_installation, m_location, m_group_name);

	ElementData base_data_ = m_properties->apply(ElementData(),
												 !m_number_cb->isChecked());
	const int count_ = m_count_sb->value();
	const int step_ = qMax(1, m_step_sb->value());
	QStringList labels_;
	labels_.reserve(count_);
	for (int i = 0 ; i < count_ ; ++i) {
		if (m_number_cb->isChecked()) {
			QString number_ = QString::number(m_start_sb->value() + i * step_);
			if (m_digits_sb->value() > 0) {
				number_ = number_.rightJustified(m_digits_sb->value(), QLatin1Char('0'));
			}
			labels_ << m_prefix_edit->text() + number_;
		} else {
			labels_ << base_data_.m_informations.value(QStringLiteral("label")).toString();
		}
	}

		//No label of the group may be used twice
	QSet<QString> existing_keys_;
	if (m_existing_strip) {
		for (const auto &real_ : m_existing_strip->realTerminals()) {
			if (!real_) {
				continue;
			}
			const QString label_ = real_->label().trimmed();
			if (!label_.isEmpty()) {
				existing_keys_.insert(label_.toCaseFolded());
			}
		}
	}
	QSet<QString> new_keys_;
	QString duplicate_label_;
	for (const QString &label_ : std::as_const(labels_)) {
		const QString cleaned_ = label_.trimmed();
		if (cleaned_.isEmpty()) {
			continue;
		}
		const QString key_ = cleaned_.toCaseFolded();
		if (existing_keys_.contains(key_) || new_keys_.contains(key_)) {
			duplicate_label_ = cleaned_;
			break;
		}
		new_keys_.insert(key_);
	}
	if (!duplicate_label_.isEmpty()) {
		if (m_number_cb->isChecked() && m_existing_strip) {
			const QString suggestion_ = TerminalNumbering::suggestedFreeLabel(
				m_existing_strip, m_prefix_edit->text());
			const int next_ = TerminalNumbering::nextFreeNumber(
				m_project, m_installation, m_location, m_group_name,
				m_prefix_edit->text());
			{
				const QSignalBlocker blocker_(m_start_sb);
				m_start_sb->setValue(next_);
			}
			updatePreview();
			QMessageBox::warning(
				this, tr("Duplicate terminal label"),
				tr("The label \"%1\" is already used in terminal group \"%2\". "
				   "The first number was set to the next free value (%3).")
					.arg(duplicate_label_, m_group_name, suggestion_));
		} else {
			QMessageBox::warning(
				this, tr("Duplicate terminal label"),
				tr("The label \"%1\" would be used more than once. "
				   "Change the label or enable numbering.").arg(duplicate_label_));
		}
		return;
	}

	m_terminals.clear();
	for (int i = 0 ; i < count_ ; ++i)
	{
		ElementData data_ = base_data_;
		if (m_number_cb->isChecked()) {
			data_.m_informations.addValue(QStringLiteral("label"), labels_.at(i));
		}
		m_terminals << RealTerminal::createSpare(data_);
	}
	QDialog::accept();
}
