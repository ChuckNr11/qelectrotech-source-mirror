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

#include "PlcCrossRefItem.h"
#include "PlcDisplayRenderer.h"
#include "PlcDisplayTemplate.h"
#include "ElementsCollection/elementslocation.h"
#include "ElementsCollection/xmlelementcollection.h"
#include "diagram.h"
#include "qetgraphicsitem/terminal.h"
#include "qetproject.h"

#include <QDomDocument>

namespace {

PlcDisplayTemplate templateForPlacement(const PlcPlacement &placement,
										QString *kind)
{
	QString placement_kind = placement.role.trimmed();
	if (placement_kind.isEmpty())
		placement_kind = placement.template_id.trimmed();
	if (placement_kind.startsWith(QLatin1String("builtin_")))
		placement_kind.remove(0, 8);
	if (kind)
		*kind = placement_kind;
	if (placement.template_uuid.isNull())
		return PlcDisplayTemplate::builtInTemplate(placement_kind);

	const QList<PlcDisplayTemplate> builtins =
			PlcDisplayTemplate::builtInTemplates();
	for (const PlcDisplayTemplate &candidate : builtins)
		if (candidate.uuid == placement.template_uuid) {
			if (kind && !candidate.kind.isEmpty())
				*kind = candidate.kind;
			return candidate;
		}
	PlcDisplayTemplateLibrary library;
	library.reload();
	const PlcDisplayTemplate user_template =
			library.find(placement.template_uuid);
	if (!user_template.isNull()) {
		if (kind && !user_template.kind.isEmpty())
			*kind = user_template.kind;
		return user_template;
	}
	return PlcDisplayTemplate::builtInTemplate(placement_kind);
}

bool definitionMatchesGeometry(const Element *element,
							   const QDomElement &definition)
{
	int width = definition.attribute(QStringLiteral("width")).toInt();
	int height = definition.attribute(QStringLiteral("height")).toInt();
	int hotspot_x = definition.attribute(QStringLiteral("hotspot_x")).toInt();
	int hotspot_y = definition.attribute(QStringLiteral("hotspot_y")).toInt();
	while (width % 10) ++width;
	while (height % 10) ++height;
	if (QSize(width, height) != element->size())
		return false;
	const QPoint hotspot(qMin(hotspot_x, width), qMin(hotspot_y, height));
	if (hotspot != element->hotspot())
		return false;

	QList<QPointF> new_terminals;
	for (QDomElement description =
			 definition.firstChildElement(QStringLiteral("description")) ;
		 !description.isNull() ;
		 description = description.nextSiblingElement(
				QStringLiteral("description"))) {
		for (QDomElement terminal =
			 description.firstChildElement(QStringLiteral("terminal")) ;
			 !terminal.isNull() ;
			 terminal = terminal.nextSiblingElement(
					QStringLiteral("terminal"))) {
			new_terminals << QPointF(
					terminal.attribute(QStringLiteral("x")).toDouble(),
					terminal.attribute(QStringLiteral("y")).toDouble());
		}
	}
	const QList<Terminal *> live = element->terminals();
	if (new_terminals.size() != live.size())
		return false;
	for (Terminal *terminal : live) {
		const QPointF live_position =
				element->mapFromScene(terminal->dockConductor());
		bool found = false;
		for (int i = 0 ; i < new_terminals.size() ; ++i) {
			const QPointF delta = new_terminals.at(i) - live_position;
			if (qAbs(delta.x()) < 0.01 && qAbs(delta.y()) < 0.01) {
				new_terminals.removeAt(i);
				found = true;
				break;
			}
		}
		if (!found)
			return false;
	}
	return true;
}

} // namespace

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
		updateCrossReferences();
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
			if (auto *bound = dynamic_cast<PlcBoundElement *>(element)) {
				bound->attachFromProject(project);
				bound->updateCrossReferences();
			}
		}
	}
}

void PlcBoundElement::updateProjectXrefs(QETProject *project)
{
	if (!project)
		return;
	const QList<Diagram *> diagrams = project->builtFolios();
	for (Diagram *folio : diagrams) {
		if (!folio)
			continue;
		for (Element *element : folio->elements())
			if (auto *bound = dynamic_cast<PlcBoundElement *>(element))
				bound->updateCrossReferences();
	}
}

void PlcBoundElement::updateCrossReferences()
{
	if (!diagram())
		return;
	if (!m_cross_ref)
		m_cross_ref = new PlcCrossRefItem(this);
	else
		m_cross_ref->updateReferences();
}

QVariant PlcBoundElement::itemChange(GraphicsItemChange change,
									 const QVariant &value)
{
	if (change == QGraphicsItem::ItemSceneHasChanged && scene()
			&& !m_cross_ref) {
		m_cross_ref = new PlcCrossRefItem(this);
	}
	return Element::itemChange(change, value);
}

bool PlcBoundElement::refreshFromProject(QETProject *project)
{
	if (!project || m_placement_uuid.isNull())
		return false;
	const PlcPlacement *placement =
			project->plcManager().placement(m_placement_uuid);
	if (!placement)
		return false;
	QString kind = placement->role;
	const PlcDisplayTemplate display_template =
			templateForPlacement(*placement, &kind);
	if (display_template.isNull())
		return false;
	setPlacementBinding(placement->uuid, placement->model_uuid,
						placement->template_uuid, kind, placement->model_uuid);

	const QDomElement previous_definition = location().xml();
	if (previous_definition.isNull())
		return false;
	QUuid definition_uuid(previous_definition
						  .firstChildElement(QStringLiteral("uuid"))
						  .attribute(QStringLiteral("uuid")));
	if (definition_uuid.isNull())
		definition_uuid = QUuid::createUuidV5(
				placement->uuid, QByteArrayLiteral("definition"));
	const QDomDocument document = PlcDisplayRenderer::definitionForModel(
			project->plcManager(), placement->model_uuid, kind,
			display_template, definition_uuid);
	const QDomElement definition = document.documentElement();
	if (definition.isNull())
		return false;

	QDomDocument old_document;
	old_document.appendChild(
				old_document.importNode(previous_definition, true));
	if (old_document.toByteArray(0) == document.toByteArray(0))
		return false;
	if (!definitionMatchesGeometry(this, definition))
		return false;

	XmlElementCollection *collection = project->embeddedElementCollection();
	const QString path = location().collectionPath(false);
	if (!collection || path.isEmpty()
			|| collection->element(path).isNull())
		return false;
	if (!collection->replaceElementDefinition(path, definition))
		return false;
	if (reloadPicture(true) != ReloadPictureResult::Reloaded) {
		collection->replaceElementDefinition(path, previous_definition);
		return false;
	}
	updateCrossReferences();
	return true;
}

void PlcBoundElement::refreshProjectPlacements(QETProject *project)
{
	if (!project)
		return;
	const QList<Diagram *> diagrams = project->builtFolios();
	for (Diagram *folio : diagrams) {
		if (!folio)
			continue;
		for (Element *element : folio->elements()) {
			if (auto *bound = dynamic_cast<PlcBoundElement *>(element))
				bound->refreshFromProject(project);
		}
	}
}
