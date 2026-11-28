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
#ifndef ELEMENTDATA_H
#define ELEMENTDATA_H

#include "propertiesinterface.h"
#include <diagramcontext.h>
#include <NameList/nameslist.h>

#include <QStringList>
#include <QVector>
#include <QFont>

/**
 * @brief The ElementData class
 * WARNING
 * This class inherit from PropertiesInterface but
 * only fromXml is actually reimplemented.
 */
class ElementData : public PropertiesInterface
{
		Q_GADGET

	public:
		enum Type {
			Simple         = 1,
			NextReport     = 2,
			PreviousReport = 4,
			AllReport      = 6,
			Master         = 8,
			Slave          = 16,
			Terminal       = 32,
			Thumbnail      = 64,
			ConductorDefinition = 128,
			Junction       = 256};
		Q_ENUM(Type)
		Q_DECLARE_FLAGS(Types, Type)

		enum MasterType {
			Coil,
			Protection,
			Commutator,
			PLC
		};
		Q_ENUM(MasterType)

		enum SlaveType {
			SSimple,
			Power,
			DelayOn,
			DelayOff,
			delayOnOff,
			PLCSlave
		};
		Q_ENUM(SlaveType)

		enum SlaveState {
			NO,
			NC,
			SW,
			Other
		};
		Q_ENUM(SlaveState)

		enum PlcIOType {
			EntreeDigitale,
			SortieDigitale,
			EntreeAnalogique,
			SortieAnalogique,
			EntreeUniverselle,
			SortieUniverselle
		};
		Q_ENUM(PlcIOType)

		/**
		 * @brief The PlcDisplayMode enum
		 * How a PLC master's IO table is drawn on the sheet: the
		 * well known table, a module box with the terminals on its
		 * sides, or a one-line rack overview. Symbols written before
		 * the choice existed are drawn as the table they always were.
		 */
		enum PlcDisplayMode {
			PlcDisplayTable,
			PlcDisplayBox,
			PlcDisplayRack
		};
		Q_ENUM(PlcDisplayMode)

		/**
		 * @brief The PlcIO struct
		 * Represents a single IO entry in a PLC master element.
		 */
		struct PlcIO {
			PlcIOType type = EntreeDigitale;
			QString address;          ///< e.g. "1.0", "1.1"
			QString functionText;     ///< e.g. "Motor K1"
			QString comment;          ///< Optional comment
			QString crossRef;         ///< Auto-filled: slave reference
			int terminalCount = 1;    ///< Number of terminals for this IO (1-4)
			QStringList terminals;    ///< Terminal values T1, T2, ... (size = terminalCount)
			int moduleIndex = -1;     ///< Rack module this IO belongs to (-1 = none)
			QString side;             ///< "left"/"right" terminal side in the box, empty = by type
			bool hidden = false;      ///< Unused channel: kept in data, left out of the drawing

			/**
			 * @brief Return terminal labels, generating defaults (T1, T2...) if empty
			 */
			QStringList effectiveTerminals() const {
				if (!terminals.isEmpty())
					return terminals;
				int count = qMax(terminalCount, 1);
				QStringList defaults;
				for (int i = 0; i < count && i < 4; ++i)
					defaults << QStringLiteral("T%1").arg(i + 1);
				return defaults;
			}

			bool operator==(const PlcIO &other) const {
				return type == other.type
					&& address == other.address
					&& functionText == other.functionText
					&& comment == other.comment
					&& crossRef == other.crossRef
					&& terminalCount == other.terminalCount
					&& terminals == other.terminals
					&& moduleIndex == other.moduleIndex
					&& side == other.side
					&& hidden == other.hidden;
			}
			bool operator!=(const PlcIO &other) const {
				return !(*this == other);
			}
		};

		/**
		 * @brief The PlcBoxTerminalMark enum
		 * What is drawn on the module box' border where a channel's
		 * terminal sits. The stub of a symbol written before the
		 * choice existed is what "none" draws.
		 */
		enum PlcBoxTerminalMark {
			BoxMarkNone,
			BoxMarkCircle,
			BoxMarkSquare
		};
		Q_ENUM(PlcBoxTerminalMark)

