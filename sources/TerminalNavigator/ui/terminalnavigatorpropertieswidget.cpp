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
#include "terminalnavigatorpropertieswidget.h"

#include <TerminalStrip/realterminal.h>
#include <TerminalStrip/terminalcatalog.h>
#include <TerminalStrip/terminalcolor.h>
#include <qet.h>
#include <qetinformation.h>

#include <QCheckBox>
#include <QComboBox>
#include <QCoreApplication>
#include <QFormLayout>
#include <QIcon>
#include <QLineEdit>
#include <QLocale>
#include <QRegularExpression>
#include <QSet>

#include <algorithm>

namespace
{
	double leadingNumber(const QString &text)
	{
		static const QRegularExpression re_(QStringLiteral("(\\d+(?:[.,]\\d+)?)"));
		const auto match_ = re_.match(text);
		if (!match_.hasMatch()) {
			return 0;
		}
		auto number_ = match_.captured(1);
		number_.replace(QLatin1Char(','), QLatin1Char('.'));
		return number_.toDouble();
	}

	double comboNumber(const QComboBox *combo)
	{
		if (combo->currentData().isValid()
			&& combo->currentText() == combo->itemText(combo->currentIndex())) {
			const double value_ = combo->currentData().toDouble();
			if (value_ > 0) {
				return value_;
			}
		}
		return leadingNumber(combo->currentText());
	}

	void setComboNumber(QComboBox *combo, double value, const QString &suffix)
	{
		if (value <= 0) {
			combo->setCurrentIndex(0);
			return;
		}
		const int index_ = combo->findData(value);
		if (index_ >= 0) {
			combo->setCurrentIndex(index_);
			return;
		}
		combo->setCurrentText(QLocale().toString(value, 'g', 6) + suffix);
	}

	QString colorSpec(const QComboBox *combo)
	{
		const int index_ = combo->findText(combo->currentText());
		if (index_ >= 0) {
			return combo->itemData(index_).toString();
		}
		QColor main_, stripe_;
		if (TerminalColor::parse(combo->currentText(), &main_, &stripe_)) {
			return TerminalColor::toSpec(main_, stripe_);
		}
		return combo->property("origSpec").toString();
	}

	void fillColorCombo(QComboBox *combo)
	{
		combo->addItem(QCoreApplication::translate("TerminalNavigatorPropertiesWidget",
												   "None (default)"), QString());
		for (const auto &entry_ : TerminalColor::palette()) {
			QColor main_, stripe_;
			TerminalColor::parse(TerminalColor::specOf(entry_), &main_, &stripe_);
			combo->addItem(QIcon(TerminalColor::swatch(main_, stripe_)),
						   TerminalColor::translatedName(entry_),
						   TerminalColor::specOf(entry_));
		}
	}
}

