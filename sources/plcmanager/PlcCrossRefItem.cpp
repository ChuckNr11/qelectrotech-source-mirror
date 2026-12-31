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
#include "PlcCrossRefItem.h"

#include "PlcBoundElement.h"
#include "PlcModel.h"
#include "autoNum/assignvariables.h"
#include "diagram.h"
#include "qetapp.h"
#include "qetgraphicsitem/element.h"
#include "qetgraphicsitem/qgraphicsitemutility.h"
#include "qetproject.h"
#include "shownkinds.h"

#include <QFontMetricsF>
#include <QGraphicsSceneHoverEvent>
#include <QGraphicsSceneMouseEvent>
#include <QPainter>
#include <QScopedValueRollback>
#include <QSet>

namespace {

QString placementRole(const PlcPlacement &placement)
{
	QString role = placement.role.trimmed();
	if (role.isEmpty())
		role = placement.template_id.trimmed();
	if (role.startsWith(QLatin1String("builtin_")))
		role.remove(0, 8);
	return role;
}

bool isOverviewRole(const QString &role)
{
	return role == QLatin1String("module_card")
			|| role == QLatin1String("table")
			|| role == QLatin1String("rack_overview")
			|| role == QLatin1String("summary");
}

struct ChannelContext {
	const PlcStation *station = nullptr;
	const PlcDevice *device = nullptr;
	const PlcModule *module = nullptr;
	const PlcChannel *channel = nullptr;
};

ChannelContext channelContext(const PlcManager &manager, const QUuid &uuid)
{
	ChannelContext result;
	for (const PlcStation &station : manager.stations) {
		for (const PlcDevice &device : station.devices) {
			for (const PlcModule &module : device.modules) {
				for (const PlcChannel &channel : module.channels) {
					if (channel.uuid != uuid)
						continue;
					result.station = &station;
					result.device = &device;
					result.module = &module;
					result.channel = &channel;
					return result;
				}
			}
		}
	}
	return result;
}

QSet<QUuid> channelScope(const PlcManager &manager, const PlcPlacement &placement,
						  const QString &role)
{
	QSet<QUuid> result;
	const auto addModule = [&result](const PlcModule &module) {
		for (const PlcChannel &channel : module.channels)
			result.insert(channel.uuid);
	};
	const auto addDevice = [&result, &addModule](const PlcDevice &device) {
		for (const PlcModule &module : device.modules)
			addModule(module);
	};
	if (role == QLatin1String("module_card") || role == QLatin1String("table")) {
		if (const PlcModule *module = manager.module(placement.model_uuid))
			addModule(*module);
		return result;
	}
	if (role == QLatin1String("rack_overview")) {
		if (const PlcDevice *device = manager.device(placement.model_uuid))
			addDevice(*device);
		return result;
	}
	if (role == QLatin1String("summary")) {
		if (const PlcStation *station = manager.station(placement.model_uuid)) {
			for (const PlcDevice &device : station->devices)
				addDevice(device);
			return result;
		}
		if (const PlcDevice *device = manager.device(placement.model_uuid)) {
			addDevice(*device);
			return result;
		}
		if (const PlcModule *module = manager.module(placement.model_uuid))
			addModule(*module);
	}
	return result;
}

Element *elementForPlacement(QETProject *project, const PlcPlacement &placement)
{
	if (!project || placement.folio_uuid.isNull()
			|| placement.element_uuid.isNull())
		return nullptr;
	Diagram *folio = project->diagramByUuid(placement.folio_uuid);
	if (!folio)
		return nullptr;
	if (!folio->isLoaded()) {
		if (project->state() != QETProject::Ok)
			return nullptr;
		project->buildFolioToShow(folio);
	}
	for (Element *element : folio->elements())
		if (element && element->uuid() == placement.element_uuid)
			return element;
	return nullptr;
}

} // namespace

PlcCrossRefItem::PlcCrossRefItem(PlcBoundElement *element) :
	QGraphicsObject(element),
	m_element(element)
{
	ShownKinds::tag(this, ShownKinds::CrossReferences);
	setAcceptHoverEvents(true);
	setZValue(1.0);
	connectProject();
	updateReferences();
}

