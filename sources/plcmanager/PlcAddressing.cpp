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
#include "PlcAddressing.h"

#include <QSettings>

namespace {

bool setError(QString *error, const QString &message)
{
	if (error)
		*error = message;
	return false;
}

QString areaPrefix(PlcAddressArea area)
{
	switch (area) {
		case PlcAddressArea::Input: return QStringLiteral("I");
		case PlcAddressArea::Output: return QStringLiteral("Q");
		case PlcAddressArea::Memory: return QStringLiteral("M");
		case PlcAddressArea::PeripheralInput: return QStringLiteral("PI");
		case PlcAddressArea::PeripheralOutput: return QStringLiteral("PQ");
		case PlcAddressArea::Unknown: break;
	}
	return QString();
}

QString areaName(PlcAddressArea area)
{
	if (area == PlcAddressArea::PeripheralInput)
		return QStringLiteral("PI");
	if (area == PlcAddressArea::PeripheralOutput)
		return QStringLiteral("PQ");
	return areaPrefix(area);
}

int explicitDataTypeBits(const QString &data_type)
{
	const QString type = data_type.trimmed().toLower();
	if (type == QLatin1String("bool") || type == QLatin1String("bit")
			|| type == QLatin1String("boolean"))
		return 1;
	if (type == QLatin1String("byte") || type == QLatin1String("sint")
			|| type == QLatin1String("usint") || type == QLatin1String("char"))
		return 8;
	if (type == QLatin1String("int") || type == QLatin1String("word")
			|| type == QLatin1String("uint") || type == QLatin1String("int16")
			|| type == QLatin1String("uint16"))
		return 16;
	if (type == QLatin1String("dint") || type == QLatin1String("dword")
			|| type == QLatin1String("udint") || type == QLatin1String("real")
			|| type == QLatin1String("float") || type == QLatin1String("int32")
			|| type == QLatin1String("uint32") || type == QLatin1String("time"))
		return 32;
	return 0;
}

bool parseDigits(const QString &text, int *position, int *value)
{
	const int start = *position;
	int number = 0;
	bool any = false;
	while (*position < text.size() && text.at(*position).isDigit()) {
		number = number * 10 + text.at(*position).digitValue();
		++(*position);
		any = true;
	}
	if (!any || *position == start)
		return false;
	if (value)
		*value = number;
	return true;
}

QString cleanedTagPart(const QString &text)
{
	QString result;
	bool last_underscore = false;
	for (const QChar character : text.trimmed()) {
		if (character.isLetterOrNumber()) {
			result += character;
			last_underscore = false;
		} else if (!last_underscore) {
			result += QLatin1Char('_');
			last_underscore = true;
		}
	}
	while (result.startsWith(QLatin1Char('_')))
		result.remove(0, 1);
	while (result.endsWith(QLatin1Char('_')))
		result.chop(1);
	return result;
}

} // namespace

QStringList PlcAddressing::schemeIds()
{
	return {QStringLiteral("siemens_s7"),
			QStringLiteral("iec_61131"),
			QStringLiteral("beckhoff_twincat"),
			QStringLiteral("rockwell_logix")};
}

QString PlcAddressing::defaultSchemeId()
{
	const QString configured = QSettings().value(
				QStringLiteral("plc_navigator/default_address_scheme")).toString().trimmed();
	if (!configured.isEmpty() && isSupportedScheme(configured))
		return configured;
	return QString::fromLatin1(SiemensS7);
}

QString PlcAddressing::schemeDisplayName(const QString &scheme_id)
{
	const QString id = scheme_id.trimmed().isEmpty()
			? defaultSchemeId() : scheme_id.trimmed();
	if (id == QLatin1String("siemens_s7"))
		return tr("Siemens S7");
	if (id == QLatin1String("iec_61131"))
		return tr("IEC 61131-3");
	if (id == QLatin1String("beckhoff_twincat"))
		return tr("Beckhoff TwinCAT");
	if (id == QLatin1String("rockwell_logix"))
		return tr("Rockwell Logix");
	return id;
}