		/**
		 * @brief The PlcBoxChannelMark enum
		 * The little contact mark a channel can carry beside its
		 * terminal, as some overviews draw them.
		 */
		enum PlcBoxChannelMark {
			BoxChannelMarkNone,
			BoxChannelMarkContact
		};
		Q_ENUM(PlcBoxChannelMark)

		/**
		 * @brief The PlcSupplyRow struct
		 * One supply terminal of the module box (L+, M, PE...): its
		 * terminal designation, its text and the reference it is fed
		 * from, on the side of the box it sits on.
		 */
		struct PlcSupplyRow {
			QString terminal;         ///< e.g. "X10:1"
			QString text;             ///< e.g. "L+"
			QString crossRef;         ///< e.g. "/62.3" where it comes from
			QString side;             ///< "left"/"right", empty = left

			bool operator==(const PlcSupplyRow &other) const {
				return terminal == other.terminal
					&& text == other.text
					&& crossRef == other.crossRef
					&& side == other.side;
			}
			bool operator!=(const PlcSupplyRow &other) const {
				return !(*this == other);
			}
		};

		/**
		 * @brief The PlcBoxSettings struct
		 * Layout of the module box display: a frame with one row per
		 * visible IO and the terminal stubs on its sides. An empty
		 * template falls back to the built-in one.
		 */
		struct PlcBoxSettings {
			qreal width = 120.0;          ///< Box width in mm
			qreal headerHeight = 10.0;    ///< Title band height in mm
			bool showSupplyRow = true;    ///< A supply row (L+, M, FE) under the IO rows
			bool splitSides = true;       ///< Inputs get their terminal left, outputs right
			QString titleTemplate;        ///< Box title, e.g. "%module"; empty = "%module"
			QString rowTemplate;          ///< One row's text; empty = "%label %address %function"
			QString supplyLabel;          ///< Supply row's text; empty = the built-in one
			QString leftOuterTemplate;    ///< Text left of the box; "|" splits edge block | border block
			QString leftInnerTemplate;    ///< Text right of the left border; empty = rowTemplate
			QString rightInnerTemplate;   ///< Text left of the right border; empty = rowTemplate
			QString rightOuterTemplate;   ///< Text right of the box; "|" splits edge block | border block
			qreal outerZoneWidth = 60.0;  ///< Width of the outer text zones in mm
			QString footerTemplate;       ///< Footer band text, e.g. an order number
			int columnsPerSide = 1;       ///< Channel columns per side (1-2)
			PlcBoxTerminalMark terminalMark = BoxMarkNone;   ///< Mark on the border per channel
			PlcBoxChannelMark channelMark = BoxChannelMarkNone; ///< Contact mark per channel
			QVector<PlcSupplyRow> supply_rows;  ///< Supply terminals; empty = the single supply row

			bool operator==(const PlcBoxSettings &other) const {
				return qFuzzyCompare(width, other.width)
					&& qFuzzyCompare(headerHeight, other.headerHeight)
					&& showSupplyRow == other.showSupplyRow
					&& splitSides == other.splitSides
					&& titleTemplate == other.titleTemplate
					&& rowTemplate == other.rowTemplate
					&& supplyLabel == other.supplyLabel
					&& leftOuterTemplate == other.leftOuterTemplate
					&& leftInnerTemplate == other.leftInnerTemplate
					&& rightInnerTemplate == other.rightInnerTemplate
					&& rightOuterTemplate == other.rightOuterTemplate
					&& qFuzzyCompare(outerZoneWidth, other.outerZoneWidth)
					&& footerTemplate == other.footerTemplate
					&& columnsPerSide == other.columnsPerSide
					&& terminalMark == other.terminalMark
					&& channelMark == other.channelMark
					&& supply_rows == other.supply_rows;
			}
			bool operator!=(const PlcBoxSettings &other) const {
				return !(*this == other);
			}
		};

		/**
		 * @brief The PlcRackSettings struct
		 * Layout of the one-line rack overview: one plate per module,
		 * grouped by the IO rows' moduleIndex.
		 */
		struct PlcRackSettings {
			qreal slotWidth = 30.0;       ///< Width of one module plate in mm
			qreal slotHeight = 45.0;      ///< Height of one module plate in mm
			bool showAddressRange = true; ///< Address range under the plate's text
			QString titleTemplate;        ///< Rack title; empty = "%module"
			QString plateTemplate;        ///< One plate's text; empty = "%module"

