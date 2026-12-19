/* ScummVM - Graphic Adventure Engine
 *
 * ScummVM is the legal property of its developers, whose names
 * are too numerous to list here. Please refer to the COPYRIGHT
 * file distributed with this source distribution.
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License
 * as published by the Free Software Foundation; either version 2
 * of the License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301, USA.
 *
 */

#ifndef ORLANDO_AREA_H
#define ORLANDO_AREA_H

#include "common/str.h"
#include "common/array.h"
#include "orlando/polygon.h"

namespace Orlando {

class TextParser;

/**
 * Represents an interactive hotspot on a scene.
 */
class Area {
	friend class Debugger;

	Common::String _id;
	Common::Array<Triangle> _regions;
	// Area state arrays in the original EXE (reset to true/true/false at
	// scene start): DAT_00876ce8 (SETAREA), DAT_006b410c (SETSPECAREA),
	// DAT_006dea34 (IGNOREAREA).
	bool _active;
	bool _specActive;
	bool _ignored;

public:
	Area(const Common::String &id);
	Common::String getId() const { return _id; }
	void load(TextParser &parser);
	bool contains(const Common::Point &pos) const;
	bool isActive() const { return _active; }
	void setActive(bool active) { _active = active; }
	bool isSpecActive() const { return _specActive; }
	void setSpecActive(bool specActive) { _specActive = specActive; }
	bool isIgnored() const { return _ignored; }
	void setIgnored(bool ignored) { _ignored = ignored; }
};

} // End of namespace Orlando

#endif