bool PlcAddressing::isSupportedScheme(const QString &scheme_id)
{
	const QString id = scheme_id.trimmed().isEmpty()
			? defaultSchemeId() : scheme_id.trimmed();
	return schemeIds().contains(id);
}

QUuid PlcAddressing::addressOwnerUuid(const PlcManager &manager,
									  const PlcDevice &device)
{
	if (!device.address_owner_uuid.isNull()
			&& manager.device(device.address_owner_uuid))
		return device.address_owner_uuid;
	return device.uuid;
}

PlcTagScope PlcAddressing::tagScope()
{
	const QString value = QSettings().value(
				QStringLiteral("plc_navigator/tag_scope"),
				QStringLiteral("address_owner")).toString();
	return value == QLatin1String("project")
			? PlcTagScope::Project : PlcTagScope::AddressOwner;
}

void PlcAddressing::setTagScope(PlcTagScope scope)
{
	QSettings settings;
	settings.setValue(QStringLiteral("plc_navigator/tag_scope"),
					  scope == PlcTagScope::Project
					  ? QStringLiteral("project")
					  : QStringLiteral("address_owner"));
	settings.sync();
}

bool PlcAddressing::parse(const QString &raw, const QString &scheme_id,
						  PlcStructuredAddress *address, QString *error)
{
	if (error)
		error->clear();
	if (!address)
		return setError(error, tr("No address result."));
	PlcStructuredAddress result;
	result.raw = raw.trimmed();
	result.scheme_id = scheme_id.trimmed().isEmpty()
			? defaultSchemeId() : scheme_id.trimmed();
	result.interpreted = false;
	if (!isSupportedScheme(result.scheme_id))
		return setError(error, tr("Unknown address scheme '%1'.")
						.arg(result.scheme_id));

	if (result.scheme_id == QLatin1String("rockwell_logix")) {
		QString text = result.raw;
		if (text.contains(QLatin1Char(' ')) || text.contains(QLatin1Char('\t')))
			return setError(error, tr("Address contains whitespace."));
		const QStringList parts = text.split(QLatin1Char(':'));
		if (parts.size() != 3
				|| parts.at(0).compare(QStringLiteral("Local"),
									 Qt::CaseInsensitive) != 0)
			return setError(error, tr("Address '%1' is not a Local:slot:I.Data "
								  "address.").arg(result.raw));
		bool ok = false;
		const int slot = parts.at(1).toInt(&ok);
		if (!ok || slot < 0)
			return setError(error, tr("Address '%1' has no valid slot.")
							.arg(result.raw));
		const QStringList payload = parts.at(2).split(QLatin1Char('.'));
		if (payload.size() < 2 || payload.size() > 3
				|| payload.at(1).compare(QStringLiteral("Data"),
										 Qt::CaseInsensitive) != 0)
			return setError(error, tr("Address '%1' has no Data part.")
							.arg(result.raw));
		const QString area = payload.at(0).toUpper();
		if (area == QLatin1String("I"))
			result.area = PlcAddressArea::Input;
		else if (area == QLatin1String("O"))
			result.area = PlcAddressArea::Output;
		else
			return setError(error, tr("Address '%1' has no I/O area.")
							.arg(result.raw));
		if (payload.size() == 2) {
			result.valid = true;
			result.interpreted = true;
			result.byte = slot;
			result.bit = 32;
			result.offset_bits = slot * 32;
			result.length_bits = 32;
			result.size_code = QLatin1Char('D');
		} else {
			bool bit_ok = false;
			const int bit = payload.at(2).toInt(&bit_ok);
			if (!bit_ok || bit < 0 || bit > 31)
				return setError(error, tr("Address '%1' has no valid bit 0 to 31.")
								.arg(result.raw));
			result.valid = true;
			result.interpreted = true;
			result.byte = slot;
			result.bit = bit;
			result.offset_bits = slot * 32 + bit;
			result.length_bits = 1;
			result.size_code = QLatin1Char('X');
		}
		result.raw = result.raw;
		if (address)
			*address = result;
		return true;
	}

	QString text = result.raw;
	if (text.isEmpty())
		return setError(error, tr("Address is empty."));
	if (text.startsWith(QLatin1Char('%')))
		text.remove(0, 1);
	if (text.isEmpty())
		return setError(error, tr("Address is empty."));
	if (text.contains(QLatin1Char(' ')) || text.contains(QLatin1Char('\t')))
		return setError(error, tr("Address contains whitespace."));
	const bool iec = result.scheme_id == QLatin1String("iec_61131");
	const bool allow_peripheral =
			result.scheme_id == QLatin1String("siemens_s7");
	const QString upper = text.toUpper();
	int position = 0;
	if (upper.startsWith(QLatin1String("PI"))) {
		if (!allow_peripheral)
			return setError(error, tr("Address '%1' has an unsupported area.")
							.arg(result.raw));
		result.area = PlcAddressArea::PeripheralInput;
		position = 2;
	} else if (upper.startsWith(QLatin1String("PQ"))) {
		if (!allow_peripheral)
			return setError(error, tr("Address '%1' has an unsupported area.")
							.arg(result.raw));
		result.area = PlcAddressArea::PeripheralOutput;
		position = 2;
	} else if (upper.startsWith(QLatin1Char('I'))
			   || upper.startsWith(QLatin1Char('E'))) {
		result.area = PlcAddressArea::Input;
		position = 1;
	} else if (upper.startsWith(QLatin1Char('Q'))
			   || upper.startsWith(QLatin1Char('A'))) {
		result.area = PlcAddressArea::Output;
		position = 1;
	} else if (upper.startsWith(QLatin1Char('M'))) {
		result.area = PlcAddressArea::Memory;
		position = 1;
	} else {
		return setError(error, tr("Address '%1' has no known area.")
						.arg(result.raw));
	}
	if (position >= upper.size())
		return setError(error, tr("Address '%1' is incomplete.").arg(result.raw));

	QChar size_code;
	if (upper.at(position) == QLatin1Char('X')
			|| upper.at(position) == QLatin1Char('B')
			|| upper.at(position) == QLatin1Char('W')
			|| upper.at(position) == QLatin1Char('D')) {
		size_code = upper.at(position);
		++position;
	}
	const bool peripheral = result.area == PlcAddressArea::PeripheralInput
			|| result.area == PlcAddressArea::PeripheralOutput;
	const bool bit_addressing = size_code.isNull() || size_code == QLatin1Char('X');
	if (peripheral && bit_addressing)
		return setError(error, tr("Peripheral address '%1' needs B, W or D.")
						.arg(result.raw));

	int byte = -1;
	int bit = 0;
	int length_bits = 0;
	if (bit_addressing) {
		if (!parseDigits(upper, &position, &byte))
			return setError(error, tr("Address '%1' has no byte number.")
							.arg(result.raw));
		if (position >= upper.size() || upper.at(position) != QLatin1Char('.'))
			return setError(error, tr("Bit address '%1' needs a .bit part.")
							.arg(result.raw));
		++position;
		if (!parseDigits(upper, &position, &bit))
			return setError(error, tr("Bit address '%1' has no bit number.")
							.arg(result.raw));
		if (bit < 0 || bit > 7)
			return setError(error, tr("Bit number in '%1' must be 0 to 7.")
							.arg(result.raw));
		if (position != upper.size())
			return setError(error, tr("Address '%1' has trailing characters.")
							.arg(result.raw));
		length_bits = 1;
		size_code = QLatin1Char('X');
	} else {
		if (!parseDigits(upper, &position, &byte))
			return setError(error, tr("Address '%1' has no byte number.")
							.arg(result.raw));
		if (position != upper.size())
			return setError(error, tr("Address '%1' has trailing characters.")
							.arg(result.raw));
		if (byte < 0)
			return setError(error, tr("Byte number must not be negative."));
		if (size_code == QLatin1Char('B'))
			length_bits = 8;
		else if (size_code == QLatin1Char('W'))
			length_bits = 16;
		else
			length_bits = 32;
		const int alignment = alignmentBits(length_bits);
		if ((byte * 8) % alignment != 0)
			return setError(error, tr("Address '%1' is not aligned for %2 bits.")
							.arg(result.raw).arg(length_bits));
		bit = 0;
	}
	if (iec && size_code == QLatin1Char('X'))
		result.size_code = QLatin1Char('X');
	else
		result.size_code = size_code;
	result.valid = true;
	result.interpreted = true;
	result.byte = byte;
	result.bit = bit;
	result.offset_bits = byte * 8 + bit;
	result.length_bits = length_bits;
	if (address)
		*address = result;
	return true;
}