TerminalNavigatorPropertiesWidget::TerminalNavigatorPropertiesWidget(QWidget *parent) :
	QWidget(parent)
{
	m_label_edit = new QLineEdit(this);
	m_label_edit->setObjectName(QStringLiteral("label_edit"));

	m_type_cb = new QComboBox(this);
	m_type_cb->setObjectName(QStringLiteral("terminal_type"));
	for (const auto type_ : {ElementData::TTGeneric, ElementData::TTFuse,
							 ElementData::TTSectional, ElementData::TTDiode,
							 ElementData::TTGround, ElementData::TTAntiParallelDiodes,
							 ElementData::TTResistor, ElementData::TTVaristor,
							 ElementData::TTTestSocket, ElementData::TTDiodeReversed}) {
		m_type_cb->addItem(ElementData::translatedTerminalType(type_), type_);
	}

	m_function_cb = new QComboBox(this);
	m_function_cb->setObjectName(QStringLiteral("terminal_function"));
	for (const auto function_ : {ElementData::TFGeneric, ElementData::TFPhase,
								 ElementData::TFNeutral}) {
		m_function_cb->addItem(ElementData::translatedTerminalFunction(function_), function_);
	}

	m_form_cb = new QComboBox(this);
	m_form_cb->setObjectName(QStringLiteral("terminal_form"));
	for (const auto form_ : {ElementData::TFormNone, ElementData::TFormFeedThrough2,
							 ElementData::TFormFeedThrough3, ElementData::TFormFeedThrough4,
							 ElementData::TFormMultiLevel, ElementData::TFormSectionable,
							 ElementData::TFormFuse, ElementData::TFormBlock,
							 ElementData::TFormSensorActuator, ElementData::TFormPluggable}) {
		m_form_cb->addItem(ElementData::translatedTerminalForm(form_), form_);
	}

	m_led_cb = new QCheckBox(tr("LED"), this);
	m_led_cb->setObjectName(QStringLiteral("terminal_led"));

	m_color_cb = new QComboBox(this);
	m_color_cb->setEditable(true);
	m_color_cb->setObjectName(QStringLiteral("terminal_color"));
	fillColorCombo(m_color_cb);

	m_section_cb = new QComboBox(this);
	m_section_cb->setEditable(true);
	m_section_cb->setObjectName(QStringLiteral("terminal_section"));
	m_section_cb->addItem(tr("None (default)"), 0.0);
	for (const double section_ : TerminalCatalog::sections()) {
		m_section_cb->addItem(
			TerminalCatalog::sectionText(section_,
										tr("%1 mm²").arg(QLocale().toString(section_, 'g', 6))),
			section_);
	}

	m_width_cb = new QComboBox(this);
	m_width_cb->setEditable(true);
	m_width_cb->setObjectName(QStringLiteral("terminal_width"));
	m_width_cb->addItem(tr("None (default)"), 0.0);
	{
		QSet<double> widths_;
		for (const auto &entry_ : TerminalCatalog::widthEntries()) {
			widths_.insert(entry_.mm);
		}
		QList<double> sorted_;
		for (double width_ : widths_) {
			sorted_ << width_;
		}
		std::sort(sorted_.begin(), sorted_.end());
		for (double width_ : sorted_) {
			m_width_cb->addItem(tr("%1 mm").arg(QLocale().toString(width_, 'g', 6)), width_);
		}
	}

	m_catalog_cb = new QComboBox(this);
	m_catalog_cb->setObjectName(QStringLiteral("terminal_catalog_entry"));
	m_catalog_cb->addItem(tr("None (custom)"), QString());
	for (const auto &entry_ : TerminalCatalog::widthEntries()) {
		const auto label_ = QString::fromUtf8(entry_.label);
		m_catalog_cb->addItem(label_, label_);
	}
	connect(m_catalog_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, &TerminalNavigatorPropertiesWidget::catalogEntryActivated);

	m_manufacturer_cb = new QComboBox(this);
	m_manufacturer_cb->setEditable(true);
	m_manufacturer_cb->setObjectName(QStringLiteral("terminal_manufacturer"));
	m_manufacturer_cb->addItem(QString());
	for (const auto &manufacturer_ : TerminalCatalog::manufacturers()) {
		m_manufacturer_cb->addItem(manufacturer_, manufacturer_);
	}

	m_reference_edit = new QLineEdit(this);
	m_reference_edit->setObjectName(QStringLiteral("terminal_manufacturer_ref"));

	m_separator_cb = new QCheckBox(tr("Separator plate after"), this);
	m_separator_cb->setObjectName(QStringLiteral("terminal_separator"));
	m_endstop_cb = new QCheckBox(tr("End stop after"), this);
	m_endstop_cb->setObjectName(QStringLiteral("terminal_end_stop"));

	auto *layout_ = new QFormLayout(this);
	layout_->addRow(tr("Label :"), m_label_edit);
	layout_->addRow(tr("Type :"), m_type_cb);
	layout_->addRow(tr("Function :"), m_function_cb);
	layout_->addRow(tr("Form :"), m_form_cb);
	layout_->addRow(QString(), m_led_cb);
	layout_->addRow(tr("Color :"), m_color_cb);
	layout_->addRow(tr("Section :"), m_section_cb);
	layout_->addRow(tr("Width :"), m_width_cb);
	layout_->addRow(tr("Catalog product :"), m_catalog_cb);
	layout_->addRow(tr("Manufacturer :"), m_manufacturer_cb);
	layout_->addRow(tr("Reference :"), m_reference_edit);
	layout_->addRow(QString(), m_separator_cb);
	layout_->addRow(QString(), m_endstop_cb);

	connect(m_label_edit, &QLineEdit::textChanged,
			this, &TerminalNavigatorPropertiesWidget::changed);
	connect(m_type_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, &TerminalNavigatorPropertiesWidget::changed);
	connect(m_function_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, &TerminalNavigatorPropertiesWidget::changed);
	connect(m_form_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, &TerminalNavigatorPropertiesWidget::changed);
	connect(m_color_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, &TerminalNavigatorPropertiesWidget::changed);
	connect(m_catalog_cb, QOverload<int>::of(&QComboBox::currentIndexChanged),
			this, &TerminalNavigatorPropertiesWidget::changed);
}

void TerminalNavigatorPropertiesWidget::catalogEntryActivated(int index)
{
	if (m_loading) {
		return;
	}
	const auto label_ = m_catalog_cb->itemData(index).toString();
	const auto *entry_ = TerminalCatalog::entryByLabel(label_);
	if (!entry_) {
		return;
	}
	m_section_cb->setCurrentIndex(0);
	setComboNumber(m_section_cb, entry_->section, tr(" mm²"));
	setComboNumber(m_width_cb, entry_->mm, tr(" mm"));
	m_manufacturer_cb->setCurrentText(QString::fromUtf8(entry_->manufacturer));
	m_reference_edit->setText(TerminalCatalog::modelName(*entry_));
}

