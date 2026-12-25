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

/**
	@brief The PlcBoundElement class
	A real QElectroTech element whose definition was generated from PLC
	data and a display template. Its terminals are ordinary Terminal
	objects, so conductors and the rest of the folio see no difference.
	The P0 prototype stores only the binding UUID; model persistence and
	template lookup follow in later steps.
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

	private:
		QUuid m_binding_uuid;
};

#endif // PLCBOUNDELEMENT_H