PlcStructuredAddress PlcAddressing::parse(const QString &raw,
										  const QString &scheme_id)
{
	PlcStructuredAddress result;
	parse(raw, scheme_id, &result, nullptr);
	return result;
}

QString PlcAddressing::format(const PlcStructuredAddress &address,
							  const QString &scheme_id)
{
	if (!address.valid && (address.offset_bits < 0 || address.length_bits <= 0))
		return address.raw;
	const QString id = scheme_id.trimmed().isEmpty()
			? (address.scheme_id.isEmpty() ? defaultSchemeId()
										   : address.scheme_id)
			: scheme_id.trimmed();
	if (!isSupportedScheme(id))
		return QString();
	if (id == QLatin1String("rockwell_logix")) {
		if (address.offset_bits < 0
				|| (address.length_bits != 1 && address.length_bits != 32))
			return QString();
		const QString area = address.area == PlcAddressArea::Input
				? QStringLiteral("I")
				: address.area == PlcAddressArea::Output
				  ? QStringLiteral("O") : QString();
		if (area.isEmpty())
			return QString();
		const int slot = address.offset_bits / 32;
		const int bit = address.offset_bits % 32;
		QString text = QStringLiteral("Local:%1:%2.Data").arg(slot).arg(area);
		if (address.length_bits == 1)
			text += QLatin1Char('.') + QString::number(bit);
		return text;
	}
	const QString prefix = areaPrefix(address.area);
	if (prefix.isEmpty() || address.offset_bits < 0)
		return QString();
	const int byte = address.offset_bits / 8;
	const int bit = address.offset_bits % 8;
	const bool iec = id == QLatin1String("iec_61131");
	QString suffix;
	switch (address.length_bits) {
		case 1:
			suffix = (iec ? QStringLiteral("X") : QString())
					+ QString::number(byte) + QLatin1Char('.') + QString::number(bit);
			break;
		case 8: suffix = QStringLiteral("B") + QString::number(byte); break;
		case 16: suffix = QStringLiteral("W") + QString::number(byte); break;
		case 32: suffix = QStringLiteral("D") + QString::number(byte); break;
		default: return QString();
	}
	return QLatin1Char('%') + prefix + suffix;
}