			bool operator==(const PlcRackSettings &other) const {
				return qFuzzyCompare(slotWidth, other.slotWidth)
					&& qFuzzyCompare(slotHeight, other.slotHeight)
					&& showAddressRange == other.showAddressRange
					&& titleTemplate == other.titleTemplate
					&& plateTemplate == other.plateTemplate;
			}
			bool operator!=(const PlcRackSettings &other) const {
				return !(*this == other);
			}
		};

		/**
		 * @brief The PlcMasterData struct
		 * Stores all PLC master configuration: IO table, display settings, column visibility.
		 * All data is stored in the .elmt file for easy sharing between users.
		 */
		struct PlcMasterData {
			QVector<PlcIO> ios;                     ///< All IO entries
			QList<int> breakPositions;              ///< Up to 4 break positions (IO index after which to break, 0 = disabled)
			QMap<int, qreal> colWidths;             ///< Column widths (key: column index)
			qreal rowHeight = 8.0;                  ///< Row height in mm
			QMap<int, bool> colVisible;             ///< Column visibility (key: column index)
			QFont headerFont;                       ///< Font for column headers
			QFont cellFont;                         ///< Font for cell content
			QStringList columnNames;                ///< Custom column header names
			QList<int> columnOrder;                 ///< Column display order (logical indices)
			bool showHeaders = true;                ///< Show column headers on sheet
			PlcDisplayMode displayMode = PlcDisplayTable; ///< How the IO table is drawn
			PlcBoxSettings box_settings;            ///< Layout of the module box display
			PlcRackSettings rack_settings;          ///< Layout of the rack overview display
			QMap<int, QString> moduleLabels;        ///< Module names for box/rack (key: moduleIndex)

			PlcMasterData() {
				headerFont.setFamily(QString());
				cellFont.setFamily(QString());
			}

			bool operator==(const PlcMasterData &other) const {
				return ios == other.ios
					&& breakPositions == other.breakPositions
					&& colWidths == other.colWidths
					&& qFuzzyCompare(rowHeight, other.rowHeight)
					&& colVisible == other.colVisible
					&& headerFont == other.headerFont
					&& cellFont == other.cellFont
					&& columnNames == other.columnNames
					&& columnOrder == other.columnOrder
					&& showHeaders == other.showHeaders
					&& displayMode == other.displayMode
					&& box_settings == other.box_settings
					&& rack_settings == other.rack_settings
					&& moduleLabels == other.moduleLabels;
			}
			bool operator!=(const PlcMasterData &other) const {
				return !(*this == other);
			}
		};

		/**
		 * @brief The XRefDisplay struct
		 * How the cross reference of one master is shown, when it differs
		 * from the project's setting for that kind of master. Nothing is
		 * saved while enabled is false.
		 */
		struct XRefDisplay {
			enum Position { UnderLabel, BelowSymbol, Footer, Manual };

			bool enabled = false;
			bool contacts = false;      ///< contact symbols instead of a cross
			Position position = UnderLabel;
			qreal width = 0.5;          ///< line thickness, in drawing units
			qreal gap = 10;             ///< below the symbol, in drawing units
			QPointF manual;             ///< top left corner, from the symbol's origin, so it follows the symbol
			bool showUnlinked = false;  ///< also the contacts nothing is linked to

			bool operator==(const XRefDisplay &other) const {
				return enabled == other.enabled
					&& (!enabled
						|| (contacts == other.contacts
							&& position == other.position
							&& qFuzzyCompare(width, other.width)
							&& qFuzzyCompare(gap, other.gap)
							&& manual == other.manual
							&& showUnlinked == other.showUnlinked));
			}
			bool operator!=(const XRefDisplay &other) const {
				return !(*this == other);
			}
		};

		static QString plcIOTypeToString(PlcIOType type);
		static PlcIOType plcIOTypeFromString(const QString &string);
		static QString translatedPlcIOType(PlcIOType type);
		static QStringList plcIOTypeList();

