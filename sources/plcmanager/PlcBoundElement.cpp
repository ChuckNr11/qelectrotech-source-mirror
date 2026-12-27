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
#include "PlcBoundElement.h"

#include "diagram.h"
#include "qetproject.h"

/**
	@brief PlcBoundElement::PlcBoundElement
	@param definitionLocation location of the generated .elmt definition
	@param bindingUuid identity of the model/template binding
	@param parent parent graphics item
	@param state receives the Element construction state
*/
PlcBoundElement::PlcBoundElement(
		const ElementsLocation &definitionLocation,
		const QUuid &bindingUuid,
		QGraphicsItem *parent,
		int *state) :
	Element(definitionLocation, parent, state, Element::Simple),
	m_binding_uuid(bindingUuid)
{}

/**
	@brief PlcBoundElement::~PlcBoundElement
*/
PlcBoundElement::~PlcBoundElement()
{}

void PlcBoundElement::setPlacementBinding(const QUuid &placement_uuid,
										  const QUuid &model_uuid,
										  const QUuid &template_uuid,
										  const QString &template_kind,
										  const QUuid &binding_uuid)
{
	m_placement_uuid = placement_uuid;
	m_model_uuid = model_uuid;
	m_template_uuid = template_uuid;
	m_template_kind = template_kind;
	m_binding_uuid = binding_uuid.isNull() ? model_uuid : binding_uuid;
}

bool PlcBoundElement::attachFromProject(QETProject *project)
{
	if (!project || uuid().isNull())
		return false;
	for (const PlcPlacement &placement : project->plcManager().placements) {
		if (placement.element_uuid != uuid())
			continue;
		QString kind = placement.role;
		if (kind.isEmpty())
			kind = placement.template_id;
		setPlacementBinding(placement.uuid, placement.model_uuid,
							placement.template_uuid, kind);
		return true;
	}
	return false;
}

bool PlcBoundElement::fromXml(QDomElement &element,
							  QHash<int, Terminal *> &table_id_adr)
{
	const bool ok = Element::fromXml(element, table_id_adr);
	if (ok && diagram() && diagram()->project())
		attachFromProject(diagram()->project());
	return ok;
}

void PlcBoundElement::bindProjectPlacements(QETProject *project,
											Diagram *diagram)
{
	if (!project)
		return;
	QList<Diagram *> diagrams;
	if (diagram)
		diagrams << diagram;
	else
		diagrams = project->builtFolios();
	for (Diagram *folio : std::as_const(diagrams)) {
		if (!folio)
			continue;
		for (Element *element : folio->elements()) {
			if (auto *bound = dynamic_cast<PlcBoundElement *>(element))
				bound->attachFromProject(project);
		}
	}
}