bool PlcAddressing::fromBits(PlcAddressArea area, int offset_bits,
							 int length_bits, const QString &scheme_id,
							 PlcStructuredAddress *address, QString *error)
{
	if (error)
		error->clear();
	if (!address)
		return setError(error, tr("No address result."));
	const QString id = scheme_id.trimmed().isEmpty()
			? defaultSchemeId() : scheme_id.trimmed();
	if (!isSupportedScheme(id))
		return setError(error, tr("Unknown address scheme '%1'.").arg(id));
	if (area == PlcAddressArea::Unknown)
		return setError(error, tr("Address area is unknown."));
	if (offset_bits < 0)
		return setError(error, tr("Byte offset must not be negative."));
	if (id == QLatin1String("rockwell_logix")) {
		if (length_bits != 1 && length_bits != 32)
			return setError(error, tr("Unsupported address width %1 bits.")
							.arg(length_bits));
		if (length_bits == 32 && offset_bits % 32 != 0)
			return setError(error, tr("Address offset %1 is not aligned for 32 bits.")
							.arg(offset_bits));
		PlcStructuredAddress result;
		result.valid = true;
		result.interpreted = true;
		result.scheme_id = id;
		result.area = area;
		result.offset_bits = offset_bits;
		result.length_bits = length_bits;
		result.byte = offset_bits / 32;
		result.bit = length_bits == 1 ? offset_bits % 32 : 0;
		result.size_code = length_bits == 1 ? QLatin1Char('X') : QLatin1Char('D');
		result.raw = format(result, id);
		if (result.raw.isEmpty())
			return setError(error, tr("Address cannot be formatted."));
		if (address)
			*address = result;
		return true;
	}
	if (length_bits != 1 && length_bits != 8
			&& length_bits != 16 && length_bits != 32)
		return setError(error, tr("Unsupported address width %1 bits.")
						.arg(length_bits));
	const int alignment = alignmentBits(length_bits);
	if (offset_bits % alignment != 0)
		return setError(error, tr("Address offset %1 is not aligned for %2 bits.")
						.arg(offset_bits).arg(length_bits));
	PlcStructuredAddress result;
	result.valid = true;
	result.interpreted = true;
	result.scheme_id = id;
	result.area = area;
	result.offset_bits = offset_bits;
	result.length_bits = length_bits;
	result.byte = offset_bits / 8;
	result.bit = length_bits == 1 ? offset_bits % 8 : 0;
	result.size_code = length_bits == 1 ? QLatin1Char('X')
			: length_bits == 8 ? QLatin1Char('B')
			: length_bits == 16 ? QLatin1Char('W') : QLatin1Char('D');
	result.raw = format(result, id);
	if (result.raw.isEmpty())
		return setError(error, tr("Address cannot be formatted."));
	if (address)
		*address = result;
	return true;
}

