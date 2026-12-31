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
#ifndef PLCBOUNDELEMENT_H
#define PLCBOUNDELEMENT_H

#include "qetgraphicsitem/element.h"

#include <QUuid>

class Diagram;
class PlcCrossRefItem;
class QETProject;

/**
	@brief The PlcBoundElement class
	A real QElectroTech element whose definition was generated from PLC
	data and a display template. Its terminals are ordinary Terminal
	objects, so conductors and the rest of the folio see no difference.
	The element keeps its placement/model/template binding, restored from
	the project's plc_manager placements when a project is opened.
*/
class PlcBoundElement : public Element
{
	Q_OBJECT

	public:
		PlcBoundElement(const ElementsLocation &definitionLocation,
						const QUuid &bindingUuid,
						QGraphicsItem *parent = nullptr,
						int *state = nullptr);
		~PlcBoundElement() override;

		QUuid bindingUuid() const { return m_binding_uuid; }
		QUuid placementUuid() const { return m_placement_uuid; }
		QUuid modelUuid() const { return m_model_uuid; }
		QUuid templateUuid() const { return m_template_uuid; }
		QString templateKind() const { return m_template_kind; }
		bool hasPlacementBinding() const {return !m_placement_uuid.isNull();}

		void setPlacementBinding(const QUuid &placement_uuid,
								 const QUuid &model_uuid,
								 const QUuid &template_uuid,
								 const QString &template_kind,
								 const QUuid &binding_uuid = QUuid());
		bool attachFromProject(QETProject *project);
		bool refreshFromProject(QETProject *project);
		PlcCrossRefItem *crossReferenceItem() const {return m_cross_ref;}
		void updateCrossReferences();

		bool fromXml(QDomElement &element,
					 QHash<int, Terminal *> &table_id_adr) override;

			/// Restore bindings of all loaded (or one specific) bound
			/// elements of @p project from its plc_manager placements.
		static void bindProjectPlacements(QETProject *project,
										  Diagram *diagram = nullptr);
		static void refreshProjectPlacements(QETProject *project);
		static void updateProjectXrefs(QETProject *project);

	protected:
		QVariant itemChange(GraphicsItemChange change,
							const QVariant &value) override;

	private:
		QUuid m_binding_uuid;
		QUuid m_placement_uuid;
		QUuid m_model_uuid;
		QUuid m_template_uuid;
		QString m_template_kind;
		PlcCrossRefItem *m_cross_ref = nullptr;
};

#endif // PLCBOUNDELEMENT_H
