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
#include "PlcEditorDialog.h"

#include <QComboBox>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QMessageBox>
#include <QVBoxLayout>

#include <optional>

namespace {

std::optional<int> optionalInt(const QString &text, bool *ok = nullptr)
{
	const QString trimmed = text.trimmed();
	if (ok) *ok = true;
	if (trimmed.isEmpty())
		return std::nullopt;
	bool parsed = false;
	const int value = trimmed.toInt(&parsed);
	if (ok) *ok = parsed;
	return parsed ? std::optional<int>(value) : std::nullopt;
}

bool optionalNumberIsValid(const QString &text)
{
	const QString trimmed = text.trimmed();
	if (trimmed.isEmpty())
		return true;
	bool ok = false;
	trimmed.toDouble(&ok);
	return ok;
}

} // namespace

PlcEditorDialog::PlcEditorDialog(Kind kind, QWidget *parent) :
	QDialog(parent),
	m_kind(kind)
{
	setModal(true);
	setMinimumWidth(380);
	auto *layout = new QVBoxLayout(this);
	auto *form = new QFormLayout();
	layout->addLayout(form);

	switch (kind) {
		case Kind::Station:
			setWindowTitle(tr("PLC station"));
			addLine(QStringLiteral("name"), tr("Name"));
			addLine(QStringLiteral("plant"), tr("Plant"));
			addLine(QStringLiteral("location"), tr("Location"));
			addLine(QStringLiteral("higher_plant"), tr("Higher plant"));
			addLine(QStringLiteral("higher_location"), tr("Higher location"));
			addLine(QStringLiteral("comment"), tr("Comment"));
			break;
		case Kind::Device:
			setWindowTitle(tr("PLC device"));
			addLine(QStringLiteral("kind"), tr("Kind"));
			addLine(QStringLiteral("name"), tr("Name"));
			addLine(QStringLiteral("label"), tr("Label (BMK)"));
			addLine(QStringLiteral("manufacturer"), tr("Manufacturer"));
			addLine(QStringLiteral("type"), tr("Type"));
			addLine(QStringLiteral("order_number"), tr("Order number"));
			addLine(QStringLiteral("comment"), tr("Comment"));
			break;
		case Kind::Module:
			setWindowTitle(tr("PLC module"));
			addLine(QStringLiteral("name"), tr("Name"));
			addLine(QStringLiteral("label"), tr("Label (BMK)"));
			addLine(QStringLiteral("position"), tr("Position"));
			addLine(QStringLiteral("manufacturer"), tr("Manufacturer"));
			addLine(QStringLiteral("type"), tr("Type"));
			addLine(QStringLiteral("order_number"), tr("Order number"));
			addLine(QStringLiteral("comment"), tr("Comment"));
			break;
		case Kind::Channel:
			setWindowTitle(tr("PLC channel"));
			addChannelFields();
			break;
	}

		//Keep the form layout as the first layout item: fields were added to
		//it by addLine()/addChannelFields()
	Q_UNUSED(form);

	auto *buttons = new QDialogButtonBox(
				QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
	connect(buttons, &QDialogButtonBox::accepted, this, &PlcEditorDialog::accept);
	connect(buttons, &QDialogButtonBox::rejected, this, &PlcEditorDialog::reject);
	layout->addWidget(buttons);
}

void PlcEditorDialog::addLine(const QString &key, const QString &label)
{
	auto *edit = new QLineEdit(this);
	edit->setObjectName(QStringLiteral("plc_field_") + key);
	m_edits.insert(key, edit);
	auto *form = qobject_cast<QFormLayout *>(layout()->itemAt(0)->layout());
	if (form)
		form->addRow(label, edit);
}

void PlcEditorDialog::addChannelFields()
{
	addLine(QStringLiteral("number"), tr("Number"));

	auto *direction = new QComboBox(this);
	direction->setObjectName(QStringLiteral("plc_field_io_type"));
	direction->addItem(tr("Input"), QStringLiteral("input"));
	direction->addItem(tr("Output"), QStringLiteral("output"));
	direction->addItem(tr("Bidirectional"), QStringLiteral("bidirectional"));
	m_combos.insert(QStringLiteral("io_type"), direction);
	auto *signal = new QComboBox(this);
	signal->setObjectName(QStringLiteral("plc_field_signal_kind"));
	signal->addItem(tr("Digital"), QStringLiteral("digital"));
	signal->addItem(tr("Analog"), QStringLiteral("analog"));
	m_combos.insert(QStringLiteral("signal_kind"), signal);
	auto *form = qobject_cast<QFormLayout *>(layout()->itemAt(0)->layout());
	if (form) {
		form->addRow(tr("Direction"), direction);
		form->addRow(tr("Signal"), signal);
	}

	addLine(QStringLiteral("data_type"), tr("Data type"));
	addLine(QStringLiteral("address"), tr("Address"));
	addLine(QStringLiteral("address_offset"), tr("Address offset"));
	addLine(QStringLiteral("address_length"), tr("Address length"));
	addLine(QStringLiteral("tag"), tr("Tag"));
	addLine(QStringLiteral("function_text"), tr("Function text"));
	addLine(QStringLiteral("comment"), tr("Comment"));
	addLine(QStringLiteral("scale_min"), tr("Scale minimum"));
	addLine(QStringLiteral("scale_max"), tr("Scale maximum"));
	addLine(QStringLiteral("scale_offset"), tr("Scale offset"));
	addLine(QStringLiteral("scale_factor"), tr("Scale factor"));
	addLine(QStringLiteral("unit"), tr("Unit"));
	addLine(QStringLiteral("status"), tr("Status"));
}

QString PlcEditorDialog::text(const QString &key) const
{
	const QLineEdit *edit = m_edits.value(key);
	return edit ? edit->text() : QString();
}

void PlcEditorDialog::setText(const QString &key, const QString &value)
{
	if (QLineEdit *edit = m_edits.value(key))
		edit->setText(value);
}

void PlcEditorDialog::setStation(const PlcStation &station)
{
	m_station = station;
	setText(QStringLiteral("name"), station.name);
	setText(QStringLiteral("plant"), station.plant);
	setText(QStringLiteral("location"), station.location);
	setText(QStringLiteral("higher_plant"), station.higher_plant);
	setText(QStringLiteral("higher_location"), station.higher_location);
	setText(QStringLiteral("comment"), station.comment);
}

void PlcEditorDialog::setDevice(const PlcDevice &device)
{
	m_device = device;
	setText(QStringLiteral("kind"), device.kind);
	setText(QStringLiteral("name"), device.name);
	setText(QStringLiteral("label"), device.label);
	setText(QStringLiteral("manufacturer"), device.manufacturer);
	setText(QStringLiteral("type"), device.type);
	setText(QStringLiteral("order_number"), device.order_number);
	setText(QStringLiteral("comment"), device.comment);
}

void PlcEditorDialog::setModule(const PlcModule &module)
{
	m_module = module;
	setText(QStringLiteral("name"), module.name);
	setText(QStringLiteral("label"), module.label);
	setText(QStringLiteral("position"), module.position);
	setText(QStringLiteral("manufacturer"), module.manufacturer);
	setText(QStringLiteral("type"), module.type);
	setText(QStringLiteral("order_number"), module.order_number);
	setText(QStringLiteral("comment"), module.comment);
}

void PlcEditorDialog::setChannel(const PlcChannel &channel)
{
	m_channel = channel;
	setText(QStringLiteral("number"), QString::number(channel.number));
	if (QComboBox *direction = m_combos.value(QStringLiteral("io_type"))) {
		const int index = direction->findData(channel.io_type);
		if (index >= 0) direction->setCurrentIndex(index);
	}
	if (QComboBox *signal = m_combos.value(QStringLiteral("signal_kind"))) {
		const int index = signal->findData(channel.signal_kind);
		if (index >= 0) signal->setCurrentIndex(index);
	}
	setText(QStringLiteral("data_type"), channel.data_type);
	setText(QStringLiteral("address"), channel.address);
	setText(QStringLiteral("address_offset"), channel.address_offset
			? QString::number(*channel.address_offset) : QString());
	setText(QStringLiteral("address_length"), channel.address_length
			? QString::number(*channel.address_length) : QString());
	setText(QStringLiteral("tag"), channel.tag);
	setText(QStringLiteral("function_text"), channel.function_text);
	setText(QStringLiteral("comment"), channel.comment);
	setText(QStringLiteral("scale_min"), channel.scale_min);
	setText(QStringLiteral("scale_max"), channel.scale_max);
	setText(QStringLiteral("scale_offset"), channel.scale_offset);
	setText(QStringLiteral("scale_factor"), channel.scale_factor);
	setText(QStringLiteral("unit"), channel.unit);
	setText(QStringLiteral("status"), channel.status);
}

PlcStation PlcEditorDialog::station() const
{
	PlcStation station = m_station;
	station.name = text(QStringLiteral("name"));
	station.plant = text(QStringLiteral("plant"));
	station.location = text(QStringLiteral("location"));
	station.higher_plant = text(QStringLiteral("higher_plant"));
	station.higher_location = text(QStringLiteral("higher_location"));
	station.comment = text(QStringLiteral("comment"));
	return station;
}

PlcDevice PlcEditorDialog::device() const
{
	PlcDevice device = m_device;
	device.kind = text(QStringLiteral("kind"));
	device.name = text(QStringLiteral("name"));
	device.label = text(QStringLiteral("label"));
	device.manufacturer = text(QStringLiteral("manufacturer"));
	device.type = text(QStringLiteral("type"));
	device.order_number = text(QStringLiteral("order_number"));
	device.comment = text(QStringLiteral("comment"));
	return device;
}

PlcModule PlcEditorDialog::module() const
{
	PlcModule module = m_module;
	module.name = text(QStringLiteral("name"));
	module.label = text(QStringLiteral("label"));
	module.position = text(QStringLiteral("position"));
	module.manufacturer = text(QStringLiteral("manufacturer"));
	module.type = text(QStringLiteral("type"));
	module.order_number = text(QStringLiteral("order_number"));
	module.comment = text(QStringLiteral("comment"));
	return module;
}

PlcChannel PlcEditorDialog::channel() const
{
	PlcChannel channel = m_channel;
	bool ok = false;
	const std::optional<int> number =
			optionalInt(text(QStringLiteral("number")), &ok);
	if (ok && number)
		channel.number = *number;
	if (QComboBox *direction = m_combos.value(QStringLiteral("io_type")))
		channel.io_type = direction->currentData().toString();
	if (QComboBox *signal = m_combos.value(QStringLiteral("signal_kind")))
		channel.signal_kind = signal->currentData().toString();
	channel.data_type = text(QStringLiteral("data_type"));
	channel.address = text(QStringLiteral("address"));
	channel.address_offset = optionalInt(text(QStringLiteral("address_offset")));
	channel.address_length = optionalInt(text(QStringLiteral("address_length")));
	channel.tag = text(QStringLiteral("tag"));
	channel.function_text = text(QStringLiteral("function_text"));
	channel.comment = text(QStringLiteral("comment"));
	channel.scale_min = text(QStringLiteral("scale_min"));
	channel.scale_max = text(QStringLiteral("scale_max"));
	channel.scale_offset = text(QStringLiteral("scale_offset"));
	channel.scale_factor = text(QStringLiteral("scale_factor"));
	channel.unit = text(QStringLiteral("unit"));
	channel.status = text(QStringLiteral("status"));
	return channel;
}

bool PlcEditorDialog::validate(QString *error) const
{
	const auto fail = [error](const QString &message) {
		if (error) *error = message;
		return false;
	};
	if (error) error->clear();
	switch (m_kind) {
		case Kind::Station:
			if (text(QStringLiteral("name")).trimmed().isEmpty())
				return fail(tr("Please enter a station name."));
			break;
		case Kind::Device:
			if (text(QStringLiteral("kind")).trimmed().isEmpty())
				return fail(tr("Please enter a device kind."));
			if (text(QStringLiteral("name")).trimmed().isEmpty())
				return fail(tr("Please enter a device name."));
			break;
		case Kind::Module:
			if (text(QStringLiteral("name")).trimmed().isEmpty())
				return fail(tr("Please enter a module name."));
			break;
		case Kind::Channel: {
			bool ok = false;
			const std::optional<int> number =
					optionalInt(text(QStringLiteral("number")), &ok);
			if (!ok || !number || *number < 0)
				return fail(tr("Please enter a valid channel number."));
			if (text(QStringLiteral("data_type")).trimmed().isEmpty())
				return fail(tr("Please enter a data type."));
			for (const QString &key : {QStringLiteral("address_offset"),
									   QStringLiteral("address_length")}) {
				const std::optional<int> value = optionalInt(text(key), &ok);
				if (!ok || (value && *value < 0)) {
					return fail(key == QLatin1String("address_offset")
							? tr("Please enter a valid address offset.")
							: tr("Please enter a valid address length."));
				}
			}
			for (const QString &key : {QStringLiteral("scale_min"),
									   QStringLiteral("scale_max"),
									   QStringLiteral("scale_offset"),
									   QStringLiteral("scale_factor")}) {
				if (!optionalNumberIsValid(text(key)))
					return fail(tr("Please enter a valid numeric scale value."));
			}
			break;
		}
	}
	return true;
}

void PlcEditorDialog::accept()
{
	QString error;
	if (!validate(&error)) {
		QMessageBox::warning(this, windowTitle(), error);
		return;
	}
	QDialog::accept();
}