PlcAddressArea PlcAddressing::areaForChannel(const PlcChannel &channel)
{
	const QString io = channel.io_type.trimmed().toLower();
	if (io == QLatin1String("input") || io == QLatin1String("in")
			|| io == QLatin1String("di") || io == QLatin1String("ai"))
		return PlcAddressArea::Input;
	if (io == QLatin1String("output") || io == QLatin1String("out")
			|| io == QLatin1String("do") || io == QLatin1String("ao"))
		return PlcAddressArea::Output;
	if (io == QLatin1String("memory") || io == QLatin1String("mem"))
		return PlcAddressArea::Memory;
	return PlcAddressArea::Unknown;
}

int PlcAddressing::lengthBitsForChannel(const PlcChannel &channel)
{
	const int type_bits = explicitDataTypeBits(channel.data_type);
	if (type_bits > 0)
		return type_bits;
	if (channel.address_length && *channel.address_length > 0)
		return *channel.address_length;
	if (channel.signal_kind.trimmed().compare(
				QStringLiteral("analog"), Qt::CaseInsensitive) == 0)
		return 16;
	return 1;
}

int PlcAddressing::alignmentBits(int length_bits)
{
	if (length_bits <= 1)
		return 1;
	if (length_bits <= 8)
		return 8;
	if (length_bits <= 16)
		return 16;
	return 32;
}

int PlcAddressing::alignOffset(int offset_bits, int length_bits)
{
	const int alignment = alignmentBits(length_bits);
	if (alignment <= 1)
		return qMax(0, offset_bits);
	return ((qMax(0, offset_bits) + alignment - 1) / alignment) * alignment;
}