		static QString plcDisplayModeToString(PlcDisplayMode mode);
		static PlcDisplayMode plcDisplayModeFromString(const QString &string);
		static QString plcBoxTerminalMarkToString(PlcBoxTerminalMark mark);
		static PlcBoxTerminalMark plcBoxTerminalMarkFromString(const QString &string);
		static QString plcBoxChannelMarkToString(PlcBoxChannelMark mark);
		static PlcBoxChannelMark plcBoxChannelMarkFromString(const QString &string);

		enum TerminalType {
			TTGeneric,
			TTFuse,
			TTSectional,
			TTDiode,
			TTGround,
			TTAntiParallelDiodes,
			TTResistor,
			TTVaristor,
			TTTestSocket,
			TTDiodeReversed
		};
		Q_ENUM(TerminalType)

		enum TerminalFunction {
			TFGeneric,
			TFPhase,
			TFNeutral,
		};
		Q_ENUM(TerminalFunction)

			///What a terminal is built as: a through terminal, a
			///multi-level one... A second choice beside the function type,
			///kept apart so that symbols written before this list existed
			///load and look as they did (TFormNone).
		enum TerminalForm {
			TFormNone,           ///< not specified
			TFormFeedThrough2,   ///< 2-conductor feed-through terminal
			TFormFeedThrough3,
			TFormFeedThrough4,
			TFormMultiLevel,     ///< multi-level terminal
			TFormSectionable,
			TFormFuse,
			TFormBlock,          ///< terminal block: too variable for a
			                     ///< drawing of its own
			TFormSensorActuator,
			TFormPluggable
		};
		Q_ENUM(TerminalForm)

		/**
		 * @brief The SlaveContactGroup struct
		 * Defines a contact group that a master element provides for slave elements.
		 * Each group specifies the type, subtype, number of displayed contacts,
		 * number of terminals, and the labels for each terminal (T1-T20).
		 */
		struct SlaveContactGroup {
			SlaveState  type        = NO;      ///< Contact type (NO/NC/SW/Other)
			SlaveType   subtype     = SSimple;  ///< Contact subtype (Simple/Power/Delay*)
			int         contactCount  = 1;      ///< Number of displayed contacts
			int         terminalCount = 1;      ///< Number of terminals (Anschlüsse)
			QStringList labels;                 ///< Terminal labels (T1-T20), max 20 entries

			bool operator==(const SlaveContactGroup &other) const {
				return type == other.type
					&& subtype == other.subtype
					&& contactCount == other.contactCount
					&& terminalCount == other.terminalCount
					&& labels == other.labels;
			}
			bool operator!=(const SlaveContactGroup &other) const {
				return !(*this == other);
			}
		};

		ElementData() {}
		~ElementData() override {}

		void toSettings(QSettings &settings, const QString prefix = QString()) const override;
		void fromSettings(const QSettings &settings,  const QString prefix = QString()) override;
		QDomElement toXml(QDomDocument &xml_element) const override;
		bool fromXml(const QDomElement &xml_element) override;
		QDomElement kindInfoToXml(QDomDocument &document);
		QDomElement customInfoToXml(QDomDocument &document) const;
		DiagramContext withCustomInfo(DiagramContext informations) const;
	QDomElement plcMasterDataToXml(QDomDocument &document) const;
	void plcMasterDataFromXml(const QDomElement &xml_plc);
		QDomElement xrefDisplayToXml(QDomDocument &document) const;
		void xrefDisplayFromXml(const QDomElement &xml_display);

		void setTerminalType(ElementData::TerminalType t_type);
		ElementData::TerminalType terminalType() const;

		void setTerminalFunction(ElementData::TerminalFunction t_function);
		ElementData::TerminalFunction terminalFunction() const;

		void setTerminalForm(ElementData::TerminalForm t_form);
		ElementData::TerminalForm terminalForm() const;
		bool terminalFormIsOverrided() const;

		void setTerminalLED(bool led);
		bool terminalLed() const;
		bool terminalPropertiesIsOverrided() const;

		bool operator==(const ElementData &data) const;
		bool operator!=(const ElementData &data) const;