void PlcCrossRefItem::connectProject()
{
	QETProject *project = (m_element && m_element->diagram())
			? m_element->diagram()->project() : nullptr;
	if (m_connected_project == project)
		return;
	for (const QMetaObject::Connection &c : std::as_const(m_project_connections))
		disconnect(c);
	m_project_connections.clear();
	m_connected_project = project;
	if (!project)
		return;
	m_project_connections
			<< connect(project, &QETProject::XRefPropertiesChanged,
					   this, &PlcCrossRefItem::updateReferences)
			<< connect(project, &QETProject::plcManagerChanged,
					   this, &PlcCrossRefItem::updateReferences)
			<< connect(project, &QETProject::projectDiagramsOrderChanged,
					   this, &PlcCrossRefItem::updateReferences)
			<< connect(project, &QETProject::diagramAdded,
					   this, [this](QETProject *, Diagram *) {
		updateReferences();
	})
			<< connect(project, &QETProject::diagramRemoved,
					   this, [this](QETProject *, Diagram *) {
		updateReferences();
	});
	Diagram *own = m_element ? m_element->diagram() : nullptr;
	if (own)
		m_project_connections << connect(own, &Diagram::diagramInformationChanged,
										 this, &PlcCrossRefItem::updateReferences);
}

QList<Element *> PlcCrossRefItem::targetElements() const
{
	QList<Element *> result;
	for (const QPointer<Element> &target : m_targets)
		if (target)
			result << target.data();
	return result;
}

void PlcCrossRefItem::updateReferences()
{
	if (m_updating)
		return;
	const QScopedValueRollback<bool> guard(m_updating, true);
	for (const QMetaObject::Connection &c : std::as_const(m_target_connections))
		disconnect(c);
	m_target_connections.clear();
	m_targets.clear();
	m_hit_rects.clear();
	m_text.clear();
	m_hovered = -1;
	m_bounding_rect = QRectF();
	connectProject();

	QETProject *project = m_element && m_element->diagram()
			? m_element->diagram()->project() : nullptr;
	if (!project || m_element->placementUuid().isNull()) {
		ShownKinds::setVisible(this, false);
		update();
		return;
	}
	const PlcManager &manager = project->plcManager();
	const PlcPlacement *own =
			manager.placement(m_element->placementUuid());
	if (!own) {
		ShownKinds::setVisible(this, false);
		update();
		return;
	}
	const XRefProperties xrp = project->defaultXRefProperties(
				QStringLiteral("plc"));
	if (xrp.displayHas() == XRefProperties::Nothing) {
		ShownKinds::setVisible(this, false);
		update();
		return;
	}
	const QString role = placementRole(*own);
	const bool is_channel = role == QLatin1String("channel_exploded");
	QList<const PlcPlacement *> related;
	if (is_channel) {
		const ChannelContext context = channelContext(manager, own->model_uuid);
		if (!context.channel || !context.module || !context.device
				|| !context.station) {
			ShownKinds::setVisible(this, false);
			update();
			return;
		}
		for (const PlcPlacement &candidate : manager.placements) {
			if (candidate.uuid == own->uuid)
				continue;
			const QString candidate_role = placementRole(candidate);
			if (!isOverviewRole(candidate_role))
				continue;
			bool matches = false;
			if (candidate_role == QLatin1String("module_card")
					|| candidate_role == QLatin1String("table"))
				matches = candidate.model_uuid == context.module->uuid;
			else if (candidate_role == QLatin1String("rack_overview"))
				matches = candidate.model_uuid == context.device->uuid;
			else if (candidate_role == QLatin1String("summary"))
				matches = candidate.model_uuid == context.station->uuid
						|| candidate.model_uuid == context.device->uuid
						|| candidate.model_uuid == context.module->uuid;
			if (matches)
				related << &candidate;
		}
	} else if (isOverviewRole(role)) {
		const QSet<QUuid> scope = channelScope(manager, *own, role);
		for (const PlcPlacement &candidate : manager.placements) {
			if (candidate.uuid == own->uuid)
				continue;
			if (placementRole(candidate) != QLatin1String("channel_exploded"))
				continue;
			if (scope.contains(candidate.model_uuid))
				related << &candidate;
		}
	}

	const QString formula = is_channel ? xrp.slaveLabel() : xrp.masterLabel();
	QSet<QUuid> seen_elements;
	QStringList lines;
	for (const PlcPlacement *candidate : std::as_const(related)) {
		Element *target = elementForPlacement(project, *candidate);
		if (!target || target == m_element
				|| seen_elements.contains(target->uuid()))
			continue;
		if (!target->diagram())
			continue;
		seen_elements.insert(target->uuid());
		autonum::sequentialNumbers seq;
		const QString label = autonum::AssignVariables::formulaToLabel(
					formula, seq, target->diagram(), target, nullptr,
					m_element->diagram());
		if (label.isEmpty())
			continue;
		m_targets << target;
		lines << label;
		m_target_connections
				<< connect(target, &Element::xChanged,
						   this, &PlcCrossRefItem::updateReferences)
				<< connect(target, &Element::yChanged,
						   this, &PlcCrossRefItem::updateReferences);
	}
	if (m_targets.isEmpty()) {
		ShownKinds::setVisible(this, false);
		update();
		return;
	}
	m_text = lines.join(QLatin1Char('\n'));
	const QFont font = QETApp::diagramTextsFont(5);
	const QFontMetricsF metrics(font);
	qreal width = 0.0;
	const qreal line_height = metrics.height();
	for (const QString &line : lines)
		width = qMax(width, metrics.horizontalAdvance(line));
	width = qMax(1.0, width);
	m_bounding_rect = QRectF(0.0, 0.0, width, line_height * lines.size());
	for (int i = 0 ; i < lines.size() ; ++i)
		m_hit_rects << QRectF(0.0, i * line_height, width, line_height);
	ShownKinds::setVisible(this, true);
	autoPos();
	update();
}

