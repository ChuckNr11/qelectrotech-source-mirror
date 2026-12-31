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
#ifndef PLCADDRESSING_H
#define PLCADDRESSING_H

#include "PlcModel.h"

#include <QCoreApplication>
#include <QSet>
#include <QString>
#include <QStringList>

enum class PlcAddressArea {
	Unknown,
	Input,
	Output,
	Memory,
	PeripheralInput,
	PeripheralOutput
};

enum class PlcAddressAllocationMode {
	FirstFree,
	Append
};

enum class PlcTagScope {
	Project,
	AddressOwner
};

/// One PLC address parsed into its family-neutral structured form.
struct PlcStructuredAddress
{
	bool valid = false;
	bool interpreted = false;
	QString raw;
	QString scheme_id;
	PlcAddressArea area = PlcAddressArea::Unknown;
	int byte = -1;
	int bit = 0;
	int offset_bits = -1;
	int length_bits = 0;
	QChar size_code;
};

struct PlcAddressValidation
{
	bool ok = true;
	bool interpreted = false;
	QStringList errors;
	QStringList warnings;
};

/**
	Address parsing, formatting, validation and tag helpers for the PLC
	Navigator. The first family is Siemens S7-1200/1500/ET 200 (`%I0.0`,
	`%Q0.0`, `%IW64`, `%IB0`, `%ID0`, ...). Non-parseable address text is
	kept as raw text and reported as not interpreted.
*/
class PlcAddressing
{
	Q_DECLARE_TR_FUNCTIONS(PlcAddressing)

	public:
		static constexpr const char *SiemensS7 = "siemens_s7";

		static QStringList schemeIds();
		static QString defaultSchemeId();
		static QString schemeDisplayName(const QString &scheme_id);
		static bool isSupportedScheme(const QString &scheme_id);
		static QUuid addressOwnerUuid(const PlcManager &manager,
									  const PlcDevice &device);

		static PlcTagScope tagScope();
		static void setTagScope(PlcTagScope scope);

		static bool parse(const QString &raw, const QString &scheme_id,
						  PlcStructuredAddress *address,
						  QString *error = nullptr);
		static PlcStructuredAddress parse(const QString &raw,
										  const QString &scheme_id = QString());
		static QString format(const PlcStructuredAddress &address,
							  const QString &scheme_id = QString());
		static bool fromBits(PlcAddressArea area, int offset_bits,
							 int length_bits, const QString &scheme_id,
							 PlcStructuredAddress *address,
							 QString *error = nullptr);

		static PlcAddressArea areaForChannel(const PlcChannel &channel);
		static int lengthBitsForChannel(const PlcChannel &channel);
		static int alignmentBits(int length_bits);
		static int alignOffset(int offset_bits, int length_bits);

		static PlcAddressValidation validateChannel(
				const PlcChannel &channel,
				const QString &scheme_id = QString());
		static bool applyToChannel(PlcChannel &channel,
								   const PlcStructuredAddress &address);

		static bool isValidTag(const QString &tag, QString *error = nullptr);
		static QString suggestTag(const QString &function_text,
								  const QString &fallback,
								  const QSet<QString> &used_tags);
};

#endif // PLCADDRESSING_H