		QString typeToString() const;
		static QString typeToString(ElementData::Type type);
		static ElementData::Type typeFromString(const QString &string);
		/**
		 * @brief takesSchemeNumber
		 * Whether an element of this kind is given a number by an element
		 * numbering scheme.
		 * A slave or a report takes its name from the element it is linked
		 * to, and a conductor definition labels a wire rather than naming
		 * an item of the drawing: none of them is numbered.
		 * @return true when the element numbering schemes apply to this kind
		 */
		static bool takesSchemeNumber(ElementData::Type type);

		QString masterTypeToString() const;
		static QString masterTypeToString(ElementData::MasterType type);
		static ElementData::MasterType masterTypeFromString(const QString &string);

		static QString slaveTypeToString (ElementData::SlaveType type);
		static ElementData::SlaveType slaveTypeFromString(const QString &string);

		static QString slaveStateToString(ElementData::SlaveState type);
		static ElementData::SlaveState slaveStateFromString(const QString &string);

		static QString terminalTypeToString(ElementData::TerminalType type);
		static ElementData::TerminalType terminalTypeFromString(const QString &string);
		static QString translatedTerminalType(ElementData::TerminalType type);

		static QString terminalFormToString(ElementData::TerminalForm form);
		static ElementData::TerminalForm terminalFormFromString(const QString &string);
		static QString translatedTerminalForm(ElementData::TerminalForm form);

		static QString terminalFunctionToString(ElementData::TerminalFunction function);
		static ElementData::TerminalFunction terminalFunctionFromString(const QString &string);
		static QString translatedTerminalFunction(ElementData::TerminalFunction function);

		static QString slaveContactGroupTypeToString(ElementData::SlaveState type);
		static ElementData::SlaveState slaveContactGroupTypeFromString(const QString &string);
		static QString slaveContactGroupSubtypeToString(ElementData::SlaveType type);
		static ElementData::SlaveType slaveContactGroupSubtypeFromString(const QString &string);

		PlcMasterData plcMasterData() const { return m_plc_master_data; }
		void setPlcMasterData(const PlcMasterData &data) { m_plc_master_data = data; }

		// must be public, because this class is a private member
		// of Element/ element editor and they must access this data
		ElementData::Type       m_type = ElementData::Simple;

		ElementData::MasterType m_master_type = ElementData::Coil;
		int m_max_slaves{-1};
		bool m_slave_contact_groups_enabled{false};  ///< Whether slave contact groups table is active
		QVector<SlaveContactGroup> m_slave_contact_groups;  ///< Contact groups defined by master
		PlcMasterData m_plc_master_data;              ///< PLC master IO table and display settings
		XRefDisplay m_xref_display;                   ///< This master's own cross reference display

		ElementData::SlaveType  m_slave_type  = ElementData::SSimple;
		ElementData::SlaveState m_slave_state = ElementData::NO;

		ElementData::TerminalType     m_terminal_type     = ElementData::TTGeneric;
		ElementData::TerminalForm     m_terminal_form     = ElementData::TFormNone;
			/// Kind informations this class does not know (a corner, a
			/// drawing aid, the row of a terminal...): read and written
			/// back as they were, so saving in the editor keeps them
		QList<QPair<QString, QString>> m_other_kind_informations;
		ElementData::TerminalFunction m_terminal_function = ElementData::TFGeneric;

		int m_contact_count{1};
		DiagramContext m_informations;
			/// Custom properties this symbol defines (discussion #561):
			/// every placed copy shows them, filled in or not
		QStringList m_custom_info_keys;
		NamesList m_names_list;
		QString m_drawing_information;
			/// Optional default drawing layer assigned when this symbol is placed
		QString m_default_layer;

	private:
		ElementData::TerminalType m_override_terminal_type = ElementData::TTGeneric;
		bool m_terminal_type_is_override = false;

		ElementData::TerminalForm m_override_terminal_form = ElementData::TFormNone;
		bool m_terminal_form_is_override = false;

		ElementData::TerminalFunction m_override_terminal_function = ElementData::TFGeneric;
		bool m_terminal_function_is_override = false;

		bool m_terminal_led = false;
		bool m_terminal_led_is_override = false;
		bool m_override_terminal_led = false;

	private:
		void kindInfoFromXml(const QDomElement &xml_element);
};

Q_DECLARE_OPERATORS_FOR_FLAGS(ElementData::Types)

#endif // ELEMENTDATA_H