QRectF PlcCrossRefItem::boundingRect() const
{
	return m_bounding_rect;
}

QPainterPath PlcCrossRefItem::shape() const
{
	QPainterPath path;
	if (!m_bounding_rect.isNull())
		path.addRect(m_bounding_rect);
	return path;
}

void PlcCrossRefItem::autoPos()
{
	if (!m_element || !m_element->diagram())
		return;
	const XRefProperties xrp = m_element->diagram()->project()
			? m_element->diagram()->project()->defaultXRefProperties(
				QStringLiteral("plc")) : XRefProperties();
	if (xrp.snapTo() == XRefProperties::Bottom)
		QGIUtility::centerToBottomDiagram(this, m_element, xrp.offset());
	else
		QGIUtility::centerToParentBottom(this);
	m_element->keepReadable(this);
}

void PlcCrossRefItem::paint(QPainter *painter,
							const QStyleOptionGraphicsItem *, QWidget *)
{
	if (m_text.isEmpty())
		return;
	painter->save();
	painter->setFont(QETApp::diagramTextsFont(5));
	const qreal line_height = QFontMetricsF(painter->font()).height();
	for (int i = 0 ; i < m_targets.size() ; ++i) {
		if (!m_targets.at(i))
			continue;
		QPen pen(m_hovered == i ? QColor(Qt::blue) : QColor(Qt::black));
		painter->setPen(pen);
		const QString line = m_text.section(QLatin1Char('\n'), i, i);
		painter->drawText(QRectF(0.0, i * line_height,
								 m_bounding_rect.width(), line_height),
						  Qt::AlignLeft | Qt::AlignVCenter, line);
	}
	painter->restore();
}

bool PlcCrossRefItem::jumpAt(const QPointF &position)
{
	for (int i = 0 ; i < m_hit_rects.size() && i < m_targets.size() ; ++i) {
		if (!m_hit_rects.at(i).contains(position))
			continue;
		Element *target = m_targets.at(i);
		if (!target || !target->diagram())
			return false;
		Element::jumpTo(target);
		return true;
	}
	return false;
}

void PlcCrossRefItem::mouseDoubleClickEvent(QGraphicsSceneMouseEvent *event)
{
	if (jumpAt(event->pos())) {
		event->accept();
		return;
	}
	QGraphicsObject::mouseDoubleClickEvent(event);
}

void PlcCrossRefItem::hoverMoveEvent(QGraphicsSceneHoverEvent *event)
{
	int hovered = -1;
	for (int i = 0 ; i < m_hit_rects.size() ; ++i)
		if (m_hit_rects.at(i).contains(event->pos())) {
			hovered = i;
			break;
		}
	if (hovered != m_hovered) {
		m_hovered = hovered;
		if (m_hovered >= 0)
			setCursor(Qt::PointingHandCursor);
		else
			unsetCursor();
		update();
	}
	QGraphicsObject::hoverMoveEvent(event);
}

void PlcCrossRefItem::hoverLeaveEvent(QGraphicsSceneHoverEvent *event)
{
	if (m_hovered != -1) {
		m_hovered = -1;
		unsetCursor();
		update();
	}
	QGraphicsObject::hoverLeaveEvent(event);
}