void TerminalNavigatorPropertiesWidget::setLabelEditable(bool editable)
{
	m_label_edit->setEnabled(editable);
}

void TerminalNavigatorPropertiesWidget::setData(const ElementData &data)
{
	m_loading = true;
	const auto &info_ = data.m_informations;
	m_label_edit->setText(info_.value(QStringLiteral("label")).toString());

	const int type_index_ = m_type_cb->findData(data.terminalType());
	m_type_cb->setCurrentIndex(type_index_ >= 0 ? type_index_ : 0);
	const int function_index_ = m_function_cb->findData(data.terminalFunction());
	m_function_cb->setCurrentIndex(function_index_ >= 0 ? function_index_ : 0);
	const int form_index_ = m_form_cb->findData(data.terminalForm());
	m_form_cb->setCurrentIndex(form_index_ >= 0 ? form_index_ : 0);
	m_led_cb->setChecked(data.terminalLed());

	setComboNumber(m_section_cb,
				   info_.value(RealTerminal::sectionInfoKey()).toDouble(), tr(" mm²"));
	setComboNumber(m_width_cb,
				   info_.value(RealTerminal::widthInfoKey()).toDouble(), tr(" mm"));

	const QString catalog_ = info_.value(RealTerminal::catalogEntryInfoKey()).toString();
	if (catalog_.isEmpty()) {
		m_catalog_cb->setCurrentIndex(0);
	} else {
		int index_ = m_catalog_cb->findData(catalog_);
		if (index_ < 0) {
			m_catalog_cb->addItem(catalog_, catalog_);
			index_ = m_catalog_cb->count() - 1;
		}
		m_catalog_cb->setCurrentIndex(index_);
	}

	m_manufacturer_cb->setCurrentText(
		info_.value(QETInformation::ELMT_MANUFACTURER).toString());
	m_reference_edit->setText(
		info_.value(QETInformation::ELMT_MANUFACTURER_REF).toString());

	const QString spec_ = info_.value(RealTerminal::colorInfoKey()).toString();
	m_color_cb->setProperty("origSpec", spec_);
	int color_index_ = m_color_cb->findData(spec_);
	if (color_index_ < 0 && !spec_.isEmpty()) {
		QColor main_, stripe_;
		if (TerminalColor::parse(spec_, &main_, &stripe_)) {
			m_color_cb->addItem(QIcon(TerminalColor::swatch(main_, stripe_)),
								spec_, spec_);
			color_index_ = m_color_cb->count() - 1;
		}
	}
	m_color_cb->setCurrentIndex(color_index_ >= 0 ? color_index_ : 0);

	m_separator_cb->setChecked(
		QET::infoFlagIsTrue(info_.value(RealTerminal::separatorInfoKey()).toString()));
	m_endstop_cb->setChecked(
		QET::infoFlagIsTrue(info_.value(RealTerminal::endStopInfoKey()).toString()));
	m_loading = false;
}

ElementData TerminalNavigatorPropertiesWidget::apply(const ElementData &base,
													 bool apply_label) const
{
	ElementData data_ = base;
	data_.m_type = ElementData::Terminal;
	data_.setTerminalType(m_type_cb->currentData().value<ElementData::TerminalType>());
	data_.setTerminalFunction(m_function_cb->currentData().value<ElementData::TerminalFunction>());
	data_.setTerminalForm(m_form_cb->currentData().value<ElementData::TerminalForm>());
	data_.setTerminalLED(m_led_cb->isChecked());

	auto &info_ = data_.m_informations;
	const auto set_info_ = [&info_](const QString &key, const QString &value) {
		if (!value.isEmpty() || info_.contains(key)) {
			info_.addValue(key, value);
		}
	};
	if (apply_label) {
		set_info_(QStringLiteral("label"), m_label_edit->text().trimmed());
	}
	set_info_(RealTerminal::colorInfoKey(), colorSpec(m_color_cb));
	const double section_ = comboNumber(m_section_cb);
	set_info_(RealTerminal::sectionInfoKey(),
			  section_ > 0 ? QString::number(section_, 'g', 6) : QString());
	const double width_ = comboNumber(m_width_cb);
	set_info_(RealTerminal::widthInfoKey(),
			  width_ > 0 ? QString::number(width_, 'g', 6) : QString());
	set_info_(RealTerminal::catalogEntryInfoKey(),
			  m_catalog_cb->currentData().toString());
	set_info_(QETInformation::ELMT_MANUFACTURER,
			  m_manufacturer_cb->currentText().trimmed());
	set_info_(QETInformation::ELMT_MANUFACTURER_REF,
			  m_reference_edit->text().trimmed());
	set_info_(RealTerminal::separatorInfoKey(),
			  m_separator_cb->isChecked() ? QStringLiteral("true") : QString());
	set_info_(RealTerminal::endStopInfoKey(),
			  m_endstop_cb->isChecked() ? QStringLiteral("true") : QString());
	return data_;
}