PlcAddressValidation PlcAddressing::validateChannel(
		const PlcChannel &channel, const QString &scheme_id)
{
	PlcAddressValidation result;
	const QString id = scheme_id.trimmed().isEmpty()
			? defaultSchemeId() : scheme_id.trimmed();
	if (!isSupportedScheme(id)) {
		result.ok = false;
		result.errors << tr("Unknown address scheme '%1'.").arg(id);
		return result;
	}
	const QString raw = channel.address.trimmed();
	if (raw.isEmpty()) {
		result.ok = false;
		result.errors << tr("Address is missing.");
		return result;
	}
	QString parse_error;
	PlcStructuredAddress parsed;
	if (!parse(raw, id, &parsed, &parse_error)) {
		result.ok = true;
		result.interpreted = false;
		result.warnings << tr("Address '%1' is not interpreted: %2")
						   .arg(raw, parse_error);
		return result;
	}
	result.interpreted = true;
	if (channel.address_offset && *channel.address_offset != parsed.offset_bits) {
		result.ok = false;
		result.errors << tr("Address offset %1 does not match %2.")
						 .arg(*channel.address_offset)
						 .arg(parsed.offset_bits);
	}
	if (channel.address_length && *channel.address_length != parsed.length_bits) {
		result.ok = false;
		result.errors << tr("Address length %1 does not match %2 bits.")
						 .arg(*channel.address_length)
						 .arg(parsed.length_bits);
	}
	const PlcAddressArea expected_area = areaForChannel(channel);
	if (expected_area != PlcAddressArea::Unknown
			&& expected_area != parsed.area) {
		result.ok = false;
		result.errors << tr("Channel direction %1 does not match address area %2.")
						 .arg(channel.io_type, areaName(parsed.area));
	}
	const int type_bits = explicitDataTypeBits(channel.data_type);
	if (type_bits > 0 && type_bits != parsed.length_bits) {
		result.ok = false;
		result.errors << tr("Data type %1 needs %2 bits, address has %3.")
						 .arg(channel.data_type).arg(type_bits)
						 .arg(parsed.length_bits);
	}
	return result;
}

bool PlcAddressing::applyToChannel(PlcChannel &channel,
								   const PlcStructuredAddress &address)
{
	if (!address.valid || !address.interpreted)
		return false;
	const QString formatted = format(address);
	if (formatted.isEmpty())
		return false;
	channel.address = formatted;
	channel.address_offset = address.offset_bits;
	channel.address_length = address.length_bits;
	return true;
}

bool PlcAddressing::isValidTag(const QString &tag, QString *error)
{
	if (error)
		error->clear();
	const QString trimmed = tag.trimmed();
	if (trimmed.isEmpty())
		return setError(error, tr("Tag is empty."));
	if (trimmed != tag)
		return setError(error, tr("Tag must not start or end with whitespace."));
	const QChar first = trimmed.at(0);
	if (!(first.isLetter() || first == QLatin1Char('_')))
		return setError(error, tr("Tag must start with a letter or underscore."));
	for (const QChar character : trimmed) {
		if (!(character.isLetterOrNumber() || character == QLatin1Char('_')))
			return setError(error, tr("Tag contains invalid character '%1'.")
							.arg(character));
	}
	return true;
}

QString PlcAddressing::suggestTag(const QString &function_text,
								  const QString &fallback,
								  const QSet<QString> &used_tags)
{
	QString base = cleanedTagPart(function_text);
	if (base.isEmpty())
		base = cleanedTagPart(fallback);
	if (base.isEmpty())
		base = QStringLiteral("Tag");
	if (base.at(0).isDigit())
		base.prepend(QStringLiteral("T_"));
	QSet<QString> folded;
	for (const QString &tag : used_tags)
		folded.insert(tag.toCaseFolded());
	QString candidate = base;
	int suffix = 2;
	while (folded.contains(candidate.toCaseFolded()))
		candidate = base + QLatin1Char('_') + QString::number(suffix++);
	return candidate;
}
