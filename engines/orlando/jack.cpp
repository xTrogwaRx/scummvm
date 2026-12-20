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

#include "common/scummsys.h"
#include "common/str.h"
#include "common/file.h"
#include "common/stream.h"
#include "math/utils.h"
#include "graphics/surface.h"

#include "orlando/jack.h"
#include "orlando/orlando.h"
#include "orlando/resource.h"
#include "orlando/graphics.h"
#include "orlando/scene.h"

namespace Orlando {

namespace {

// ROTP frames loaded into groups 13..20 (0-based indices into _framesRot).
static const int kRotGroupFrames[8][4] = {
	{ 15, 14, 13, 12 }, // frameID 13: ROTP16,15,14,13
	{ 11, 10, 9, 8 },   // frameID 14: ROTP12,11,10,9
	{ 7, 6, 5, 4 },     // frameID 15: ROTP8,7,6,5
	{ 3, 2, 1, 0 },     // frameID 16: ROTP4,3,2,1
	{ 1, 2, 3, 4 },     // frameID 17: ROTP2,3,4,5
	{ 5, 6, 7, 8 },     // frameID 18: ROTP6,7,8,9
	{ 9, 10, 11, 12 },  // frameID 19: ROTP10,11,12,13
	{ 13, 14, 15, 16 }  // frameID 20: ROTP14,15,16,17
};

// Original tables 0x502db4 (walking) and 0x502de0 (standing/ROTATETO):
// number of subframes played for each turn group. Only groups 15/16 differ.
static int turnFrameCount(int group, bool idle) {
	static const int kWalking[21] = {
		4, 4, 4, 4, 4, 4, 4, 4, 8, 8, 8,
		8, 8, 4, 4, 2, 3, 4, 4, 4, 4
	};
	static const int kIdle[21] = {
		4, 4, 4, 4, 4, 4, 4, 4, 8, 8, 8,
		8, 8, 4, 4, 4, 4, 4, 4, 4, 4
	};
	if (group < 0 || group >= ARRAYSIZE(kWalking))
		return 0;
	return idle ? kIdle[group] : kWalking[group];
}

// Movement applied when an OBPL/PROPRO/OBPLBF/OBPLFB group finishes
// (original FUN_0042b660 switch at 0x4311db). Values are multiplied by
// the current perspective scale and the group's facing sign.
static const int kTurnDeltaX[11] = { -40, -38, 12, 45, 43, 28, -26, -37, 85, -50, 50 };
static const int kTurnDeltaY[11] = { 5, 14, 25, 10, -6, -23, -18, -13, 0, -10, 5 };

static PFrame readPFrame(ResourceManager *resources, GraphicsManager *graphics,
		const Common::String &pbmName, Common::SeekableReadStream *offsets) {
	PFrame frame;
	frame.surface = nullptr;
	frame.offsetX = 0;
	frame.offsetXFlip = 0;
	frame.offsetY = 0;
	frame.shadowX = 0;
	frame.shadowY = 0;
	frame.shadowX2 = 0;
	frame.shadowY2 = 0;

	if (Common::File *file = resources->loadResourceFile(pbmName)) {
		frame.surface = graphics->loadPaletteBitmap(file);
	}
	if (offsets != nullptr && !offsets->eos()) {
		frame.offsetX = offsets->readSint16LE();
		frame.offsetXFlip = offsets->readSint16LE();
		frame.offsetY = offsets->readSint16LE();
	}
	return frame;
}

static void freeFrames(Common::Array<PFrame> &frames) {
	for (Common::Array<PFrame>::iterator i = frames.begin(); i != frames.end(); ++i) {
		if (i->surface != nullptr) {
			i->surface->free();
			delete i->surface;
			i->surface = nullptr;
		}
	}
}

// Original FUN_00427ab0 anchor tables 0x503748/0x50375c (walking frames),
// 0x503750/0x503764 (standing/static frames), indexed by the canonical
// direction returned by FUN_0047dd00(dir, sign).
static const int kShadowAnchorWalkX[8] = { 48, 60, 60, 40, 50, 60, 60, 45 };
static const int kShadowAnchorWalkY[8] = { 20, 15, 15, 25, 19, 23, 15, 21 };
static const int kShadowAnchorStaticX[8] = { 48, 55, 60, 42, 50, 65, 60, 55 };
static const int kShadowAnchorStaticY[8] = { 25, 20, 15, 22, 30, 23, 15, 20 };

// SHROT turn animation uses canonical index 0 and the static anchor table.
static const int kShadowRotAnchorX = 48;
static const int kShadowRotAnchorY = 25;
// 0x503763 + turnGroup (groups 13..20).
static const int kShadowRotOffsetY[8] = { 0, 0, 10, 12, 12, 10, 0, 0 };

// 0x5033c8 / 0x503478: per-subframe offsets for walking-turn groups 0..10
// (the columns beyond the group's frame count are unused zeros).
static const int kShadowTurnX[11][8] = {
	{ -7, -18, -35, -47, 0, 0, 0, 0 },
	{ -8, -16, -30, -36, 0, 0, 0, 0 },
	{ 2, 4, 7, 10, 0, 0, 0, 0 },
	{ 10, 20, 30, 40, 0, 0, 0, 0 },
	{ 10, 20, 30, 40, 0, 0, 0, 0 },
	{ 6, 12, 18, 22, 0, 0, 0, 0 },
	{ -4, -9, -17, -22, 0, 0, 0, 0 },
	{ -9, -18, -25, -30, 0, 0, 0, 0 },
	{ 15, 20, 44, 55, 75, 85, 80, 75 },
	{ -5, -10, -18, -22, -30, -38, -45, -50 },
	{ 5, 10, 18, 22, 30, 38, 45, 50 }
};
static const int kShadowTurnY[11][8] = {
	{ 0, 0, 0, 0, 0, 0, 0, 0 },
	{ 1, 3, 5, 7, 0, 0, 0, 0 },
	{ 5, 10, 15, 20, 0, 0, 0, 0 },
	{ 2, 4, 6, 8, 0, 0, 0, 0 },
	{ -1, -2, -3, -4, 0, 0, 0, 0 },
	{ -5, -10, -10, -15, 0, 0, 0, 0 },
	{ -4, -8, -12, -14, 0, 0, 0, 0 },
	{ -3, -6, -8, -10, 0, 0, 0, 0 },
	{ 0, -1, -2, -2, -2, -2, -2, -1 },
	{ 0, -8, -15, -22, -27, -20, -17, -10 },
	{ 8, 14, 18, 23, 25, 19, 11, 5 }
};

static const char *const kShadowDirectionPrefixes[5] = {
	"SH_FR", "SH_PR", "SH_BA", "SHSFR", "SHSBA"
};

// FUN_0047dd00(dir, sign): normalize the original 0..4 direction plus sign
// into the 0..7 canonical index used by the shadow anchor tables.
static int canonicalShadowDirection(int dir, int sign) {
	switch (dir * sign) {
	case -4: return 3;
	case -3: return 7;
	case -2: return 0;
	case -1: return 6;
	case 0:  return 0;
	case 1:  return 2;
	case 2:  return 4;
	case 3:  return 1;
	case 4:  return 5;
	default: return 0;
	}
}

} // End of anonymous namespace

Jack::Jack(OrlandoEngine *vm) : Person("JACK"), _vm(vm), _turnEntry(0), _turnCol(0), _turning(false), _turnUseIdleCounts(false), _turnResumeWalk(false) {
	for (int dir = 0; dir < 5; dir++) {
		for (int frame = 0; frame < 12; frame++)
			_shadowWalk[dir][frame] = nullptr;
	}
	for (int i = 0; i < 17; i++)
		_shadowRot[i] = nullptr;
}

Jack::~Jack() {
	for (int dir = 0; dir < 5; dir++) {
		for (int frame = 0; frame < 12; frame++)
			freeShadowFrame(_shadowWalk[dir][frame]);
	}
	for (int i = 0; i < 17; i++)
		freeShadowFrame(_shadowRot[i]);
	freeFrames(_framesRot);
	for (Common::Array< Common::Array<PFrame> >::iterator i = _turnGroups.begin(); i != _turnGroups.end(); ++i)
		freeFrames(*i);
}

void Jack::freeShadowFrame(Graphics::Surface *&surface) {
	if (surface != nullptr) {
		surface->free();
		delete surface;
		surface = nullptr;
	}
}

void Jack::loadShadowFrames() {
	ResourceManager *resources = _vm->getResourceManager();
	GraphicsManager *graphics = _vm->getGraphicsManager();

	for (int dir = 0; dir < 5; dir++) {
		for (int frame = 0; frame < 12; frame++) {
			freeShadowFrame(_shadowWalk[dir][frame]);
			Common::String name = Common::String::format("%s%02d.PBM", kShadowDirectionPrefixes[dir], frame + 1);
			if (Common::File *file = resources->loadResourceFile(name, true))
				_shadowWalk[dir][frame] = graphics->loadPaletteBitmap(file);
		}
	}
	for (int i = 0; i < 17; i++) {
		freeShadowFrame(_shadowRot[i]);
		Common::String name = Common::String::format("SHROT%02d.PBM", i + 1);
		if (Common::File *file = resources->loadResourceFile(name, true))
			_shadowRot[i] = graphics->loadPaletteBitmap(file);
	}
}

Common::Array<PFrame> Jack::loadAnimation(const char *id, const int frames) {
	Common::Array<PFrame> anim;

	ResourceManager *resources = _vm->getResourceManager();
	GraphicsManager *graphics = _vm->getGraphicsManager();
	
	bool army = _vm->getVariable("JACKISWOJ") != 0;
	const char *w = (army) ? "W" : "";

	Common::String sfb = Common::String::format("%s%s.SFB", id, w);
	Common::File *offsets = resources->loadResourceFile(sfb);
	if (!offsets)
		return Common::Array<PFrame>();

	for (int i = 1; i <= frames; i++) {
		Common::String pbm = Common::String::format("%s%s%d.PBM", id, w, i);
		PFrame frame;
		frame.surface = graphics->loadPaletteBitmap(resources->loadResourceFile(pbm));
		frame.offsetX = offsets->readSint16LE();
		frame.offsetXFlip = offsets->readSint16LE();
		frame.offsetY = offsets->readSint16LE();
		frame.shadowX = 0;
		frame.shadowY = 0;
		frame.shadowX2 = 0;
		frame.shadowY2 = 0;
		anim.push_back(frame);
	}

	delete offsets;
	return anim;
}

Graphics::Surface *Jack::loadFrame(const char *id) {
	ResourceManager *resources = _vm->getResourceManager();
	GraphicsManager *graphics = _vm->getGraphicsManager();

	bool army = _vm->getVariable("JACKISWOJ") != 0;
	const char *w = (army) ? "W" : "";

	Common::String pbm = Common::String::format("%s%s.PBM", id, w);
	return graphics->loadPaletteBitmap(resources->loadResourceFile(pbm));
}

void Jack::loadTurnFrames() {
	ResourceManager *resources = _vm->getResourceManager();
	GraphicsManager *graphics = _vm->getGraphicsManager();

	// FUN_00416a30 loads ROTP01..17 and ROTP.SFB for normal Jack;
	// FUN_00417de0 loads ROTW01..17 and ROTW.SFB for army Jack.
	const bool army = _vm->getVariable("JACKISWOJ") != 0;
	const char *rotPrefix = army ? "ROTW" : "ROTP";

	_framesRot.clear();
	Common::File *rotOffsets = resources->loadResourceFile(Common::String::format("%s.SFB", rotPrefix));
	for (int i = 1; i <= 17; i++) {
		Common::String pbm = Common::String::format("%s%02d.PBM", rotPrefix, i);
		_framesRot.push_back(readPFrame(resources, graphics, pbm, rotOffsets));
	}
	delete rotOffsets;

	_turnGroups.clear();
	_turnGroups.resize(11);

	// OBPL01..32: eight groups of four frames, offsets in OBPL_0..7.SFB.
	for (int group = 0; group < 8; group++) {
		Common::File *offsets = resources->loadResourceFile(Common::String::format("OBPL_%d.SFB", group));
		for (int col = 0; col < 4; col++) {
			const int frame = group * 4 + col + 1;
			Common::String pbm = Common::String::format("OBPL%02d.PBM", frame);
			_turnGroups[group].push_back(readPFrame(resources, graphics, pbm, offsets));
		}
		delete offsets;
	}

	// Group 8: PROPRO1..8, group 9: OBPLBF1..8, group 10: OBPLFB1..8.
	const char *groupPrefixes[3] = { "PROPRO", "OBPLBF", "OBPLFB" };
	for (int g = 0; g < 3; g++) {
		const int group = 8 + g;
		Common::File *offsets = resources->loadResourceFile(Common::String::format("%s.SFB", groupPrefixes[g]));
		for (int i = 1; i <= 8; i++) {
			Common::String pbm = Common::String::format("%s%d.PBM", groupPrefixes[g], i);
			_turnGroups[group].push_back(readPFrame(resources, graphics, pbm, offsets));
		}
		delete offsets;
	}
}

bool Jack::initialize() {
	const int kWalkFrames = 12;
	_framesWalk[kDirectionS] = loadAnimation("FRON", kWalkFrames);
	_framesWalk[kDirectionW] = loadAnimation("PROF", kWalkFrames);
	_framesWalk[kDirectionN] = loadAnimation("BACK", kWalkFrames);
	_framesWalk[kDirectionSW] = loadAnimation("SKFR", kWalkFrames);
	_framesWalk[kDirectionNE] = loadAnimation("SKBA", kWalkFrames);

	Graphics::Surface *s;
	_framesStay[kDirectionS] = { s = loadFrame("SSFR2"), 46, s->w - 46, 264 };
	_framesStay[kDirectionW] = { s = loadFrame("SSPR2"), 23, s->w - 23, 262 };
	_framesStay[kDirectionN] = { s = loadFrame("SSBA2"), 50, s->w - 50, 266 };
	_framesStay[kDirectionSW] = { s = loadFrame("SSSP2"), 36, s->w - 36, 264 };
	_framesStay[kDirectionNE] = { s = loadFrame("SSST2"), 46, s->w - 46, 260 };

	loadTurnFrames();
	loadShadowFrames();
	return true;
}

void Jack::setScene(Scene *scene) {
	_turning = false;
	_turnEntries.clear();
	_turnEntry = 0;
	_turnCol = 0;
	_turnUseIdleCounts = false;
	_turnResumeWalk = false;
	Person::setScene(scene);
}

void Jack::setPosition(const Vector2 &pos) {
	Person::setPosition(pos);
	_vm->getVariable("JACKX") = pos.x;
	_vm->getVariable("JACKY") = pos.y;
}

void Jack::setPerspective(int yMin, int yMax, float scale) {
	_perspYMin = yMin;
	_perspYMax = yMax;
	_scalePersp = scale;
}

void Jack::getOriginalFacing(int &dir, int &sign) const {
	sign = _flipped ? -1 : 1;
	switch (_dir) {
	case kDirectionW:
		dir = 1;
		break;
	case kDirectionN:
		dir = 2;
		break;
	case kDirectionSW:
		dir = 3;
		break;
	case kDirectionNE:
		dir = 4;
		break;
	case kDirectionS:
	default:
		dir = 0;
		sign = 1;
		break;
	}
}

void Jack::setOriginalFacing(int dir, int sign) {
	switch (dir) {
	case 1:
		_dir = kDirectionW;
		_flipped = sign < 0;
		break;
	case 2:
		_dir = kDirectionN;
		_flipped = false;
		break;
	case 3:
		_dir = kDirectionSW;
		_flipped = sign < 0;
		break;
	case 4:
		_dir = kDirectionNE;
		_flipped = sign < 0;
		break;
	case 0:
	default:
		_dir = kDirectionS;
		_flipped = false;
		break;
	}
}

void Jack::getFacingForPoint(const Common::Point &target, int &dir, int &sign) const {
	// FUN_00410440(..., param3=1): same atan2(y/0.3, x) and angle sectors
	// as FUN_00411450 / Person::walkTo.
	const float kScaleY = 0.3f;
	const float kDirAngles[] = { 22.0f, 67.0f, 112.0f, 157.0f, 202.0f, 248.0f, 292.0f, 338.0f };
	float angle = atan2((target.y - _pos.y) / kScaleY, target.x - _pos.x);
	float angleDeg = Math::rad2deg(angle);
	if (angleDeg < 0.0f)
		angleDeg += 360.0f;

	int portDir = kDirectionE; // default sector (338..360 / 0..22)
	for (int i = 0; i < kDirections - 1; i++) {
		if (angleDeg >= kDirAngles[i] && angleDeg <= kDirAngles[i + 1]) {
			portDir = (i + 7) % kDirections;
			break;
		}
	}

	// Resolve intermediate port directions to the loaded Jack sprites exactly
	// like Person::setDirection (NW=3 -> -5, E=6 -> -2, SE=7 -> -1).
	static const int kResolved[8] = { 0, 1, 2, -5, 4, 5, -2, -1 };
	switch (kResolved[portDir]) {
	case 0:
		dir = 0;
		sign = 1;
		break;
	case 1:
		dir = 3;
		sign = 1;
		break;
	case 2:
		dir = 1;
		sign = 1;
		break;
	case 4:
		dir = 2;
		sign = 1;
		break;
	case 5:
		dir = 4;
		sign = 1;
		break;
	case -1:
		dir = 3;
		sign = -1;
		break;
	case -2:
		dir = 1;
		sign = -1;
		break;
	case -5:
		dir = 4;
		sign = -1;
		break;
	default:
		dir = 0;
		sign = 1;
		break;
	}
}

void Jack::setTurnQueue(int count, int group0, int flip0, int group1, int flip1,
		int group2, int flip2, int group3, int flip3) {
	_turnEntries.clear();
	const int groups[4] = { group0, group1, group2, group3 };
	const int flips[4] = { flip0, flip1, flip2, flip3 };
	for (int i = 0; i < count && i < 4; i++) {
		TurnEntry entry;
		entry.group = groups[i];
		entry.flip = flips[i];
		_turnEntries.push_back(entry);
	}
}

void Jack::buildTurnQueue(int oldDir, int oldSign, int newDir, int newSign, bool bVar1, bool rotateInPlace) {
	_turnEntries.clear();
	const int os = oldSign;
	const int ns = newSign;

	// Transcribed in the original order from FUN_00411450 (0x4119d8..0x4123dc).
	// Each matching branch replaces the queue, matching FUN_00410760 calls.
	if (oldDir == 0 && newDir == 1) {
		if (bVar1)
			setTurnQueue(2, 2, -ns, 3, -ns);
		else
			setTurnQueue(2, 17, ns, 18, ns);
	}
	if (oldDir == 2 && newDir == 1) {
		if (bVar1)
			setTurnQueue(2, 6, ns, 7, ns);
		else
			setTurnQueue(2, 13, ns, 14, ns);
	}
	if (oldDir == 1 && newDir == 2) {
		if (bVar1)
			setTurnQueue(2, 4, -os, 5, -os);
		else
			setTurnQueue(2, 19, os, 20, os);
	}
	if (oldDir == 1 && newDir == 0) {
		if (bVar1)
			setTurnQueue(2, 0, os, 1, os);
		else
			setTurnQueue(2, 15, os, 16, os);
	}
	if (oldDir == 4 && newDir == 4 && os * ns == -1) {
		if (bVar1)
			setTurnQueue(2, 5, os, 6, os);
		else
			setTurnQueue(2, 20, ns, 13, os);
	}
	if (oldDir == 3 && newDir == 4 && os * ns == -1) {
		if (bVar1)
			setTurnQueue(2, 3, ns, 4, ns);
		else
			setTurnQueue(2, 18, -ns, 19, -ns);
	}
	if (oldDir == 4 && newDir == 3 && os * ns == -1) {
		if (bVar1)
			setTurnQueue(2, 7, ns, 0, ns);
		else
			setTurnQueue(2, 14, ns, 15, ns);
	}
	if (oldDir == 3 && newDir == 3 && os * ns == -1) {
		if (bVar1)
			setTurnQueue(2, 1, os, 2, os);
		else
			setTurnQueue(2, 16, os, 17, ns);
	}
	if (oldDir == 1 && newDir == 3) {
		if (bVar1)
			setTurnQueue(1, 0, ns);
		else
			setTurnQueue(1, 15, ns);
	}
	if (oldDir == 3 && newDir == 0) {
		if (bVar1)
			setTurnQueue(1, 1, os);
		else
			setTurnQueue(1, 16, os);
	}
	if (oldDir == 0 && newDir == 3) {
		if (bVar1)
			setTurnQueue(1, 2, -ns);
		else
			setTurnQueue(1, 17, ns);
	}
	if (oldDir == 3 && newDir == 1) {
		if (bVar1)
			setTurnQueue(1, 3, -ns);
		else
			setTurnQueue(1, 18, ns);
	}
	if (oldDir == 1 && newDir == 4) {
		if (bVar1)
			setTurnQueue(1, 4, ns);
		else
			setTurnQueue(1, 19, -ns);
	}
	if (oldDir == 4 && newDir == 2) {
		if (bVar1)
			setTurnQueue(1, 5, os);
		else
			setTurnQueue(1, 20, -os);
	}
	if (oldDir == 2 && newDir == 4) {
		if (bVar1)
			setTurnQueue(1, 6, -ns);
		else
			setTurnQueue(1, 13, -ns);
	}
	if (oldDir == 4 && newDir == 1 && os * ns == -1) {
		if (bVar1)
			setTurnQueue(1, 7, ns);
		else
			setTurnQueue(1, 14, ns);
	}
	if (oldDir == 1 && newDir == 1) {
		if (bVar1) {
			if (ns == -1 && os == 1)
				setTurnQueue(1, 8, -1);
			else if (ns == 1 && os == -1)
				setTurnQueue(1, 8, 1);
		} else if (ns == -1 && os == 1) {
			setTurnQueue(4, 15, 1, 16, 1, 17, -1, 18, -1);
		} else if (ns == 1 && os == -1) {
			setTurnQueue(4, 19, -1, 20, -1, 13, 1, 14, 1);
		}
	}
	if (oldDir == 0 && newDir == 2) {
		if (bVar1)
			setTurnQueue(1, 10, 1);
		else
			setTurnQueue(4, 17, 1, 18, 1, 19, 1, 20, 1);
	}
	if (oldDir == 2 && newDir == 0) {
		if (bVar1)
			setTurnQueue(1, 9, 1);
		else
			setTurnQueue(4, 13, 1, 14, 1, 15, 1, 16, 1);
	}
	if (oldDir == 4 && newDir == 3 && os * ns == 1) {
		// FUN_004108a0 (in-place rotation) starts at group 13 here, while
		// FUN_00411450 (walking turn) prepends the OBPL group 20.
		if (rotateInPlace)
			setTurnQueue(3, 13, ns, 14, ns, 15, ns);
		else
			setTurnQueue(4, 20, -ns, 13, ns, 14, ns, 15, ns);
	}
	if (oldDir == 3 && newDir == 4 && os * ns == 1)
		setTurnQueue(4, 16, ns, 17, -ns, 18, -ns, 19, -ns);
	if (oldDir == 1 && newDir == 4 && os * ns == 1)
		setTurnQueue(3, 19, ns, 20, ns, 13, -ns);
	if (oldDir == 1 && newDir == 3 && os * ns == -1)
		setTurnQueue(3, 15, os, 16, os, 17, ns);
	if (oldDir == 0 && newDir == 4)
		setTurnQueue(3, 17, -ns, 18, -ns, 19, -ns);
	if (oldDir == 2 && newDir == 3)
		setTurnQueue(3, 13, ns, 14, ns, 15, ns);
	if (oldDir == 3 && newDir == 2)
		setTurnQueue(3, 18, os, 19, os, 20, os);
	if (oldDir == 3 && newDir == 1 && os * ns == -1)
		setTurnQueue(3, 16, -ns, 17, ns, 18, ns);
	if (oldDir == 4 && newDir == 1 && os * ns == 1)
		setTurnQueue(3, 20, -ns, 13, ns, 14, ns);
	if (oldDir == 4 && newDir == 0)
		setTurnQueue(3, 14, -os, 15, -os, 16, -os);
}

const PFrame *Jack::getTurnFrame(int group, int col) const {
	if (col < 0)
		return nullptr;

	if (group >= 0 && group < 11) {
		if (group >= (int)_turnGroups.size())
			return nullptr;
		const Common::Array<PFrame> &frames = _turnGroups[group];
		if (col >= (int)frames.size())
			return nullptr;
		return &frames[col];
	}

	if (group >= 13 && group <= 20 && col >= 0 && col < 4) {
		const int index = kRotGroupFrames[group - 13][col];
		if (index >= 0 && index < (int)_framesRot.size())
			return &_framesRot[index];
	}
	return nullptr;
}

void Jack::applyTurnDelta(int group, int flip) {
	if (group < 0 || group > 10)
		return;

	// The original applies the group delta when the final subframe of the
	// group is finished, using the current perspective scale (DAT_00503700).
	calcDrawScale();
	Vector2 pos = getPosition();
	pos.x += kTurnDeltaX[group] * flip * _scaleDraw;
	pos.y += kTurnDeltaY[group] * _scaleDraw;
	setPosition(pos);
}

void Jack::drawTurnFrame(Scene *scene) {
	if (!_turning || _turnEntry >= _turnEntries.size())
		return;

	const TurnEntry &entry = _turnEntries[_turnEntry];
	const PFrame *frame = getTurnFrame(entry.group, _turnCol);
	if (frame == nullptr)
		return;

	// FUN_0042b660 draws the body from the 6a3978 frame table using the SFB
	// offsets in 7c6070 (the extra tables 5033c8/503478/503763/8fbb07 belong
	// to the SHROT rotation-shadow path handled by FUN_00427ab0).
	drawAt(*frame, entry.flip < 0, Vector2());
	if (scene != nullptr)
		scene->zSort(this);
}

bool Jack::advanceTurn() {
	if (!_turning || _turnEntry >= _turnEntries.size()) {
		_turning = false;
		return false;
	}

	const TurnEntry entry = _turnEntries[_turnEntry];
	const int count = turnFrameCount(entry.group, _turnUseIdleCounts);
	_turnCol++;
	if (_turnCol < count)
		return true;

	if (entry.group >= 0 && entry.group < 11)
		applyTurnDelta(entry.group, entry.flip);

	_turnEntry++;
	_turnCol = 0;
	if (_turnEntry >= _turnEntries.size()) {
		_turning = false;
		_turnEntries.clear();
		_turnEntry = 0;
		return false;
	}
	return true;
}

void Jack::update(uint32 time, Scene *scene) {
	if (_turning) {
		const int kMaxCatchUpSteps = 3;
		const uint32 delay = _delay ? _delay : 1;
		int steps = 0;
		bool finishedTurn = false;

		while (_turning && time >= _time + delay && steps < kMaxCatchUpSteps) {
			_time += delay;
			if (!advanceTurn()) {
				finishedTurn = true;
				break;
			}
			drawTurnFrame(scene);
			steps++;
		}

		if (_turning && time >= _time + delay)
			_time = (time > delay) ? time - delay : 0;

		if (_turning)
			return;

		if (finishedTurn && _turnResumeWalk) {
			// OBPL/PROPRO walking turns move Jack along an arc. The original
			// b660 calls FUN_00411450 again when the queue finishes, which
			// recomputes the velocity towards the target from the new position.
			const float kScaleY = 0.3f;
			const float angle = atan2((_dest.y - _pos.y) / kScaleY, _dest.x - _pos.x);
			_walk.x = cos(angle) * _walkSpeed;
			_walk.y = sin(angle) * _walkSpeed * kScaleY;
		}
		_turnResumeWalk = false;
	}

	Person::update(time, scene);
}

void Jack::walkTo(const Common::Point &dest, uint32 time, int dir) {
	const int kJackDirections[] = { 0, 3, 1, -4, 2, 4, -1, -3 };
	if (dir != kDirectionNone) {
		for (int i = 0; i < kDirections; i++) {
			if (dir == kJackDirections[i]) {
				dir = i;
				break;
			}
		}
	}

	// Original FUN_00411450 early-out: if already within 15*scale px in X and
	// 6*scale px in Y of the destination, snap to the exact destination and
	// keep the current facing instead of starting a walk/turn. Without this
	// a repeated WalkTo to the current position computes atan2(0,0), starts
	// walking and moves Jack one extra step away.
	if (dir == kDirectionNone) {
		calcDrawScale();
		const int dx = ABS((int)((float)dest.x - _pos.x));
		const int dy = ABS((int)((float)dest.y - _pos.y));
		if ((float)dx < 15.0f * _scaleDraw && (float)dy < 6.0f * _scaleDraw) {
			// Original FUN_00411450 restores the previous direction/sign
			// and snaps the position, but does not clear the active insertion
			// state. Clearing it here made Jack's shadow switch between the
			// insertion CIEN1 mask and the directional stay mask on repeated
			// WalkTo calls (e.g. knocking at the SC026 door in place).
			_dest = dest;
			_prevFacing = _flipped ? -1 : 1;
			_walk = Vector2(0, 0);
			_turning = false;
			_turnEntries.clear();
			_turnEntry = 0;
			_turnCol = 0;
			_turnUseIdleCounts = false;
			_turnResumeWalk = false;
			setPosition(Vector2((float)dest.x, (float)dest.y));
			draw(_framesStay[_dir], _flipped);
			return;
		}
	}

	const bool wasActive = _turning || isWalking();
	int oldDir = 0;
	int oldSign = 1;
	getOriginalFacing(oldDir, oldSign);

	Person::walkTo(dest, time, dir);

	int newDir = 0;
	int newSign = 1;
	getOriginalFacing(newDir, newSign);

	const bool army = _vm->getVariable("JACKISWOJ") != 0;
	const bool pointRotate = (_vm->getScene() != nullptr) && _vm->getScene()->isPointRotate();
	// Original FUN_00411450: bVar1 is true only while already moving,
	// POINTROTATE is 0 and the army flag (DAT_008fbae9) is clear.
	const bool bVar1 = wasActive && !pointRotate && !army;

	_turning = false;
	_turnEntry = 0;
	_turnCol = 0;
	_turnEntries.clear();
	_turnUseIdleCounts = false;
	_turnResumeWalk = false;
	buildTurnQueue(oldDir, oldSign, newDir, newSign, bVar1);

	if (!_turnEntries.empty()) {
		_turning = true;
		_turnResumeWalk = true;
		drawTurnFrame(_vm->getScene());
	}
}

bool Jack::turnToward(const Common::Point &target, uint32 time, bool requireShown) {
	if (requireShown && !_shown)
		return false;

	int oldDir = 0, oldSign = 1;
	int newDir = 0, newSign = 1;
	getOriginalFacing(oldDir, oldSign);
	getFacingForPoint(target, newDir, newSign);

	const bool wasWalking = isWalking();
	if (oldDir == newDir && oldSign == newSign) {
		if (_turning) {
			_walk = Vector2(0, 0);
			_turnResumeWalk = false;
			return true;
		}
		if (wasWalking) {
			// Handler else branch calls FUN_00415090(dir): stop and show the
			// standing frame in the current direction.
			stay();
		}
		return false;
	}

	// FUN_00410440 updates the logical facing first; FUN_004108a0 clears the
	// walking flag and starts an in-place ROTP turn sequence (param5 == 0).
	_walk = Vector2(0, 0);
	setOriginalFacing(newDir, newSign);

	_turning = false;
	_turnEntries.clear();
	_turnEntry = 0;
	_turnCol = 0;
	buildTurnQueue(oldDir, oldSign, newDir, newSign, false, true);
	if (_turnEntries.empty()) {
		_turnResumeWalk = false;
		return false;
	}

	_turning = true;
	_turnUseIdleCounts = true;
	_turnResumeWalk = false;
	_time = time;
	drawTurnFrame(_vm->getScene());
	return true;
}

bool Jack::rotateTo(const Common::Point &target, uint32 time) {
	// Original case 0x76 requires DAT_0085cd8a != 0: Jack must already have
	// been shown/drawn in the scene.
	return turnToward(target, time, true);
}

bool Jack::lookTo(const Common::Point &target, uint32 time) {
	// Original case 0x60 performs the same FUN_00410440/FUN_004108a0 or
	// FUN_00415090 branch as ROTATETO, but has no DAT_0085cd8a check and
	// does not set the waiting flag in FUN_0041a2c0 (it completes at once).
	return turnToward(target, time, false);
}

bool Jack::getShadowMask(ShadowMask &mask) {
	mask.surface = nullptr;
	mask.anchorX = 0;
	mask.anchorY = 0;
	mask.offsetX = 0.0f;
	mask.offsetY = 0.0f;
	mask.flipped = false;

	int dir = 0;
	int sign = 1;
	getOriginalFacing(dir, sign);

	if (_turning && _turnEntry < _turnEntries.size()) {
		const TurnEntry &entry = _turnEntries[_turnEntry];
		const int group = entry.group;
		const int col = _turnCol;

		if (group >= 13 && group <= 20) {
			if (col < 0 || col > 3)
				return false;
			const int frameIndex = kRotGroupFrames[group - 13][col];
			if (frameIndex < 0 || frameIndex >= 17 || _shadowRot[frameIndex] == nullptr)
				return false;
			calcDrawScale();
			mask.surface = _shadowRot[frameIndex];
			mask.anchorX = kShadowRotAnchorX;
			mask.anchorY = kShadowRotAnchorY;
			mask.offsetY = kShadowRotOffsetY[group - 13] * _scaleDraw;
			// Original ROTP draw call passes param3 = +1 when DAT_007c483e == 1
			// and -1 otherwise; FUN_0046dda0 mirrors the mask for negative sign.
			mask.flipped = (entry.flip != 1);
			return true;
		}

		if (group >= 0 && group <= 10) {
			if (col < 0 || col > 7 || dir < 0 || dir > 4)
				return false;
			const int frame = (group == 8) ? 6 : 3;
			const int canonical = canonicalShadowDirection(dir, sign);
			if (_shadowWalk[dir][frame] == nullptr)
				return false;
			calcDrawScale();
			mask.surface = _shadowWalk[dir][frame];
			mask.anchorX = kShadowAnchorStaticX[canonical];
			mask.anchorY = kShadowAnchorStaticY[canonical];
			// DAT_007c483e controls the x offset sign; DAT_00503780 still
			// controls the mask mirroring passed as param3 to FUN_00427ab0.
			const int offsetSign = (entry.flip == 1) ? 1 : -1;
			mask.offsetX = offsetSign * kShadowTurnX[group][col] * _scaleDraw;
			mask.offsetY = kShadowTurnY[group][col] * _scaleDraw;
			mask.flipped = (sign < 0);
			return true;
		}
		return false;
	}

	// Jack insertions keep their existing insertion-shadow path.
	if (_ins != nullptr)
		return false;

	if (dir < 0 || dir > 4)
		return false;
	const int canonical = canonicalShadowDirection(dir, sign);

	if (isWalking()) {
		int frame = _curFrame;
		if (frame < 0)
			frame = 0;
		if (frame > 11)
			frame = 11;
		if (_shadowWalk[dir][frame] == nullptr)
			return false;
		mask.surface = _shadowWalk[dir][frame];
		mask.anchorX = kShadowAnchorWalkX[canonical];
		mask.anchorY = kShadowAnchorWalkY[canonical];
		mask.flipped = (sign < 0);
		return true;
	}

	// Standing/stay pose uses shadow frame 3 from the direction set and the
	// static anchor table (original FUN_00414680/FUN_00415090/FUN_00415900).
	if (_shadowWalk[dir][3] == nullptr)
		return false;
	mask.surface = _shadowWalk[dir][3];
	mask.anchorX = kShadowAnchorStaticX[canonical];
	mask.anchorY = kShadowAnchorStaticY[canonical];
	mask.flipped = (sign < 0);
	return true;
}

void Jack::stay(int dir) {
	// STAY redraws Jack's normal standing frame (FUN_00415090) and its
	// directional shadow. The previous insertion frame (if any) is no
	// longer displayed, so its ICS shadow anchors and second shadow must
	// stop being used (SC024: Stay L after the inspector leaves).
	_ins = nullptr;
	_turning = false;
	_turnEntries.clear();
	_turnEntry = 0;
	_turnCol = 0;
	_turnUseIdleCounts = false;
	_turnResumeWalk = false;

	Person::stay(dir);
	if (dir == kDirectionNone) {
		dir = _dir;
	} else {
		setDirection(dir);
	}
	draw(_framesStay[_dir], _flipped);
}

} // End of namespace Orlando
