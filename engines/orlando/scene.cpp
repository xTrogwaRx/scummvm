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
#include "common/file.h"
#include "graphics/surface.h"

#include <math.h>

#include "orlando/scene.h"
#include "orlando/orlando.h"
#include "orlando/util.h"
#include "orlando/resource.h"
#include "orlando/text_parser.h"
#include "orlando/graphics.h"
#include "orlando/element.h"
#include "orlando/dialog.h"
#include "orlando/face.h"
#include "orlando/person.h"
#include "orlando/area.h"
#include "orlando/animation.h"
#include "orlando/insertion.h"
#include "orlando/film.h"
#include "orlando/macro.h"
#include "orlando/sound.h"
#include "orlando/jack.h"
#include "orlando/window.h"
#include "orlando/mouse.h"
#include "orlando/inventory.h"

namespace Orlando {

/** Deletes all pointers in a container. */
template <typename K, typename V>
inline void deleteAll(Common::HashMap<K, V*> &container) {
	for (typename Common::HashMap<K, V*>::const_iterator i = container.begin(); i != container.end(); ++i) {
		delete i->_value;
	}
}

namespace {

// Original FUN_00406810 character table at 0x502bb0. The 8086 code indexes
// it with a signed byte (movsx), so bytes >= 0x80 map below 0x502bb0; the
// arrays below are the full 256-entry signed lookup, identical in EN/RU EXEs.
static const uint8 kCursorMouthCode[256] = {
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 4, 0, 1, 2, 4, 1, 1, 1, 2, 1, 1, 2, 0, 1, 4,
	0, 1, 1, 1, 1, 3, 0, 0, 1, 2, 1, 0, 0, 0, 0, 0,
	0, 4, 0, 1, 2, 4, 1, 1, 1, 2, 1, 1, 2, 0, 1, 4,
	0, 1, 1, 1, 1, 3, 0, 0, 1, 2, 1, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 66, 0, 1, 0, 1, 0, 1, 0,
	1, 0, 244, 84, 66, 101, 145, 0, 158, 0, 185, 0, 54, 70, 90, 111,
	74, 49, 121, 90, 71, 80, 0, 128, 3, 3, 1, 2, 2, 1, 6, 0
};

static const uint8 kCursorMouthCount[256] = {
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1,
	2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 2, 1,
	1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 2, 1, 1,
	1, 2, 1, 1, 1, 2, 1, 1, 1, 2, 1, 1, 1, 1, 1, 2,
	1, 1, 1, 1, 1, 2, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1,
	1, 2, 1, 1, 1, 2, 1, 1, 1, 2, 1, 1, 1, 1, 1, 2,
	1, 1, 1, 1, 1, 2, 1, 1, 1, 2, 1, 1, 1, 1, 1, 1,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 69, 0, 0, 0, 0, 0,
	0, 0, 253, 60, 96, 60, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
	0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 3, 4, 4, 3, 0, 0
};

// Original DAT_005036cc used by FUN_00406750 when a TALK has no voice.
static const uint8 kFallbackMouthSequence[] = { 0, 2, 4, 3, 1, 2, 4, 3, 1, 3 };

Common::Array<byte> buildTalkMouthPattern(const Common::String &text, bool hasVoice) {
	Common::Array<byte> pattern;
	if (!hasVoice) {
		// FUN_00406750: length = strlen(text), pattern[i] = DAT_005036cc[i % 10].
		for (uint32 i = 0; i < text.size(); ++i)
			pattern.push_back(kFallbackMouthSequence[i % ARRAYSIZE(kFallbackMouthSequence)]);
		return pattern;
	}

	// FUN_00406810: two leading zero frames, per-character mouth runs from
	// the signed-byte table, then ten trailing zero frames.
	pattern.push_back(0);
	pattern.push_back(0);
	for (uint32 i = 0; i < text.size(); ++i) {
		const signed char c = (signed char)text[i];
		const int index = (c < 0) ? 256 + (int)c : (int)c;
		const uint8 code = kCursorMouthCode[index];
		const uint8 count = kCursorMouthCount[index];
		for (uint8 j = 0; j < count; ++j)
			pattern.push_back(code);
	}
	for (int i = 0; i < 10; ++i)
		pattern.push_back(0);
	return pattern;
}

// Original SETSHIFTX / background '+' shift clamp: 0..376, rounded down
// to a multiple of 4.
int normalizeShiftX(int value) {
	if (value < 0)
		return 0;
	if (value > 0x178)
		value = 0x178;
	const int remainder = value % 4;
	if (remainder != 0)
		value -= remainder;
	return value;
}

// SETSCROLLX1 only clamps negative values to 0 and aligns down to 4
// (FUN_0041a2c0 case 0x30); SETSCROLLX2 also caps at 376 (case 0x31).
int normalizeScrollX1(int value) {
	if (value < 0)
		return 0;
	const int remainder = value % 4;
	if (remainder != 0)
		value -= remainder;
	return value;
}

} // End of anonymous namespace

Scene::Scene(OrlandoEngine *vm, const Common::String &id) : _vm(vm), _id(id), _pak(nullptr), _pakEx(nullptr), _background(nullptr),
	_scrollX(0), _scrollX1(0), _scrollX2(0x178), _scrollMarginL(0x78), _scrollMarginR(0x78), _scrollDir(0), _scrollEnabled(false),
	_posScrollLeftX(-1000), _posScrollLeftY(-1000), _posScrollRightX(-1000), _posScrollRightY(-1000),
	_scrollReturnCursor(0), _scrollMoved(false), _scrollPrevMoved(false), _scrollLastTime(0), _scrollAccumulator(0),
	_brightness(1.0f), _pointRotate(0), _scriptLocked(false), _saveable(true),
	_activeFilm(nullptr), _faceLeft(nullptr), _faceRight(nullptr), _activeDialog(nullptr), _talkDialog(nullptr), _talkEndTime(0), _talkCursorEndTime(0), _talkActive(false), _talkFaceSide(0), _leftBlinkActive(false), _rightBlinkActive(false), _leftBlinkStep(0), _rightBlinkStep(0), _leftMirrored(true), _dialogPressedOption(-1), _dialogSelectTime(0), _talkRefusal(false), _itemRefusalIndex(0), _talkColor(0), _talkFaceFill(0), _talkWidth(0), _fixedTalkPos(0, 0), _talkAlign(Graphics::kTextAlignLeft), _talkBottom(false), _talkVisible(false), _pendingHideFace(false), _pendingHideFaceSide(0), _shadowSurface(nullptr), _shadowFrameTime(0), _shadowOne(false), _periodicTimer(2999), _periodicLastTime(0), _periodicAccumulator(0), _activeMacroAtPending(false), _activeMacroAtCounter(0), _activeMacroAtDelay(0) {
	debug("Scene: Loading %s", id.c_str());
}

void Scene::setShiftX(int shiftX) {
	_scrollX = normalizeShiftX(shiftX);
}

void Scene::setScrollX1(int x) {
	_scrollX1 = normalizeScrollX1(x);
}

void Scene::setScrollX2(int x) {
	_scrollX2 = normalizeShiftX(x);
}

void Scene::setPosScroll(bool right, int x, int y) {
	if (right) {
		_posScrollRightX = x;
		_posScrollRightY = y;
	} else {
		_posScrollLeftX = x;
		_posScrollLeftY = y;
	}
}

// Original FUN_0042ae80 (called from main loop when scroll-left cursor mode
// 0x14 stays at the screen edge): sets the scroll direction and, when Jack is
// past the R scroll point, walks him to the L point.
void Scene::scrollCallbackLeft(uint32 time) {
	if (!_vm->getMouse()->isModeSwitchEnabled())
		return;
	Jack *jack = _vm->getJack();
	if (jack != nullptr && !jack->isTurning() &&
			_posScrollLeftX > -1000 && _posScrollRightX > -1000) {
		if (jack->getPosition().x > (float)_posScrollRightX)
			startJackWalk(Common::Point(_posScrollLeftX, _posScrollLeftY), time, true);
	}
	_scrollDir = -1;
}

// Original FUN_0042af40: mirror image of scrollCallbackLeft for mode 0x15.
void Scene::scrollCallbackRight(uint32 time) {
	if (!_vm->getMouse()->isModeSwitchEnabled())
		return;
	Jack *jack = _vm->getJack();
	if (jack != nullptr && !jack->isTurning() &&
			_posScrollLeftX > -1000 && _posScrollRightX > -1000) {
		if (jack->getPosition().x < (float)_posScrollLeftX)
			startJackWalk(Common::Point(_posScrollRightX, _posScrollRightY), time, true);
	}
	_scrollDir = 1;
}

void Scene::updateScrollCursor(uint32 time) {
	Mouse *mouse = _vm->getMouse();
	const bool isSpecialScene = _id.equalsIgnoreCase("SC000D") || _id.equalsIgnoreCase("SC008B");
	if (isSpecialScene)
		return;

	// Original 0x42fae3..0x42fbc5: normal '+' scenes switch to the SCLF/SCRG
	// cursor when the hardware mouse enters the left 30 px / right 30 px
	// screen edge and scrolling is possible in that direction.
	const int rawWorldMouseX = mouse->getRawPosition().x + _scrollX;
	const bool dialogueActive = !mouse->isModeSwitchEnabled();
	CursorMode cursor = mouse->getCursor();

	if (cursor != kCursorItem && cursor != kCursorScrollLeft && cursor != kCursorScrollRight &&
			_scrollEnabled && !dialogueActive) {
		if (rawWorldMouseX < _scrollX + 30 && _scrollX > _scrollX1) {
			_scrollReturnCursor = (int)cursor;
			mouse->setCursor(kCursorScrollLeft);
			cursor = kCursorScrollLeft;
		} else if (rawWorldMouseX > _scrollX + 610 && _scrollX < _scrollX2) {
			_scrollReturnCursor = (int)cursor;
			mouse->setCursor(kCursorScrollRight);
			cursor = kCursorScrollRight;
		}
	}

	// Original 0x42fbc5..0x42fd0e: while a scroll cursor is active, restore
	// the previous cursor once the mouse leaves the edge zone or the camera
	// can no longer move (875f08/7cc500 transition). The SETPOSSCROLL
	// callbacks run only while the left mouse button is held down: the main
	// loop checks DAT_009d7a30 (set by WM_LBUTTONDOWN 0x201, cleared by
	// WM_LBUTTONUP 0x202 in FUN_0044ff80) at 0x42fc2d / 0x42fcd5.
	const bool scrollClicked = mouse->getLeftButton() == kButtonPressed;
	bool restoreCursor = false;
	bool callLeft = false;
	bool callRight = false;
	if (cursor == kCursorScrollLeft) {
		if (rawWorldMouseX > _scrollX + 30)
			restoreCursor = true;
		else if (_scrollPrevMoved && !_scrollMoved)
			restoreCursor = true;
		else if (scrollClicked)
			callLeft = true;
	} else if (cursor == kCursorScrollRight) {
		if (rawWorldMouseX < _scrollX + 610)
			restoreCursor = true;
		else if (_scrollPrevMoved && !_scrollMoved)
			restoreCursor = true;
		else if (scrollClicked)
			callRight = true;
	}

	if (cursor == kCursorScrollLeft || cursor == kCursorScrollRight) {
		if (restoreCursor)
			mouse->setCursor((CursorMode)_scrollReturnCursor);
		else if (callLeft)
			scrollCallbackLeft(time);
		else if (callRight)
			scrollCallbackRight(time);
		_scrollPrevMoved = _scrollMoved;
	}
}

namespace {

// Original FUN_0047dee0: sqrt(dx^2 + (3*dy)^2), truncated to int.
int chkDistanceWeighted(int x1, int y1, int x2, int y2) {
	const long long dx = (long long)x2 - x1;
	const long long dy = (long long)y2 - y1;
	return (int)sqrt((double)(dx * dx + (3 * dy) * (3 * dy)));
}

// Original FUN_0047de70: plain Euclidean distance, truncated to int.
int chkDistancePlain(int x1, int y1, int x2, int y2) {
	const long long dx = (long long)x2 - x1;
	const long long dy = (long long)y2 - y1;
	return (int)sqrt((double)(dx * dx + dy * dy));
}

const double kPathPi = 3.14159265358979323846;

int pathDistance(const Common::Point &a, const Common::Point &b) {
	return chkDistancePlain(a.x, a.y, b.x, b.y);
}

bool pathPointEqual(const Common::Point &a, const Common::Point &b) {
	return a.x == b.x && a.y == b.y;
}

// Original FUN_0047dde0: orientation/turn test of three points.
long long pathTurn(const Common::Point &a, const Common::Point &b, const Common::Point &c) {
	return (long long)(b.x - a.x) * (c.y - b.y) -
		(long long)(c.x - b.x) * (b.y - a.y);
}

float pathPointLineDistance(const Common::Point &p, const Common::Point &a, const Common::Point &b) {
	const double dx = (double)b.x - a.x;
	const double dy = (double)b.y - a.y;
	const double len = sqrt(dx * dx + dy * dy);
	if (len < 0.0001)
		return (float)sqrt((double)(p.x - a.x) * (p.x - a.x) + (double)(p.y - a.y) * (p.y - a.y));
	return (float)(fabs((double)(p.x - a.x) * dy - (double)(p.y - a.y) * dx) / len);
}

Common::Point pathProjectToLine(const Common::Point &p, const Common::Point &a, const Common::Point &b) {
	const double dx = (double)b.x - a.x;
	const double dy = (double)b.y - a.y;
	const double len2 = dx * dx + dy * dy;
	if (len2 < 0.0001)
		return a;
	const double t = (((double)p.x - a.x) * dx + ((double)p.y - a.y) * dy) / len2;
	return Common::Point((int)(a.x + t * dx), (int)(a.y + t * dy));
}

// Segment intersection matching original 459060/403660 rounding (truncated).
bool pathSegmentIntersection(const Common::Point &a, const Common::Point &b,
		const Common::Point &c, const Common::Point &d,
		Common::Point &out, double *outT = nullptr) {
	const long long rx = (long long)b.x - a.x;
	const long long ry = (long long)b.y - a.y;
	const long long sx = (long long)d.x - c.x;
	const long long sy = (long long)d.y - c.y;
	const long long denom = rx * sy - ry * sx;
	if (denom == 0)
		return false;
	const long long cx = (long long)c.x - a.x;
	const long long cy = (long long)c.y - a.y;
	const long long tNum = cx * sy - cy * sx;
	const long long uNum = cx * ry - cy * rx;
	if (denom > 0) {
		if (tNum < 0 || tNum > denom || uNum < 0 || uNum > denom)
			return false;
	} else {
		if (tNum > 0 || tNum < denom || uNum > 0 || uNum < denom)
			return false;
	}
	const double t = (double)tNum / (double)denom;
	out.x = (int)((double)a.x + (double)rx * t);
	out.y = (int)((double)a.y + (double)ry * t);
	if (outT != nullptr)
		*outT = t;
	return true;
}

bool pathQuadIsValidObstacle(const Quad &quad) {
	return pathTurn(quad.p[0], quad.p[1], quad.p[2]) > 0 &&
		pathTurn(quad.p[1], quad.p[2], quad.p[3]) > 0 &&
		pathTurn(quad.p[2], quad.p[3], quad.p[0]) > 0;
}

// Inclusive point-in-triangle test used by the path search so shared triangle
// edges/vertices stay usable portals between adjacent walk regions.
bool pathTriangleContains(const Triangle &tri, const Common::Point &p) {
	const long long a = pathTurn(tri.p[0], tri.p[1], p);
	const long long b = pathTurn(tri.p[1], tri.p[2], p);
	const long long c = pathTurn(tri.p[2], tri.p[0], p);
	const bool hasNeg = a < 0 || b < 0 || c < 0;
	const bool hasPos = a > 0 || b > 0 || c > 0;
	return !(hasNeg && hasPos);
}

// Original FUN_00458730/4589e0 walk-region visibility search. The original
// recursively explores the walk triangles, collecting shared vertices and
// edge intersections between triangles; this implementation follows the same
// branch-and-bound scheme on the port's Triangle walk regions.
struct RegionPathSearch {
	static const int kMaxIterations = 100000;
	const Common::Array<Triangle> &regions;
	Common::Point goal;
	Common::Array<Common::Point> stack;
	Common::Array<Common::Point> bestPath;
	Common::Array<byte> visited;
	int bestCost;
	int iterations;

	RegionPathSearch(const Common::Array<Triangle> &r, const Common::Point &g)
		: regions(r), goal(g), bestCost(0x7fff), iterations(0) {
		visited.resize(r.size());
		for (uint i = 0; i < r.size(); i++)
			visited[i] = 0;
	}

	int regionAt(const Common::Point &p, int start) const {
		for (int i = start; i < (int)regions.size(); i++) {
			if (pathTriangleContains(regions[i], p))
				return i;
		}
		return -1;
	}

	bool hasUnvisitedRegion(const Common::Point &p) const {
		for (int i = 0; i < (int)regions.size(); i++) {
			if (!visited[i] && pathTriangleContains(regions[i], p))
				return true;
		}
		return false;
	}

	void normalizeCandidates(Common::Array<Common::Point> &cands, const Common::Point &current) {
		if (cands.empty())
			return;
		// Original FUN_004593f0 removes candidates within 2 px of an already
		// kept point and sorts by distance from the current point. Unlike the
		// original blend-to-centroid step, exact shared vertices/intersections
		// are kept here so small overlapping walk triangles remain connected.
		Common::Array<Common::Point> kept;
		for (uint i = 0; i < cands.size(); i++) {
			bool duplicate = false;
			for (uint k = 0; k < kept.size(); k++) {
				if (pathDistance(kept[k], cands[i]) <= 2) {
					duplicate = true;
					break;
				}
			}
			if (!duplicate)
				kept.push_back(cands[i]);
		}
		cands = kept;
		const int n = (int)cands.size();
		for (int pass = 0; pass < n; pass++) {
			for (int j = 0; j + 1 < n; j++) {
				if (pathDistance(current, cands[j + 1]) < pathDistance(current, cands[j])) {
					Common::Point tmp = cands[j];
					cands[j] = cands[j + 1];
					cands[j + 1] = tmp;
				}
			}
		}
	}

	void explore(const Common::Point &current, int prevCost) {
		if (++iterations > kMaxIterations || stack.size() >= 100)
			return;
		int pathCost = prevCost;
		if (!stack.empty())
			pathCost += pathDistance(stack.back(), current);
		stack.push_back(current);
		const int heuristic = pathDistance(current, goal);
		if (pathCost + heuristic < bestCost) {
			int regionIdx = regionAt(current, 0);
			while (regionIdx >= 0) {
				const int i = regionIdx;
				if (!visited[i]) {
					visited[i] = 1;
					const Triangle &tri = regions[i];
					if (regionAt(goal, i) == i) {
						const int newCost = pathCost + heuristic;
						if (newCost < bestCost) {
							bestCost = newCost;
							bestPath = stack;
							bestPath.push_back(goal);
						}
						visited[i] = 0;
						break;
					}

					// Intersections of the current->goal line with this triangle's edges.
					for (int k = 0; k < 3; k++) {
						Common::Point inter;
						if (pathSegmentIntersection(current, goal, tri.p[k], tri.p[(k + 1) % 3], inter)) {
							if (!pathPointEqual(inter, current) && hasUnvisitedRegion(inter))
								explore(inter, pathCost);
						}
					}

					// Shared vertices/edge intersections with every other unvisited triangle.
					Common::Array<Common::Point> cands;
					for (int j = 0; j < (int)regions.size(); j++) {
						if (visited[j])
							continue;
						const Triangle &other = regions[j];
						for (int k = 0; k < 3; k++) {
							const Common::Point &v = other.p[k];
							if (regionAt(v, i) == i)
								cands.push_back(v);
						}
						for (int k = 0; k < 3; k++) {
							const Common::Point &v = tri.p[k];
							if (regionAt(v, j) == j)
								cands.push_back(v);
						}
						for (int a = 0; a < 3; a++) {
							for (int b = 0; b < 3; b++) {
								Common::Point inter;
								if (pathSegmentIntersection(tri.p[a], tri.p[(a + 1) % 3],
										other.p[b], other.p[(b + 1) % 3], inter))
									cands.push_back(inter);
							}
						}
					}
					normalizeCandidates(cands, current);
					for (uint k = 0; k < cands.size(); k++) {
						if (!pathPointEqual(cands[k], current) && hasUnvisitedRegion(cands[k]))
							explore(cands[k], pathCost);
					}
					visited[i] = 0;
				}
				regionIdx = regionAt(current, i + 1);
			}
		}
		stack.pop_back();
	}
};

} // End of anonymous namespace

bool Scene::getShadowShift(const Common::String &id, int &x, int &y) const {
	x = 0;
	y = 0;
	Common::HashMap<Common::String, ShadowState>::const_iterator i = _shadows.find(id);
	if (i == _shadows.end())
		return false;
	x = i->_value.shiftX;
	y = i->_value.shiftY;
	return true;
}

bool Scene::isPointInElementWalkRegion(int x, int y) const {
	const Common::Point point(x, y);
	for (Common::HashMap<Common::String, Element*>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
		if (i->_value != nullptr && i->_value->getWalkRegion().contains(point))
			return true;
	}
	return false;
}

bool Scene::isPointInWalkRegion(int x, int y) const {
	const Common::Point point(x, y);
	for (Common::Array<Triangle>::const_iterator i = _walkRegions.begin(); i != _walkRegions.end(); ++i) {
		if (i->contains(point))
			return true;
	}
	return false;
}

bool Scene::isCheckDistanceGuardActive() {
	Jack *jack = _vm->getJack();
	if (jack == nullptr)
		return false;
	jack->refreshDrawScale();
	const float threshold = 200.0f * jack->getDrawScale();
	const int jackX = (int)jack->getPosition().x;
	const int jackY = (int)jack->getPosition().y;

	for (Common::HashMap<Common::String, Person*>::const_iterator i = _persons.begin(); i != _persons.end(); ++i) {
		Person *person = i->_value;
		if (person == nullptr || !person->isCheckDistanceEnabled())
			continue;
		person->refreshDrawScale();
		int shiftX = 0, shiftY = 0;
		getShadowShift(i->_key, shiftX, shiftY);
		const Vector2 pos = person->getPosition();
		const float scale = person->getDrawScale();
		const int px = (int)(pos.x + shiftX * scale);
		const int py = (int)(pos.y + shiftY * scale);
		if ((float)chkDistanceWeighted(px, py, jackX, jackY) < threshold)
			return true;
	}
	return false;
}

void Scene::updateCheckDistance(Person *person, uint32 time) {
	if (person == nullptr || _scriptLocked || !person->isCheckDistanceEnabled())
		return;
	Jack *jack = _vm->getJack();
	if (jack == nullptr || person == jack)
		return;

	// Original FUN_0042a780 receives the truncated person position plus
	// SHIFTSHADOWP offsets scaled by the person's perspective scale, and
	// compares the shifted point against Jack's position/scale.
	person->refreshDrawScale();
	jack->refreshDrawScale();
	int shiftX = 0, shiftY = 0;
	getShadowShift(person->getId(), shiftX, shiftY);
	const float personScale = person->getDrawScale();
	const Vector2 pos = person->getPosition();
	const int px = (int)pos.x;
	const int py = (int)pos.y;
	const int shiftedX = (int)(px + shiftX * personScale);
	const int shiftedY = (int)(py + shiftY * personScale);

	const Vector2 jackPos = jack->getPosition();
	const int jackX = (int)jackPos.x;
	const int jackY = (int)jackPos.y;
	const float jackScale = jack->getDrawScale();
	const float threshold = 200.0f * jackScale;

	if (!((float)chkDistanceWeighted(shiftedX, shiftedY, jackX, jackY) < threshold))
		return;
	if (_checkDistanceAutoWalk)
		return;

	const Vector2 vel = person->getVelocity();
	const int curDist = chkDistancePlain(shiftedX, shiftedY, jackX, jackY);
	const int nextX = (int)(px + vel.x + shiftX * personScale);
	const int nextY = (int)(py + vel.y + shiftY * personScale);
	const int nextDist = chkDistancePlain(nextX, nextY, jackX, jackY);
	if (curDist < nextDist) {
		// The person is moving away from Jack: stop Jack (FUN_00415090).
		cancelJackPath();
		jack->stay();
		return;
	}

	// The two perpendicular candidates use the same 200*scale radius as the
	// trigger threshold; the cardinal fallback candidates use 250*scale.
	int a = (int)(-vel.y);
	int b = (int)vel.x;
	if (a == 0)
		a = 1;
	if (b == 0)
		b = 1;
	const float len = (float)sqrt((double)(a * a + b * b));

	const int c0x = (int)(jackPos.x + (a * threshold) / len);
	const int c0y = (int)(jackPos.y + (b * threshold) / (len * 3.0f));
	const int p0 = chkDistancePlain(c0x, c0y, shiftedX, shiftedY);

	int a2 = (int)vel.y;
	int b2 = (int)(-vel.x);
	if (a2 == 0)
		a2 = 1;
	if (b2 == 0)
		b2 = 1;
	const int c1x = (int)(jackPos.x + (a2 * threshold) / len);
	const int c1y = (int)(jackPos.y + (b2 * threshold) / (len * 3.0f));
	const int p1 = chkDistancePlain(c1x, c1y, shiftedX, shiftedY);

	const float farRadius = 250.0f * jackScale;
	const int farRadiusInt = (int)farRadius;
	struct Candidate {
		int x, y, priority;
	};
	Candidate cand[4] = {
		{ c0x, c0y, p0 },
		{ c1x, c1y, p1 },
		{ (int)(jackPos.x - farRadius), (int)jackPos.y, farRadiusInt },
		{ (int)(jackPos.x + farRadius), (int)jackPos.y, farRadiusInt }
	};

	// Original FUN_0042a5d0 sorts the four candidates by descending priority.
	for (int pass = 0; pass < 4; pass++) {
		for (int j = 0; j < 3; j++) {
			if (cand[j + 1].priority > cand[j].priority) {
				Candidate tmp = cand[j];
				cand[j] = cand[j + 1];
				cand[j + 1] = tmp;
			}
		}
	}

	for (int i = 0; i < 4; i++) {
		const int cx = cand[i].x;
		const int cy = cand[i].y;
		// Original validation order: FUN_00405480 then FUN_004039c0.
		if (isPointInElementWalkRegion(cx, cy))
			continue;
		if (!isPointInWalkRegion(cx, cy))
			continue;
		startJackWalk(Common::Point(cx, cy), time, true);
		_checkDistanceAutoWalk = true;
		return;
	}
}

void Scene::collectPathObstacles(Common::Array<PathObstacle> &obstacles) const {
	for (Common::HashMap<Common::String, Element*>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
		Element *element = i->_value;
		if (element == nullptr)
			continue;
		// Original 0x447d2d/0x447e89 marks FLX elements with DAT_00856f6c,
		// excluding them from obstacle collision checks.
		if (i->_key.hasPrefix("FLX"))
			continue;
		Quad quad = element->getWalkRegion();
		if (!pathQuadIsValidObstacle(quad))
			continue;
		PathObstacle obstacle;
		obstacle.quad = quad;
		// Original 44ad00 stores the intersection of the quad diagonals as
		// the obstacle center (used to push detour corners outwards).
		const double x1 = quad.p[0].x, y1 = quad.p[0].y;
		const double x2 = quad.p[2].x, y2 = quad.p[2].y;
		const double x3 = quad.p[1].x, y3 = quad.p[1].y;
		const double x4 = quad.p[3].x, y4 = quad.p[3].y;
		const double denom = (x1 - x2) * (y3 - y4) - (y1 - y2) * (x3 - x4);
		if (fabs(denom) > 0.0001) {
			const double px = ((x1 * y2 - y1 * x2) * (x3 - x4) - (x1 - x2) * (x3 * y4 - y3 * x4)) / denom;
			const double py = ((x1 * y2 - y1 * x2) * (y3 - y4) - (y1 - y2) * (x3 * y4 - y3 * x4)) / denom;
			obstacle.center = Common::Point((int)px, (int)py);
		} else {
			obstacle.center = Common::Point(
				(quad.p[0].x + quad.p[1].x + quad.p[2].x + quad.p[3].x) / 4,
				(quad.p[0].y + quad.p[1].y + quad.p[2].y + quad.p[3].y) / 4);
		}
		obstacles.push_back(obstacle);
	}
}

bool Scene::findWalkRegionPath(const Common::Point &start, const Common::Point &goal, Common::Array<Common::Point> &path) const {
	path.clear();
	if (_walkRegions.empty())
		return false;
	RegionPathSearch first(_walkRegions, goal);
	if (first.regionAt(goal, 0) < 0)
		return false;
	first.explore(start, 0);
	Common::Array<Common::Point> best = first.bestPath;
	int bestCost = first.bestCost;
	if (first.regionAt(start, 0) >= 0) {
		RegionPathSearch second(_walkRegions, start);
		second.explore(goal, 0);
		if (!second.bestPath.empty() && second.bestCost < bestCost) {
			best = second.bestPath;
			for (uint i = 0; i < best.size() / 2; i++) {
				Common::Point tmp = best[i];
				best[i] = best[best.size() - 1 - i];
				best[best.size() - 1 - i] = tmp;
			}
		}
	}
	if (best.empty())
		return false;
	path = best;
	return true;
}

Common::Point Scene::nearestWalkablePoint(const Common::Point &point) const {
	// Original FUN_004056e0: casts rays every 23 degrees up to 200 px and
	// takes the first walkable point on the closest ray hit.
	int bestDistance = 200;
	int bestAngle = 0;
	for (int angle = 0; angle < 360; angle += 23) {
		const double rad = angle * kPathPi / 180.0;
		const double c = cos(rad), s = sin(rad);
		for (int dist = 0; dist < bestDistance; dist++) {
			const int x = (int)(point.x + dist * c);
			const int y = (int)(point.y + dist * s);
			if (isPointInWalkRegion(x, y)) {
				if (dist < bestDistance) {
					bestDistance = dist;
					bestAngle = angle;
				}
				break;
			}
		}
	}
	const double rad = bestAngle * kPathPi / 180.0;
	return Common::Point((int)(point.x + bestDistance * cos(rad)),
		(int)(point.y + bestDistance * sin(rad)));
}

float Scene::pathPerspectiveFactor(int y) const {
	// Original FUN_00403ce0: perspective draw scale at Y, clamped to
	// 0.1..1.0 and divided by 3.0 (the original 0x4f6050 constant).
	float scale;
	if (_perspYMax == _perspYMin) {
		scale = 1.0f;
	} else {
		scale = ((float)(y - _perspYMin) * _scalePersp) / (float)(_perspYMax - _perspYMin);
		if (scale > 1.0f)
			scale = 1.0f;
		else if (scale < 0.1f)
			scale = 0.1f;
	}
	return scale / 3.0f;
}

bool Scene::isPathSegmentClear(const Common::Point &a, const Common::Point &b, const Common::Array<PathObstacle> &obstacles) const {
	// Original FUN_00405520 samples the segment every 4 px and rejects it if
	// any sample is inside an element quad or outside the walk regions.
	const int dist = pathDistance(a, b);
	const int steps = dist / 4;
	for (int i = 0; i < steps; i++) {
		const int x = a.x + (int)((long long)(b.x - a.x) * i / steps);
		const int y = a.y + (int)((long long)(b.y - a.y) * i / steps);
		const Common::Point p(x, y);
		for (uint k = 0; k < obstacles.size(); k++) {
			if (obstacles[k].quad.contains(p))
				return false;
		}
		bool walkable = false;
		for (Common::Array<Triangle>::const_iterator it = _walkRegions.begin(); it != _walkRegions.end(); ++it) {
			if (pathTriangleContains(*it, p)) {
				walkable = true;
				break;
			}
		}
		if (!walkable)
			return false;
	}
	return true;
}

bool Scene::adjustPathForObstacles(Common::Array<Common::Point> &path, bool clickWalk) const {
	if (path.empty())
		return false;

	// Original FUN_00403e60: drop nearly collinear path points (distance < 6).
	bool changed = true;
	while (changed && path.size() >= 3) {
		changed = false;
		for (uint i = 0; i + 2 < path.size(); i++) {
			if (pathPointLineDistance(path[i + 1], path[i], path[i + 2]) < 6.0f) {
				path.remove_at(i + 1);
				changed = true;
				break;
			}
		}
	}

	Common::Array<PathObstacle> obstacles;
	collectPathObstacles(obstacles);

	auto findObstacleAt = [&](const Common::Point &p) -> int {
		for (uint i = 0; i < obstacles.size(); i++) {
			if (obstacles[i].quad.contains(p))
				return (int)i;
		}
		return -1;
	};

	// Original FUN_00404620: project a point inside an obstacle onto the
	// nearest edge and offset it 5 px towards the outside.
	auto projectOut = [&](const PathObstacle &ob, const Common::Point &p) -> Common::Point {
		int bestEdge = 0;
		float bestDist = 1.0e30f;
		for (int e = 0; e < 4; e++) {
			const float d = pathPointLineDistance(p, ob.quad.p[e], ob.quad.p[(e + 1) % 4]);
			if (d < bestDist) {
				bestDist = d;
				bestEdge = e;
			}
		}
		const Common::Point &a = ob.quad.p[bestEdge];
		const Common::Point &b = ob.quad.p[(bestEdge + 1) % 4];
		const Common::Point proj = pathProjectToLine(p, a, b);
		const int dx = b.x - a.x;
		const int dy = b.y - a.y;
		const int outX = proj.x - 5 + (dy > 0 ? 10 : 0);
		const int outY = proj.y - 5 + (dx < 0 ? 10 : 0);
		return Common::Point(outX, outY);
	};

	const bool startMoved = path.size() >= 1 && findObstacleAt(path[0]) >= 0;
	Common::Point oldStart;
	if (startMoved) {
		oldStart = path[0];
		path[0] = projectOut(obstacles[findObstacleAt(path[0])], path[0]);
	}

	const bool endMoved = path.size() >= 1 && findObstacleAt(path[path.size() - 1]) >= 0;
	Common::Point oldEnd;
	if (endMoved) {
		// Original 405920: click-to-walk into an obstacle is rejected; script
		// WalkTo adjusts the goal and re-appends the original target later.
		if (clickWalk) {
			path.clear();
			return false;
		}
		oldEnd = path[path.size() - 1];
		path[path.size() - 1] = projectOut(obstacles[findObstacleAt(path[path.size() - 1])], path[path.size() - 1]);
	}

	// Detour point at an obstacle edge intersection, moved by 50*scale/3
	// along the path segment back towards the outside point.
	auto offsetIntersection = [&](const Common::Point &inter, const Common::Point &toward) -> Common::Point {
		const double dx = (double)toward.x - inter.x;
		const double dy = (double)toward.y - inter.y;
		const double len = sqrt(dx * dx + dy * dy);
		if (len < 0.0001)
			return inter;
		const double amount = 50.0 * pathPerspectiveFactor(inter.y);
		return Common::Point((int)(inter.x + dx * amount / len), (int)(inter.y + dy * amount / len));
	};

	auto offsetCorner = [&](const PathObstacle &ob, int vertex) -> Common::Point {
		const Common::Point &v = ob.quad.p[vertex];
		const double dx = (double)v.x - ob.center.x;
		const double dy = (double)v.y - ob.center.y;
		const double len = sqrt(dx * dx + dy * dy);
		if (len < 0.0001)
			return v;
		const double amount = 50.0 * pathPerspectiveFactor(v.y);
		return Common::Point((int)(v.x + dx * amount / len), (int)(v.y + dy * amount / len));
	};

	auto buildDetour = [&](const PathObstacle &ob, int entryEdge, int exitEdge,
			const Common::Point &entryPt, const Common::Point &exitPt,
			bool forward, Common::Array<Common::Point> &result) {
		result.clear();
		result.push_back(entryPt);
		if (forward) {
			// Original FUN_004049c0: walk vertices from entryEdge+1 to exitEdge.
			int v = (entryEdge + 1) & 3;
			while (true) {
				result.push_back(offsetCorner(ob, v));
				if (v == exitEdge)
					break;
				v = (v + 1) & 3;
			}
		} else {
			// Original FUN_00404d80: walk vertices backwards from entryEdge to exitEdge+1.
			int v = entryEdge;
			const int last = (exitEdge + 1) & 3;
			while (true) {
				result.push_back(offsetCorner(ob, v));
				if (v == last)
					break;
				v = (v + 3) & 3;
			}
		}
		result.push_back(exitPt);
	};

	auto detourCost = [&](const Common::Array<Common::Point> &detour) -> int {
		int cost = 0;
		for (uint i = 0; i + 1 < detour.size(); i++) {
			cost += pathDistance(detour[i], detour[i + 1]);
			if (!isPointInWalkRegion(detour[i].x, detour[i].y))
				cost += 2000;
		}
		return cost;
	};

	// Original 405920 main loop: replace each obstacle crossing with the
	// shorter of the two corner detours around that obstacle.
	int lastObstacle = -1;
	int i = 0;
	while (i + 1 < (int)path.size()) {
		double bestT = 2.0;
		int hitObstacle = -1;
		int hitEdge = -1;
		Common::Point hitInter;
		for (int oi = 0; oi < (int)obstacles.size(); oi++) {
			if (oi == lastObstacle)
				continue;
			const PathObstacle &ob = obstacles[oi];
			for (int e = 0; e < 4; e++) {
				Common::Point inter;
				double t;
				if (pathSegmentIntersection(path[i], path[i + 1], ob.quad.p[e], ob.quad.p[(e + 1) % 4], inter, &t)) {
					if (t < bestT) {
						bestT = t;
						hitObstacle = oi;
						hitEdge = e;
						hitInter = inter;
					}
				}
			}
		}
		if (hitObstacle < 0) {
			i++;
			continue;
		}

		int exitSeg = -1;
		int exitEdge = -1;
		Common::Point exitInter;
		const PathObstacle &ob = obstacles[hitObstacle];
		for (int s = i; s + 1 < (int)path.size() && exitSeg < 0; s++) {
			double segBest = 2.0;
			int segEdge = -1;
			Common::Point segInter;
			for (int e = 0; e < 4; e++) {
				if (s == i && e == hitEdge)
					continue;
				Common::Point inter;
				double t;
				if (pathSegmentIntersection(path[s], path[s + 1], ob.quad.p[e], ob.quad.p[(e + 1) % 4], inter, &t)) {
					if (s == i && t <= bestT + 0.000001)
						continue;
					if (t < segBest) {
						segBest = t;
						segEdge = e;
						segInter = inter;
					}
				}
			}
			if (segEdge >= 0) {
				exitSeg = s;
				exitEdge = segEdge;
				exitInter = segInter;
			}
		}
		if (exitSeg < 0) {
			// Defensive fallback: skip the obstacle for this segment rather
			// than looping forever on degenerate geometry.
			i++;
			continue;
		}

		const Common::Point entryPt = offsetIntersection(hitInter, path[i]);
		const Common::Point exitPt = offsetIntersection(exitInter, path[exitSeg + 1]);
		Common::Array<Common::Point> forwardDetour, backwardDetour;
		buildDetour(ob, hitEdge, exitEdge, entryPt, exitPt, true, forwardDetour);
		buildDetour(ob, hitEdge, exitEdge, entryPt, exitPt, false, backwardDetour);
		Common::Array<Common::Point> detour;
		if (detourCost(forwardDetour) < detourCost(backwardDetour))
			detour = forwardDetour;
		else
			detour = backwardDetour;
		const int detourCount = (int)detour.size();
		if (detourCount <= 0) {
			i++;
			continue;
		}

		// Original 403f70 removes old points i+1..exitSeg, then 403fd0 inserts
		// the detour points after index i.
		for (int k = exitSeg; k >= i + 1; k--)
			path.remove_at(k);
		for (int k = 0; k < detourCount; k++)
			path.insert_at(i + 1 + k, detour[k]);
		lastObstacle = hitObstacle;
		i += detourCount;
	}

	// Original 405520 simplification: skip intermediate points when the
	// direct segment is clear of obstacles and stays inside walk regions.
	for (int base = 0; base + 2 < (int)path.size(); base++) {
		int j = base;
		while (j < (int)path.size() - 2) {
			if (isPathSegmentClear(path[base], path[j + 2], obstacles)) {
				const int removeCount = j - base + 1;
				for (int k = 0; k < removeCount; k++)
					path.remove_at(base + 1);
				j = base;
			} else {
				j++;
			}
		}
	}

	if (startMoved)
		path.insert_at(0, oldStart);
	if (endMoved)
		path.push_back(oldEnd);
	return !path.empty();
}

void Scene::cancelJackPath() {
	if (_jackPathPointRotateSaved) {
		_pointRotate = _jackPathPrevPointRotate;
		_jackPathPointRotateSaved = false;
	}
	_jackPath.clear();
	_jackPathIndex = 0;
	_jackPathActive = false;
}

void Scene::finishJackPath() {
	cancelJackPath();
}

void Scene::updateJackPath(uint32 time) {
	if (!_jackPathActive)
		return;
	Jack *jack = _vm->getJack();
	if (jack == nullptr) {
		cancelJackPath();
		return;
	}
	if (jack->isTurning() || jack->isWalking())
		return;
	if (jack->getInsertion() != nullptr) {
		cancelJackPath();
		return;
	}
	while (_jackPathActive && _jackPathIndex < _jackPath.size()) {
		const Common::Point target = _jackPath[_jackPathIndex];
		// Original 0x4319af snaps Jack exactly onto the reached waypoint.
		jack->setPosition(Vector2(target.x, target.y));
		if (_jackPathIndex + 1 < _jackPath.size()) {
			_jackPathIndex++;
			jack->walkTo(_jackPath[_jackPathIndex], time);
			if (jack->isTurning() || jack->isWalking())
				return;
			// Jack::walkTo early-out (already inside arrival threshold):
			// continue to the next waypoint immediately (original 7b8e30).
		} else {
			finishJackPath();
			return;
		}
	}
}

bool Scene::startJackWalk(const Common::Point &target, uint32 time, bool clickWalk) {
	Jack *jack = _vm->getJack();
	if (jack == nullptr)
		return false;
	cancelJackPath();

	const Common::Point originalStart((int)jack->getPosition().x, (int)jack->getPosition().y);
	Common::Point start = originalStart;
	Common::Point goal = target;
	Common::Array<Common::Point> path;
	bool startAdjusted = false;
	bool found = findWalkRegionPath(start, goal, path);
	if (!found) {
		// Original 42a300/41b1d8: if pathfinding fails, snap the start to the
		// nearest walkable point via 4056e0 and retry.
		start = nearestWalkablePoint(originalStart);
		startAdjusted = true;
		found = findWalkRegionPath(start, goal, path);
	}
	if (!found) {
		// Original fallback: walk directly to the requested target.
		jack->walkTo(target, time);
		return false;
	}

	if (!adjustPathForObstacles(path, clickWalk)) {
		// Click-to-walk into an obstacle is rejected (405920(1) clears the
		// path); script WalkTo keeps the adjusted path.
		if (!clickWalk)
			jack->walkTo(target, time);
		return false;
	}
	if (startAdjusted)
		path.insert_at(0, originalStart);
	if (path.size() < 2) {
		jack->walkTo(target, time);
		return false;
	}

	// Click-to-walk multi-segment paths force POINTROTATE at 42a4a3 and
	// restore the previous value when the path finishes (0x431a25).
	if (clickWalk && path.size() > 2) {
		_jackPathPrevPointRotate = _pointRotate;
		_jackPathPointRotateSaved = true;
		_pointRotate = 1;
	}
	_jackPath = path;
	_jackPathIndex = 1;
	_jackPathActive = true;
	jack->walkTo(_jackPath[_jackPathIndex], time);
	updateJackPath(time);
	return true;
}

bool Scene::getShadowTarget(const Common::String &id, Common::Point &pos, float &scale, float &shiftScale, Common::Rect &clip) {
	Person *person = (id == "JACK") ? _vm->getJack() : _persons.getValOrDefault(id, nullptr);
	if (person != nullptr) {
		person->getDrawRect(); // Updates the perspective draw scale.
		// FUN_00428ce0 receives the person's logical position plus
		// SHIFTSHADOWP offset * draw scale. While an insertion is active,
		// FUN_0042b660 instead adds the insertion frame's own shadow
		// offsets (ICS fields 4/5) and does not apply SHIFTSHADOWP.
		const Vector2 personPos = person->getPosition();
		// An insertion sprite/shadow is drawn into the person's window at the
		// position current when that frame was drawn. SETPOSITION after a
		// finished/static insertion (SC024: SETPOSITION JACK 386 388 before
		// STAY L) must not move the still-displayed insertion shadow to the
		// new logical position; STAY draws the normal frame and clears _ins.
		const Vector2 insertionPos = person->getInsertionShadowBasePos();
		float insertDx = 0.0f;
		float insertDy = 0.0f;
		const bool insertionShadow = person->getInsertionShadowOffset(insertDx, insertDy);
		if (insertionShadow) {
			pos = Common::Point((int)(insertionPos.x + insertDx), (int)(insertionPos.y + insertDy));
			shiftScale = 0.0f;
		} else {
			pos = (Common::Point)personPos;
			shiftScale = person->getDrawScale();
		}
		if (insertionShadow && id == "JACK") {
			// The Jack insertion block saves DAT_00503700 before scaling the
			// insertion sprite and restores it before calling FUN_00427ab0.
			// That global is the scene perspective scale at the person's Y,
			// clamped to 0.1..1.0, not the sheet's fixed draw scale.
			const float perspectiveScale = (_perspYMax != _perspYMin)
				? (insertionPos.y - (float)_perspYMin) * _scalePersp / (float)(_perspYMax - _perspYMin)
				: 1.0f;
			scale = CLIP(perspectiveScale, 0.1f, 1.0f);
		} else {
			// FUN_00428ce0 uses DAT_008759e0 (the perspective scale at the
			// object's Y) multiplied by the PCS shadow scale.
			scale = person->getShadowScale() * person->getDrawScale();
		}
		// Objects that have not been positioned yet are not rendered and
		// must not leave a shadow at the top-left corner.
		if (person->getWindow() == nullptr)
			return false;
		clip = person->getWindow()->getClip();
		return (pos.x != 0 || pos.y != 0) && person->getWindow()->isVisible();
	}

	Element *element = _elements.getValOrDefault(id, nullptr);
	if (element != nullptr) {
		const Common::Rect rect = element->getDrawRegion();
		pos = Common::Point(rect.left + rect.width() / 2, rect.bottom);
		scale = 1.0f;
		shiftScale = 1.0f;
		if (element->getWindow() == nullptr)
			return false;
		clip = element->getWindow()->getClip();
		return (pos.x != 0 || pos.y != 0) && element->getWindow()->isVisible();
	}

	return false;
}

Graphics::Surface *Scene::getShadowSurface(const ShadowState &state) const {
	if (state.customSurface != nullptr)
		return state.customSurface;
	return _shadowSurface;
}

void Scene::drawShadows(GraphicsManager *graphics, bool advance) {
	if (_shadowSurface == nullptr)
		return;

	// Fixed shadows from SHADOWBY/PUTSHADOW.
	for (Common::Array<StaticShadow>::const_iterator i = _staticShadows.begin(); i != _staticShadows.end(); ++i) {
		Graphics::Surface *surface = i->surface != nullptr ? i->surface : _shadowSurface;
		int topX = i->pos.x - _scrollX;
		int topY = i->pos.y;
		if (!i->topLeft) {
			// FUN_00419460 / FUN_00418e20 subtract the scaled anchor
			// offset in float space and truncate only the final result.
			topX = (int)((float)i->pos.x - i->anchorX * i->scale) - _scrollX;
			topY = (int)((float)i->pos.y - i->anchorY * i->scale);
		}
		graphics->drawShadow(*surface, Common::Point(topX, topY), i->scale, i->mode);
	}

	ShadowState *oneState = nullptr;
	const Common::String *oneId = nullptr;
	for (Common::HashMap<Common::String, ShadowState>::iterator i = _shadows.begin(); i != _shadows.end(); ++i) {
		if (_shadowOne && i->_key == _shadowOneTarget) {
			oneState = &i->_value;
			oneId = &i->_key;
			continue;
		}
		drawObjectShadow(graphics, i->_key, i->_value, advance);
	}

	// ANIMASHADOW shadows follow a scene element along a SHADn path.
	// FUN_0042b660 draws the shadow at the element's frame position plus the
	// path offset, then advances the path frame counter once per update. The
	// virtual screen offsets used by the original are zero in ScummVM.
	for (Common::Array<ShadowAnimation>::iterator i = _shadowAnimations.begin(); i != _shadowAnimations.end(); ++i) {
		if (!i->active)
			continue;

		Element *element = _elements.getValOrDefault(i->elementId, nullptr);
		Common::Array<Common::Point> &path = _shadowPaths[i->pathId];
		if (element == nullptr || path.empty()) {
			i->active = false;
			if (i->removeAtEnd)
				hideShadow(i->ownerId);
			continue;
		}

		// The original only draws this special animation shadow for JACK.
		if (i->ownerId == "JACK" && element->getWindow() != nullptr &&
				element->getWindow()->isVisible()) {
			Common::Point point = element->getPosition();
			Animation *animation = element->getAnimation();
			if (animation != nullptr)
				point += animation->getFrame()->offset;
			point += path[CLIP<int>(i->frame, 0, (int)path.size() - 1)];
			point.x -= _scrollX;

			Common::Rect clip = element->getWindow()->getClip();
			clip.translate(-_scrollX, 0);
			clip.clip(Common::Rect(0, 0, 640, 480));
			graphics->drawShadow(*_shadowSurface, point, 1.0f, 8, &clip);
		}

		if (advance) {
			i->frame++;
			if (i->frame >= (int)path.size()) {
				i->active = false;
				if (i->removeAtEnd)
					hideShadow(i->ownerId);
			}
		}
	}

	// SHADOWONE changes the shadow z-order so the selected object is drawn
	// last, on top of the other shadows (DAT_007d2c70 / DAT_007cc4f8).
	if (oneState != nullptr)
		drawObjectShadow(graphics, *oneId, *oneState, advance);
}

Scene::ShadowState &Scene::getShadowState(const Common::String &id) {
	ShadowState &state = _shadows[id];
	Person *person = (id == "JACK") ? _vm->getJack() : _persons.getValOrDefault(id, nullptr);
	if (person != nullptr)
		state.lastOwnerSequence = person->getShadowSequence();
	return state;
}

int Scene::consumeShadowUpdates(const Common::String &id, ShadowState &state, bool fallbackAdvance) {
	Person *person = (id == "JACK") ? _vm->getJack() : _persons.getValOrDefault(id, nullptr);
	if (person != nullptr) {
		// FUN_0042b660 calls FUN_00428ce0 only when the person actually
		// advances a walk/insertion frame (or is redrawn). Fade counters
		// therefore advance once per owner redraw, not on a scene timer.
		const uint32 sequence = person->getShadowSequence();
		const uint32 count = sequence - state.lastOwnerSequence;
		state.lastOwnerSequence = sequence;
		return (int)count;
	}
	Element *element = _elements.getValOrDefault(id, nullptr);
	if (element != nullptr) {
		Animation *anim = element->getAnimation();
		if (anim != nullptr && anim->isPlaying())
			return fallbackAdvance ? 1 : 0;
	}
	return 0;
}

void Scene::drawObjectShadow(GraphicsManager *graphics, const Common::String &id, ShadowState &state, bool advance) {
	if (state.explicitVisible) {
		// FUN_00419090 uses 60 / 15 as the shadow anchor offsets, unlike the
		// person shadow (FUN_00428ce0) which uses 55 / 14. The subtraction
		// happens in float space; only the final coordinate is truncated.
		const Common::Point topLeft(
			(int)((float)state.explicitPos.x - 60.0f * state.explicitScale) - _scrollX,
			(int)((float)state.explicitPos.y - 15.0f * state.explicitScale));
		graphics->drawShadow(*getShadowSurface(state), topLeft, state.explicitScale, state.mode);
		return;
	}

	// The original creates a person shadow only when that person is actually
	// processed by FUN_0042b660 (walking/insertion frame or SETFRAME update).
	// A PCS person that has not been drawn yet (KOT in SC001, JACKPS/PL2PS
	// during the long FLX0 in SC022) has no sprite and must not show a shadow.
	if (id == "JACK") {
		Person *owner = _vm->getJack();
		if (owner == nullptr || !owner->isShown() || owner->getWindow() == nullptr ||
				!owner->getWindow()->isVisible())
			return;
	} else {
		Person *owner = _persons.getValOrDefault(id, nullptr);
		if (owner != nullptr && (!owner->isShown() || owner->getWindow() == nullptr ||
				!owner->getWindow()->isVisible()))
			return;
	}

	const int updates = consumeShadowUpdates(id, state, advance);
	float factor = 1.0f;
	int drawMode = state.mode;
	if (state.maxActive) {
		int applied = updates;
		while (applied-- > 0 && state.maxActive) {
			factor = state.maxCounter / (float)state.maxFrames;
			state.currentFactor = factor;
			state.maxCounter++;
			if (state.maxCounter >= state.maxFrames) {
				state.maxActive = false;
				state.enabled = true;
				state.currentFactor = 1.0f;
			}
		}
		if (updates == 0) {
			if (!state.enabled)
				return;
			factor = state.currentFactor;
		}
	} else if (state.minActive) {
		int applied = updates;
		while (applied-- > 0 && state.minActive) {
			factor = state.minCounter / (float)state.minFrames;
			state.currentFactor = factor;
			state.minCounter--;
			if (state.minCounter < 1) {
				state.minActive = false;
				state.enabled = false;
			}
		}
		if (updates == 0)
			factor = state.currentFactor;
		// FUN_00428ce0 passes ftol(mode * minCounter / minFrames) as the
		// palette bank to FUN_0046dda0 while fading out, so the shadow
		// also becomes lighter as it shrinks.
		drawMode = (int)(state.mode * factor);
	} else if (state.enabled) {
		factor = state.currentFactor;
	} else {
		return;
	}

	Common::Point pos;
	float scale;
	float shiftScale;
	Common::Rect clip;
	if (!getShadowTarget(id, pos, scale, shiftScale, clip))
		return;
	pos.x -= _scrollX;
	clip.translate(-_scrollX, 0);
	clip.clip(Common::Rect(0, 0, 640, 480));
	const float shadowScale = MIN(scale * factor, 0.99f);
	if (shadowScale <= 0.0f)
		return;
	// FUN_0042b660 passes (person pos + SHIFTSHADOWP offset * draw scale)
	// as the anchor to FUN_00428ce0; the 55/14 anchor offset is then
	// applied in the PCS/fade-scaled shadow space.
	const int anchorX = (int)((float)pos.x + state.shiftX * shiftScale);
	const int anchorY = (int)((float)pos.y + state.shiftY * shiftScale);

	// Jack uses his dedicated directional/rotation mask selection and
	// direction-dependent anchor tables from FUN_00427ab0 instead of the
	// generic CIEN1 person shadow.
	float genericScale = shadowScale;
	Jack *jack = _vm->getJack();
	const bool jackInsertionPair = (id == "JACK" && jack != nullptr && jack->hasInsertionShadowPair());
	if (id == "JACK" && state.customSurface == nullptr) {
		Jack::ShadowMask jackMask;
		if (jack != nullptr && jack->getShadowMask(jackMask)) {
			const Common::Point topLeft(
				(int)((float)anchorX + jackMask.offsetX - jackMask.anchorX * shadowScale),
				(int)((float)anchorY + jackMask.offsetY - jackMask.anchorY * shadowScale));
			graphics->drawShadow(*jackMask.surface, topLeft, shadowScale, drawMode, &clip, jackMask.flipped);
			return;
		}
		// FUN_00427ab0 normal branch (MINSHADOW/MAXSHADOW inactive) uses
		// CIEN1, scaled by DAT_00503700 * 0.7 (0x4f6e68) only when
		// DAT_006a29d0 == 0. JACK insertion frames with a valid shadow pair
		// set DAT_006a29d0 = 1 (0x433797/0x4339f4), so their shadows use the
		// full perspective scale without the 0.7 factor.
		if (getShadowSurface(state) == _shadowSurface && !state.minActive && !state.maxActive && !jackInsertionPair)
			genericScale = MIN(shadowScale * 0.7f, 0.99f);
	}

	const Common::Point topLeft(
		(int)((float)anchorX - 55.0f * genericScale),
		(int)((float)anchorY - 14.0f * genericScale));
	graphics->drawShadow(*getShadowSurface(state), topLeft, genericScale, drawMode, &clip);

	// JACK insertion frames carry a second shadow anchor (ICS fields 6/7).
	// In the original main loop (0x4339f4..0x433c51) this draws a second CIEN1
	// shadow through FUN_00427ab0's second layer (DAT_00558608), which is
	// enabled by default at scene start. SC024 uses it for the officer baked
	// into JOUT1 together with Jack and the door.
	if (id == "JACK" && jack != nullptr) {
		float dx2 = 0.0f, dy2 = 0.0f;
		if (jack->getSecondInsertionShadowOffset(dx2, dy2)) {
			const Vector2 personPos = jack->getInsertionShadowBasePos();
			const int anchor2X = (int)(personPos.x + dx2) - _scrollX;
			const int anchor2Y = (int)(personPos.y + dy2);
			const Common::Point topLeft2(
				(int)((float)anchor2X - 55.0f * shadowScale),
				(int)((float)anchor2Y - 14.0f * shadowScale));
			graphics->drawShadow(*getShadowSurface(state), topLeft2, shadowScale, drawMode, &clip);
		}
	}
}

void Scene::setShadow(const Common::String &id, int mode) {
	ShadowState &state = getShadowState(id);
	state.minActive = false;
	state.maxActive = false;
	state.minCounter = 0;
	state.maxCounter = 0;
	state.mode = mode;
	state.enabled = mode != 0;
	state.currentFactor = state.enabled ? 1.0f : 0.0f;
	state.explicitVisible = false;
}

void Scene::minShadow(const Common::String &id, int frames) {
	if (frames < 1)
		frames = 1;
	ShadowState &state = getShadowState(id);
	state.enabled = true;
	state.currentFactor = 1.0f;
	state.minActive = true;
	state.maxActive = false;
	state.minFrames = frames;
	// The original initializes the counter to frames - 1 and scales by
	// counter / frames; it becomes hidden when the counter reaches 0.
	state.minCounter = frames - 1;
}

void Scene::maxShadow(const Common::String &id, int frames) {
	if (frames < 1)
		frames = 1;
	ShadowState &state = getShadowState(id);
	state.maxActive = true;
	state.minActive = false;
	state.maxFrames = frames;
	state.maxCounter = 0;
	state.currentFactor = 0.0f;
}

void Scene::shiftShadow(const Common::String &id, int x, int y) {
	ShadowState &state = getShadowState(id);
	state.shiftX = x;
	state.shiftY = y;
}

void Scene::showShadow(const Common::String &id, int x, int y, float scale) {
	// SHOWSHADOW with id -1/NULL uses the static shadow helper
	// (FUN_00419460) and anchors with the object-shadow offsets 60/15.
	if (id == "-1" || id == "NULL") {
		StaticShadow shadow;
		shadow.surface = nullptr;
		shadow.pos = Common::Point(x, y);
		shadow.scale = scale;
		shadow.anchorX = 60.0f;
		shadow.anchorY = 15.0f;
		shadow.mode = 8;
		shadow.topLeft = false;
		_staticShadows.push_back(shadow);
		return;
	}

	ShadowState &state = getShadowState(id);
	state.explicitVisible = true;
	state.explicitPos = Common::Point(x, y);
	state.explicitScale = scale;
	state.enabled = true;
	state.currentFactor = 1.0f;
}

void Scene::hideShadow(const Common::String &id) {
	if (id == "-1" || id == "NULL") {
		for (Common::Array<StaticShadow>::iterator i = _staticShadows.begin(); i != _staticShadows.end(); ++i) {
			if (i->surface == nullptr)
				i->scale = 0.0f;
		}
		return;
	}

	ShadowState &state = getShadowState(id);
	state.explicitVisible = false;
	state.enabled = false;
	state.currentFactor = 0.0f;
	state.minActive = false;
	state.maxActive = false;
}

void Scene::shadowStatus(const Common::String &id, bool visible) {
	ShadowState &state = getShadowState(id);
	state.explicitVisible = false;
	state.enabled = visible;
	state.currentFactor = visible ? 1.0f : 0.0f;
}

void Scene::putShadow(int x, int y, float scale) {
	StaticShadow shadow;
	shadow.surface = nullptr;
	shadow.pos = Common::Point(x, y);
	shadow.scale = scale;
	// FUN_00418e20 anchors the mask with 55 / 14.
	shadow.anchorX = 55.0f;
	shadow.anchorY = 14.0f;
	shadow.mode = 8;
	shadow.topLeft = false;
	_staticShadows.push_back(shadow);
}

void Scene::shadowBy(const Common::String &filename, int x, int y, int mode) {
	Graphics::Surface *surface = loadSurface(filename, 8);
	if (surface == nullptr)
		return;

	// SHADOWBY uses the named element's stored position plus the script
	// offsets and blits the custom shadow surface at that top-left point
	// (handler case 0x11 -> FUN_004135e0 / FUN_004136c0).
	Common::Point pos(x, y);
	Element *element = _elements.getValOrDefault(filename, nullptr);
	if (element != nullptr)
		pos += element->getPosition();

	StaticShadow shadow;
	shadow.surface = surface;
	shadow.pos = pos;
	shadow.scale = 1.0f;
	shadow.mode = mode;
	shadow.topLeft = true;
	_staticShadows.push_back(shadow);
}

void Scene::setSpecShadow(const Common::String &id, const Common::String &filename) {
	// Original case 0x99 (SETSPECSHADOW): mark DAT_006e0084[id] and copy the
	// PBM data pointer of the named element (DAT_00728fb8[element] ->
	// FUN_00477b70 -> DAT_00b30004) into DAT_007281a0[id]. FUN_00428ce0 then
	// decompresses that PBM with FUN_0046bc60 and passes it to FUN_0046dda0
	// as the custom shadow mask instead of CIEN1.BM. This is a silhouette
	// mask, not a palette bank selection.
	Graphics::Surface *surface = loadSurface(filename, 8);
	if (surface == nullptr) {
		warning("SETSPECSHADOW: Failed to load mask '%s'", filename.c_str());
		return;
	}

	ShadowState &state = getShadowState(id);
	if (state.customSurface != nullptr) {
		state.customSurface->free();
		delete state.customSurface;
	}
	state.customSurface = surface;
}

void Scene::animaShadow(const Common::String &elementId, const Common::String &ownerId,
		const Common::String &pathId, bool removeAtEnd) {
	// ANIMASHADOW <element> <owner> NULL <flag> stops the animated shadow and
	// clears the owner's shadow (interpreter case 0x8d, parser case 0x8e).
	if (pathId == "NULL") {
		for (Common::Array<ShadowAnimation>::iterator i = _shadowAnimations.begin(); i != _shadowAnimations.end(); ++i) {
			if (i->elementId == elementId) {
				i->active = false;
				break;
			}
		}
		hideShadow(ownerId);
		return;
	}

	if (!_shadowPaths.contains(pathId)) {
		warning("ANIMASHADOW: Missing shadow path '%s'", pathId.c_str());
		return;
	}

	// The original also sets DAT_008b0adc (JACK) or DAT_008947e0[owner]
	// while the animated shadow is active.
	getShadowState(ownerId).enabled = true;

	for (Common::Array<ShadowAnimation>::iterator i = _shadowAnimations.begin(); i != _shadowAnimations.end(); ++i) {
		if (i->elementId == elementId) {
			i->ownerId = ownerId;
			i->pathId = pathId;
			i->removeAtEnd = removeAtEnd;
			i->frame = 0;
			i->active = true;
			return;
		}
	}

	ShadowAnimation shadow;
	shadow.elementId = elementId;
	shadow.ownerId = ownerId;
	shadow.pathId = pathId;
	shadow.removeAtEnd = removeAtEnd;
	shadow.active = true;
	_shadowAnimations.push_back(shadow);
}

void Scene::shadowOne(const Common::String &id) {
	// SHADOWONE is not a new mask: it selects an existing object and changes
	// the shadow draw order (DAT_007d2c70 / DAT_007cc4f8). The command does
	// not enable or alter the selected object's shadow state.
	_shadowOne = true;
	_shadowOneTarget = id;
}

float Scene::getPersonBrightness(float posX, float posY, float drawScale, float shadowScale) const {
	// FUN_0042b660 computes a separate palette brightness for every person
	// frame and insertion frame. The light distance is measured from that
	// person's position, vertical distance is scaled by 3, and minDistance
	// starts at 1000. The maximum radius is drawScale * 300 * shadowScale.
	// Only PBM/palette sprites are scaled by this value; the raw 16-bit
	// background and element surfaces are not affected.
	int minDistance = 1000;
	const float kLightYScale = 3.0f;

	for (Common::Array<Common::Point>::const_iterator i = _lightSources.begin(); i != _lightSources.end(); ++i) {
		const int dx = (int)(posX - (float)i->x);
		const int dy = (int)((posY - (float)i->y) * kLightYScale);
		const int distance = (int)sqrt((double)(dx * dx + dy * dy));
		if (distance < minDistance)
			minDistance = distance;
	}

	const int maxDistance = (int)((double)drawScale * 300.0 * (double)shadowScale);
	float brightness = _brightness;
	if (minDistance < maxDistance)
		brightness += (float)(maxDistance - minDistance) / (float)maxDistance;

	return brightness;
}

Scene::~Scene() {
	if (_vm->getJack()) {
		_vm->getJack()->setInsertion(nullptr);
	}

	if (_shadowSurface != nullptr) {
		_shadowSurface->free();
		delete _shadowSurface;
	}
	for (Common::HashMap<Common::String, ShadowState>::iterator i = _shadows.begin(); i != _shadows.end(); ++i) {
		if (i->_value.customSurface != nullptr) {
			i->_value.customSurface->free();
			delete i->_value.customSurface;
		}
	}
	for (Common::Array<StaticShadow>::iterator i = _staticShadows.begin(); i != _staticShadows.end(); ++i) {
		if (i->surface != nullptr && i->surface != _shadowSurface) {
			i->surface->free();
			delete i->surface;
		}
	}

	deleteAll(_insertions);
	for (Common::Array<Area *>::iterator i = _areas.begin(); i != _areas.end(); ++i)
		delete *i;
	_areas.clear();
	deleteAll(_persons);
	deleteAll(_faces);
	deleteAll(_dialogs);
	deleteAll(_elements);

	if (_background != nullptr) {
		_background->free();
	}
	delete _background;

	delete _pakEx;
	delete _pak;
}

bool Scene::loadCcg() {
	Common::File *ccg = loadFile(_id + ".CCG");
	if (ccg == nullptr)
		return false;
	TextParser parser = TextParser(ccg);

	while (!parser.eof()) {
		Common::String section = parser.readString();
		if (section.firstChar() != '[')
			continue;
		deleteFirstLast(section);

		if (section == "GRAFIKI") {
			// graphics
			Common::String bg = parser.readString();

			if (bg.lastChar() == '+') {
				bg.deleteLastChar();
				_scrollEnabled = true;
				_scrollX = normalizeShiftX(parser.readInt());
			}

			Common::File *bgFile = loadFile(bg);
			if (bgFile == nullptr)
				return false;
			_background = _vm->getGraphicsManager()->loadRawBitmap(bgFile);

			// Original loader (0x447bb2): for a '+' background the maximum
			// scroll is (background width - 640), clamped to 0..376 and aligned
			// down to a multiple of 4.
			if (_scrollEnabled)
				_scrollX2 = normalizeShiftX(_background->w - 640);

			while (!parser.eof()) {
				Common::String id = parser.readString();
				if (id.empty() || id.firstChar() == '[') {
					parser.rewind();
					break;
				}

				Element *element = new Element(id);
				element->setWindow(addWindow());
				if (!element->load(parser, this)) {
					removeWindow(element->getWindow());
					delete element;
					return false;
				}
				_elements[id] = element;
			}
		} else if (section == "PERSPEKTYWA") {
			// perspective
			parser.readInt();
			_perspYMin = parser.readInt();
			_perspYMax = parser.readInt();
			_scalePersp = parser.readFloat();
			_vm->getJack()->setPerspective(_perspYMin, _perspYMax, _scalePersp);
		} else if (section == "OBSZAR_CHODU") {
			// walk areas
			int n = parser.readInt();
			for (int j = 0; j < n; j++) {
				Triangle area;
				for (int i = 0; i < area.kPoints; i++) {
					area.p[i].x = parser.readInt();
					area.p[i].y = parser.readInt();
				}
				_walkRegions.push_back(area);
			}
		} else if (section == "KOLOR_LITER") {
			// text color
			for (int i = 0; i < ARRAYSIZE(_textColors); i++) {
				_textColors[i].border = parser.readInt();
				_textColors[i].fill = parser.readInt();
			}
		} else if (section == "SWIATLO") {
			// light sources: bare x/y pairs until the next [section]
			while (!parser.eof()) {
				Common::String x = parser.readString();
				if (x.empty() || x.firstChar() == '[') {
					parser.rewind();
					break;
				}

				Common::Point light(toInt(x), parser.readInt());
				_lightSources.push_back(light);
			}
		} else if (section == "ELEMENTY") {
			// items
			while (!parser.eof()) {
				Common::String id = parser.readString();
				if (id.empty() || id.firstChar() == '[') {
					parser.rewind();
					break;
				}

				Element *element = new Element(id);
				element->setWindow(addWindow());
				if (!element->load(parser, this)) {
					removeWindow(element->getWindow());
					delete element;
					return false;
				}
				_elements[id] = element;
			}
		} else {
			break;
		}
	}

	return true;
}

bool Scene::loadGlobalCcg() {
	Common::File *ccg = loadFile("GLOBAL.CCG", true);
	if (ccg == nullptr)
		return true;

	TextParser parser = TextParser(ccg);
	while (!parser.eof()) {
		Common::String section = parser.readString();
		if (section.firstChar() != '[')
			continue;
		deleteFirstLast(section);

		if (section == "ELEMENTY") {
			while (!parser.eof()) {
				Common::String id = parser.readString();
				if (id.empty() || id.firstChar() == '[') {
					parser.rewind();
					break;
				}

				Element *element = new Element(id);
				element->setWindow(addWindow());
				if (!element->load(parser, this)) {
					removeWindow(element->getWindow());
					delete element;
					return false;
				}
				// Scene-specific elements take precedence over the global
				// element table.
				if (_elements.getValOrDefault(id, nullptr) != nullptr) {
					removeWindow(element->getWindow());
					delete element;
				} else {
					_elements[id] = element;
				}
			}
		} else {
			break;
		}
	}
	return true;
}

bool Scene::loadGlobalIcs() {
	Common::File *ics = loadFile("GLOBAL.ICS", true);
	if (ics == nullptr)
		return true;

	TextParser parser = TextParser(ics);
	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Insertion *insertion = new Insertion(id);
		if (!insertion->load(parser, this)) {
			delete insertion;
			return false;
		}
		_insertions[id] = insertion;
	}
	return true;
}

bool Scene::loadGlobalMcc() {
	Common::File *mcc = loadFile("GLOBAL.MCC", true);
	if (mcc == nullptr)
		return true;

	TextParser parser = TextParser(mcc);
	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Macro *macro = new Macro(id);
		macro->load(parser);
		_macros[id] = macro;
	}
	return true;
}

bool Scene::loadDcn() {
	Common::File *dcn = loadFile(_id + ".DCN", true);
	if (dcn == nullptr)
		return true;
	TextParser parser = TextParser(dcn);

	while (!parser.eof()) {
		Common::String type = parser.readString();
		if (type.empty())
			break;
		bool multiple;
		if (type == "Q" || type == "R") {
			multiple = true;
		} else {
			multiple = false;
			parser.rewind();
		}

		int id = parser.readInt();

		Dialog *dialog = new Dialog(id);
		dialog->load(parser, multiple);
		_dialogs[id] = dialog;
	}

	return true;
}

bool Scene::loadFcc() {
	// Original DAT_008fbab4. The first two entries are the no-face defaults;
	// the following entries are selected by the loaded face index.
	static const uint16 kFaceTextColors[] = {
		0xffff, 0xffff, 0xae1c, 0xfc88, 0x9f71, 0xfc88,
		0xae1c, 0x9f71, 0xfc88, 0xae1c, 0x9f71, 0xfc88,
		0xae1c, 0x9f71, 0xfc88, 0xae1c
	};

	Common::File *fcc = loadFile(_id + ".FCC", true);
	if (fcc != nullptr) {
		TextParser parser = TextParser(fcc);
		int faceIndex = 0;

		while (!parser.eof()) {
			Common::String id = parser.readString();
			if (id.empty())
				break;
			deleteFirstLast(id);
			Face *face = new Face(id);
			if (!face->loadFromFcc(parser, this)) {
				delete face;
				return false;
			}
			const int colorIndex = faceIndex + 2;
			if (colorIndex < ARRAYSIZE(kFaceTextColors))
				face->setTextColor(kFaceTextColors[colorIndex]);
			_faces[id] = face;
			faceIndex++;
		}
	}

	// JACK is not listed in scene FCC files; the original creates these two
	// portraits from RESOURCE.PAK (hard-coded face setup in the EXE).
	return loadGlobalFaces();
}

bool Scene::loadGlobalFaces() {
	static const char * const kJackEyes[] = { "OCJA1.PBM", "OCJA2.PBM", "OCJA3.PBM" };
	static const char * const kJackMouths[] = { "USJA1.PBM", "USJA2.PBM", "USJA3.PBM", "USJA4.PBM", "USJA5.PBM" };
	static const char * const kJackArmyEyes[] = { "OJAW1.PBM", "OJAW2.PBM", "OJAW3.PBM" };
	static const char * const kJackArmyMouths[] = { "UJAW1.PBM", "UJAW2.PBM", "UJAW3.PBM", "UJAW4.PBM", "UJAW5.PBM" };

	Face *jack = new Face("JACK");
	if (!jack->loadGlobal(this, "FACEJ.PBM", kJackEyes, kJackMouths,
			Common::Point(0x22, 0x30), Common::Point(0x23, 0x48))) {
		delete jack;
	} else {
		jack->setTextColor(0xffff);
		_faces["JACK"] = jack;
	}

	Face *jackArmy = new Face("JACKWOJ");
	if (!jackArmy->loadGlobal(this, "FACEJAW.PBM", kJackArmyEyes, kJackArmyMouths,
			Common::Point(0x25, 0x2d), Common::Point(0x23, 0x47))) {
		delete jackArmy;
	} else {
		jackArmy->setTextColor(0xffff);
		_faces["JACKWOJ"] = jackArmy;
	}

	return true;
}

bool Scene::loadPcs() {
	Common::File *pcs = loadFile(_id + ".PCS", true);
	if (pcs == nullptr)
		return true;
	TextParser parser = TextParser(pcs);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Person *person = new Person(id);
		person->setWindow(addWindow());
		if (!person->load(parser, this)) {
			removeWindow(person->getWindow());
			delete person;
			return false;
		}
		_persons[id] = person;
	}

	return true;
}

bool Scene::loadAce() {
	Common::File *ace = loadFile(_id + ".ACE", true);
	if (ace == nullptr)
		return true;
	TextParser parser = TextParser(ace);

	int n = parser.readInt();
	for (int i = 0; i < n; i++) {
		Common::String id = parser.readString();
		deleteFirstLast(id);

		Area *area = new Area(id);
		area->load(parser);
		_areas.push_back(area);
	}

	return true;
}

bool Scene::loadAci() {
	Common::File *aci = loadFile(_id + ".ACI", true);
	if (aci == nullptr)
		return true;
	TextParser parser = TextParser(aci);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);

		// SHADn sections are not sprite animations: they are paths of shadow
		// offsets used by ANIMASHADOW.
		if (id.hasPrefix("SHAD")) {
			Common::Array<Common::Point> path;
			while (!parser.eof()) {
				Common::String token = parser.readString();
				if (token.empty() || token.firstChar() == '[') {
					parser.rewind();
					break;
				}
				Common::Point point;
				point.x = toInt(token);
				point.y = parser.readInt();
				path.push_back(point);
			}
			_shadowPaths[id] = path;
			continue;
		}

		Animation *anim = new Animation(id);
		if (!anim->load(parser, this)) {
			delete anim;
			return false;
		}
	}

	return true;
}

bool Scene::loadIcs() {
	Common::File *ics = loadFile(_id + ".ICS", true);
	if (ics == nullptr)
		return true;
	TextParser parser = TextParser(ics);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Insertion *insertion = new Insertion(id);
		if (!insertion->load(parser, this)) {
			delete insertion;
			return false;
		}
		_insertions[id] = insertion;
	}

	return true;
}

bool Scene::loadFcm() {
	Common::File *fcm = loadFile(_id + ".FCM", true);
	if (fcm == nullptr)
		return true;
	TextParser parser = TextParser(fcm);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Film *film = new Film(id);
		if (!film->load(parser, this)) {
			delete film;
			return false;
		}
		_films[id] = film;
	}

	return true;
}

bool Scene::loadMcc() {
	Common::File *mcc = loadFile(_id + ".MCC", false);
	if (mcc == nullptr)
		return false;
	TextParser parser = TextParser(mcc);

	while (!parser.eof()) {
		Common::String id = parser.readString();
		if (id.empty())
			break;
		deleteFirstLast(id);
		Macro *macro = new Macro(id);
		macro->load(parser);
		_macros[id] = macro;
	}

	return true;
}

Window *Scene::addWindow() {
	Window *window = new Window(Common::Rect(_background->w, _background->h), _windows.size());
	_windows.push_back(window);
	return window;
}

void Scene::removeWindow(Window *window) {
	for (uint32 i = 0; i < _windows.size(); i++) {
		if (_windows[i] == window) {
			_windows.remove_at(i);
			for (uint32 j = i; j < _windows.size(); j++)
				_windows[j]->setOrder(j);
			return;
		}
	}
}

void Scene::activateMacro(const Common::String &id) {
	Common::HashMap<Common::String, Macro*>::const_iterator i = _macros.find(id);
	if (i == _macros.end())
		return;
	// FUN_0040d850 / FUN_00424750 reset the command index and clear the
	// waiting state when a macro is activated by name.
	Macro *macro = i->_value;
	macro->reset();
	macro->setWaiting(false);
	macro->setActive(true);
}

void Scene::scheduleMacroAt(const Common::String &id, int delay) {
	// Original ACTIVEMACROAT (FUN_0041a2c0 case 0x44) keeps one pending
	// delayed activation: DAT_00894886=1, DAT_006da264=0, delay in
	// DAT_008fba00 and the macro name in DAT_007280cc.
	_activeMacroAtMacroId = id;
	_activeMacroAtDelay = delay;
	_activeMacroAtCounter = 0;
	_activeMacroAtPending = true;
}

void Scene::updateActiveMacroAt() {
	// b660 increments DAT_006da264 once per main-loop pass and activates the
	// stored macro when the counter equals DAT_008fba00.
	if (!_activeMacroAtPending)
		return;
	_activeMacroAtCounter++;
	if (_activeMacroAtCounter == _activeMacroAtDelay) {
		activateMacro(_activeMacroAtMacroId);
		_activeMacroAtPending = false;
	}
}

void Scene::addAnimationMacroTrigger(const Common::String &macroId, const Common::String &animationId, int record, int frame) {
	// Original ACTIVEMACROANIMA (FUN_0041a2c0 case 0x72) stores one entry in
	// DAT_006e00a0[animation * 300 + frame] with its record in DAT_007a33c8
	// and the macro name in DAT_00556b70. A later registration for the same
	// animation/frame overwrites the earlier one.
	for (Common::Array<AnimationMacroTrigger>::iterator i = _animationMacroTriggers.begin();
			i != _animationMacroTriggers.end(); ++i) {
		if (i->animationId == animationId && i->frame == frame) {
			i->macroId = macroId;
			i->record = record;
			return;
		}
	}
	AnimationMacroTrigger trigger;
	trigger.macroId = macroId;
	trigger.animationId = animationId;
	trigger.record = record;
	trigger.frame = frame;
	_animationMacroTriggers.push_back(trigger);
}

void Scene::checkAnimationMacroTriggers(const Common::String &animationId, int record, int frame) {
	// b660 checks the trigger table while updating each active animation:
	// the stored record must match DAT_00728a00[animation], and the current
	// frame counter (DAT_00876ce4 for FLX) indexes the table.
	for (Common::Array<AnimationMacroTrigger>::const_iterator i = _animationMacroTriggers.begin();
			i != _animationMacroTriggers.end(); ++i) {
		if (i->animationId == animationId && i->record == record && i->frame == frame)
			activateMacro(i->macroId);
	}
}

void Scene::updatePeriodicMacros(uint32 time) {
	// FUN_0042b660 checks these before running active macros. The original
	// DAT_00524c6c countdown is decremented once per 15 ms logic tick.
	if (time > _periodicLastTime) {
		_periodicAccumulator += time - _periodicLastTime;
		_periodicLastTime = time;
		while (_periodicAccumulator >= (uint32)kLogicTickMs) {
			_periodicAccumulator -= kLogicTickMs;
			_periodicTimer--;
		}
	} else {
		_periodicLastTime = time;
	}

	if (_periodicTimer < 0) {
		activateMacro("CO60");
		_periodicTimer = 3000;
	}
	if (_periodicTimer % 1000 == 0)
		activateMacro("CO30");
	if (_periodicTimer % 300 == 0)
		activateMacro("CO10");
}

GraphicsManager *Scene::getGraphicsManager() const {
	return _vm->getGraphicsManager();
}

Person *Scene::getPerson(const Common::String &id) {
	if (id == "JACK")
		return _vm->getJack();
	return _persons.getValOrDefault(id, nullptr);
}

Area *Scene::getArea(const Common::String &id, int occurrence) {
	if (occurrence < 0)
		return nullptr;
	int seen = 0;
	for (Common::Array<Area *>::const_iterator i = _areas.begin(); i != _areas.end(); ++i) {
		Area *area = *i;
		if (area->getId() != id)
			continue;
		if (seen == occurrence)
			return area;
		seen++;
	}
	return nullptr;
}

bool Scene::isPointInArea(const Area *area, const Common::Point &pos) const {
	if (area == nullptr)
		return false;
	Mouse *mouse = _vm->getMouse();
	const bool pointerMode = (mouse == nullptr || mouse->getCursor() == kCursorPointer);
	// FUN_00412de0: ((DAT_00876ce8[area] != 0) || DAT_008fbb06 != 0) &&
	// (DAT_006b410c[area] != 0) && point-in-polygon.
	if (!area->isSpecActive())
		return false;
	if (pointerMode && !area->isActive())
		return false;
	return area->contains(pos);
}

bool Scene::isAreaTarget(const Area *area, const Common::Point &pos) const {
	if (!isPointInArea(area, pos))
		return false;
	Mouse *mouse = _vm->getMouse();
	const bool pointerMode = (mouse == nullptr || mouse->getCursor() == kCursorPointer);
	// FUN_004245d0 ignores an IGNOREAREA area only with the pointer cursor;
	// other cursor modes (including the held-item cursor) bypass the flag.
	if (pointerMode && area->isIgnored())
		return false;
	return true;
}

void Scene::showFace(const Common::String &id, char side, bool mirrored) {
	// Original SHOWFACE case 0x17: when DAT_008fbae9 (the JACKISWOJ script
	// variable) is set, face index DAT_00539a60 ("JACK") is replaced with
	// DAT_0055676a ("JACKWOJ").
	Face *face = nullptr;
	if (id == "JACK" && _vm->getVariable("JACKISWOJ") != 0)
		face = getFace("JACKWOJ");
	else
		face = getFace(id);
	if (face == nullptr) {
		warning("Scene: Face %s not found", id.c_str());
		return;
	}

	if (side == 'L') {
		_faceLeft = face;
		_leftMirrored = mirrored;
		_leftBlinkActive = false;
		_leftBlinkStep = 0;
	} else if (side == 'R') {
		_faceRight = face;
		_rightBlinkActive = false;
		_rightBlinkStep = 0;
	}
	face->stopTalking();
}

void Scene::hideFace(char side) {
	if (side == 'L') {
		_faceLeft = nullptr;
		_leftBlinkActive = false;
		_leftBlinkStep = 0;
	} else if (side == 'R') {
		_faceRight = nullptr;
		_rightBlinkActive = false;
		_rightBlinkStep = 0;
	}
}

void Scene::hideFaceAt(char side) {
	// Original HIDEFACEAT (case 0x5e) only stores the requested side in
	// DAT_007cd058 and sets DAT_00750a90; FUN_00413dc0 applies the hide later.
	_pendingHideFaceSide = side;
	_pendingHideFace = true;
}

void Scene::updatePendingFaceHide() {
	// FUN_00413dc0 processes the pending HIDEFACEAT only while DAT_008a69b9
	// is clear, i.e. after the TALK/DIALOG cursor scheduler has finished.
	// The original treats anything other than 'L' as the right side.
	if (_pendingHideFace && !_talkActive) {
		_pendingHideFace = false;
		hideFace(_pendingHideFaceSide == 'L' ? 'L' : 'R');
	}
}

bool Scene::playFilm(const Common::String &id, const Common::Point &pos, int mode) {
	Film *film = getFilm(id);
	if (film == nullptr) {
		warning("Scene: Film %s not found", id.c_str());
		return false;
	}
	if (_activeFilm != nullptr)
		_activeFilm->stop();
	_activeFilm = film;
	film->play(pos, mode, _vm->getTotalPlayTime());
	return true;
}

bool Scene::isFilmActive() const {
	return _activeFilm != nullptr && _activeFilm->isPlaying();
}

bool Scene::hasCursorTarget(const Common::Point &pos) {
	Mouse *mouse = _vm->getMouse();
	// Original FUN_00424ea0: scan scene elements for a macro matching the
	// current cursor prefix (POKAZANIE, PATRZENIE, ...).
	for (Common::HashMap<Common::String, Element *>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
		Element *element = i->_value;
		if (!element->contains(pos))
			continue;
		if (getMacro(mouse->getCursorMacroName(element->getId())) != nullptr)
			return true;
	}
	// Original FUN_004245d0: then test scene areas from the last ACE entry
	// backwards, including duplicate names and their individual state flags.
	for (int i = (int)_areas.size() - 1; i >= 0; --i) {
		Area *area = _areas[i];
		if (!isAreaTarget(area, pos))
			continue;
		if (getMacro(mouse->getCursorMacroName(area->getId())) != nullptr)
			return true;
	}
	return false;
}

static bool isExitAreaName(const Common::String &id) {
	// Exit names are the six strings in the original 0x502e10 table
	// (FUN_004467f0 / FUN_00424270).
	static const char *const kExitNames[] = {
		"LEWO", "PRAWO", "DOL", "TO_IN", "UP", "TO_OUT"
	};
	for (int j = 0; j < ARRAYSIZE(kExitNames); j++) {
		if (id.equalsIgnoreCase(kExitNames[j]))
			return true;
	}
	return false;
}

Common::String Scene::getExitAreaNameAt(const Common::Point &pos) const {
	// Original FUN_004247b0: scan ACE areas from the last entry backwards and
	// return the first exit-named active area containing the point. The exit
	// names are the six strings in the 0x502e10 table (FUN_004467f0), which
	// FUN_00424270 also checks against the active-area list.
	for (int i = (int)_areas.size() - 1; i >= 0; --i) {
		Area *area = _areas[i];
		if (!area->isSpecActive() || !area->isActive())
			continue;
		if (!isExitAreaName(area->getId()))
			continue;
		if (area->contains(pos))
			return area->getId();
	}
	return Common::String();
}

bool Scene::hasAnySceneTarget(const Common::Point &pos) const {
	// Original hover resolvers FUN_00424ea0 / FUN_004245d0 set
	// DAT_006c6a76 when any area/object sprite is under the cursor.
	// b660 uses that flag to draw RAMKA.BM around a held item (0x42cc3f).
	for (int i = (int)_areas.size() - 1; i >= 0; --i) {
		if (isAreaTarget(_areas[i], pos))
			return true;
	}
	for (Common::HashMap<Common::String, Person *>::const_iterator i = _persons.begin(); i != _persons.end(); ++i) {
		if (i->_value->hitTest(pos))
			return true;
	}
	Jack *jack = _vm->getJack();
	if (jack != nullptr && jack->hitTest(pos))
		return true;
	for (Common::HashMap<Common::String, Element *>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
		if (i->_value->contains(pos))
			return true;
	}
	return false;
}

void Scene::triggerItemRefusal() {
	// Original FUN_00423f40: generic "that won't work" response when an item
	// is used on a target with neither "<item>-<target>" nor "PIERDOLA-<target>".
	// The localization setup at startup copies the three strings and widths
	// from language-specific data tables; the Russian strings use the same
	// keyboard-layout/Cyrillic byte encoding as the RU DCN and embedded font.
	static const char *kTextsEN[3] = {
		"That won't amount to anythin'.",
		"A guy could do somethin' good with that.",
		"Bad idea."
	};
	static const int kWidthsEN[3] = { 280, 275, 80 };
	static const char *kTextsDE[3] = {
		"So wird das wohl nichts.",
		"Damit kann man sicherlich etwas gescheiteres anstellen.",
		"Keine gute Idee."
	};
	static const int kWidthsDE[3] = { 220, 275, 150 };
	static const char *kTextsPL[3] = {
		"Nie mog\221 tego tu zostawi\215.",
		"To jeszcze mo\247e si\221 przyda\215.",
		"Bardzo g\222upi pomys\222."
	};
	static const int kWidthsPL[3] = { 245, 265, 185 };
	static const char *kTextsRU[3] = {
		"\335nj \341tcgjktpyj.",
		"\335njve vj\346yj yfqnb kexitt ghbvtytybt.",
		"Ytdthyj."
	};
	static const int kWidthsRU[3] = { 280, 275, 80 };
	static const char *kSounds[3] = { "N010.SND", "N020.SND", "N030.SND" };

	const char *const *texts = kTextsEN;
	const int *widths = kWidthsEN;
	switch (_vm->getLanguage()) {
	case Common::DE_DEU:
		texts = kTextsDE;
		widths = kWidthsDE;
		break;
	case Common::PL_POL:
		texts = kTextsPL;
		widths = kWidthsPL;
		break;
	case Common::RU_RUS:
		texts = kTextsRU;
		widths = kWidthsRU;
		break;
	default:
		break;
	}

	_itemRefusalIndex = (_itemRefusalIndex + 1) % 3;
	const int index = _itemRefusalIndex;
	cancelTalk();

	float duration = 0.0f;
	if (Common::File *file = loadFile(_vm->getSoundManager()->getSpeech(kSounds[index]))) {
		if (file->size() >= 12) {
			file->seek(0);
			const uint32 format = file->readUint32LE();
			file->readUint32LE();
			const uint32 samples = file->readUint32LE();
			file->seek(0);
			if (format >= 50 && format <= 53 && samples > 0)
				duration = (float)samples / 44100.0f;
		}
		_itemRefusalSound = _vm->getSoundManager()->playFile(file, Audio::Mixer::kSpeechSoundType);
		if (!_vm->_mixer->isSoundHandleActive(_itemRefusalSound))
			duration = 0.0f;
	}

	const int mouseX = (_vm->getMouse() != nullptr) ? _vm->getMouse()->getPosition().x : 0;
	// Original compares the world-space mouse X with shiftX + 320, which is
	// equivalent to comparing the screen-space mouse X with 320.
	const Common::String speaker = (mouseX > 320) ? "RIGHT" : "LEFT";
	showTalkPhrase(texts[index], widths[index], speaker, duration, 0.013f);
	_talkRefusal = true;
}

void Scene::syncDialogueCursorMode() {
	Mouse *mouse = _vm->getMouse();
	const bool dialogueActive = _activeDialog != nullptr || _talkVisible ||
		_talkActive || _talkDialog != nullptr;

	// Original DIALOG sets DAT_00856f12 (and both DIALOG/TALK set
	// DAT_008fbb34). While those flags are active, b660 skips the normal
	// cursor-mode updates/bullet menu and leaves the standard pointer cursor in place.
	// When the talk/dialog ends, a still-held item must return to cursor mode 5
	// (original restores DAT_008fbb06=5/DAT_00729030=DAT_006db10c at 42ebfb).
	mouse->setModeSwitchEnabled(!dialogueActive);
	if (dialogueActive) {
		if (mouse->getCursor() != kCursorPointer)
			mouse->setCursor(kCursorPointer);
	} else if (_vm->getInventory() != nullptr && _vm->getInventory()->isHolding()) {
		if (mouse->getCursor() != kCursorItem)
			mouse->setCursor(kCursorItem);
	}
}

void Scene::showDialog(Dialog *dialog, const Common::String &speaker) {
	_activeDialog = dialog;
	_dialogSpeaker = speaker;
	_dialogPressedOption = -1;
	_dialogSelectTime = 0;
	if (dialog != nullptr)
		dialog->setAnswer(-1);
	syncDialogueCursorMode();
}

void Scene::hideDialog() {
	_activeDialog = nullptr;
	syncDialogueCursorMode();
}

void Scene::showTalkPhrase(const Common::String &text, int width, const Common::String &speaker, float speechDurationSeconds, float cursorFactor) {
	if (_talkRefusal) {
		if (_vm->_mixer->isSoundHandleActive(_itemRefusalSound))
			_vm->_mixer->stopHandle(_itemRefusalSound);
		_itemRefusalSound = Audio::SoundHandle();
		_talkRefusal = false;
	}

	Common::Point pos;
	Graphics::TextAlign align = Graphics::kTextAlignCenter;
	bool bottom = false;
	char faceSide = 0;
	uint16 faceFill = 0;

	if (speaker == "LEFT") {
		// FUN_0040d1f0: centered on the left screen edge, clamped to x = 1.
		const int halfWidth = width / 2;
		int left = -halfWidth;
		if (left < 0)
			left = 1;
		pos = Common::Point(left, 140);
		faceSide = 'L';
		faceFill = getFaceTextColor('L');
	} else if (speaker == "RIGHT") {
		// FUN_0040d1f0: centered on the right screen edge, clamped to x =
		// 639 - 2*(width/2), matching the original integer arithmetic.
		const int halfWidth = width / 2;
		int left = 640 - halfWidth;
		if (left < 0)
			left = 1;
		else if (640 + halfWidth > 640)
			left = 639 - 2 * halfWidth;
		pos = Common::Point(left, 140);
		// Note: the original FUN_0040d1f0 always clamps a right-edge call to
		// 639 - 2 * (width / 2) for any positive width.
		faceSide = 'R';
		faceFill = getFaceTextColor('R');
	} else if (speaker == "POS") {
		// FUN_0040d450 using the last SETPOSXY anchor (DAT_00503688/8a).
		pos = _fixedTalkPos;
		bottom = true;
	} else {
		Person *person = getPerson(speaker);
		if (person != nullptr) {
			// The original TALK reads the surface descriptor updated by the
			// last sprite blit (FUN_00477b70), so use the last drawn frame
			// rectangle rather than the current walk-frame calculation. This
			// also accounts for active insertion frames.
			Common::Rect bounds = person->getLastDrawRect();
			if (bounds.width() <= 0 || bounds.height() <= 0)
				bounds = person->getDrawRect();
			if (bounds.width() > 0 && bounds.height() > 0) {
				pos = Common::Point(bounds.left + bounds.width() / 2 - _scrollX, bounds.top - 10);
				bottom = true;
			} else {
				pos = Common::Point((int)person->getPosition().x - _scrollX, (int)person->getPosition().y - 100);
				bottom = true;
			}
		} else {
			pos = Common::Point((640 - width) / 2, 140);
		}
	}

	// FUN_00407750 sets DAT_008b1bdc from the voice sample count
	// (samples / 44100.0). Without a voice, FUN_00406750 uses strlen / 10.
	// DAT_00503790 = DAT_008b1bdc / (DAT_006c6a78 * factor) ticks per
	// cursor step, so the cursor ends after DAT_008b1bdc / factor logic
	// ticks regardless of the cursor table length.
	const uint32 textLength = text.size();
	const bool hasVoice = speechDurationSeconds > 0.0f;
	const float durationSeconds = hasVoice
			? speechDurationSeconds
			: (float)textLength / 10.0f;
	const uint32 cursorTicks = (uint32)ceilf(durationSeconds / cursorFactor);
	const uint32 cursorDurationMs = cursorTicks * kLogicTickMs;
	const Common::Array<byte> mouthPattern = buildTalkMouthPattern(text, hasVoice);

	// FUN_00413cc0 marks the active portrait side: RIGHT gets 'R'; LEFT,
	// person, JACK and POS all get 'L'. While that side is marked, b660
	// skips its idle-frame blink branch because FUN_00413dc0 drives it.
	_talkFaceSide = (speaker == "RIGHT") ? 'R' : 'L';
	setTalkText(text, 2, width, pos, align, bottom, faceSide, faceFill, cursorDurationMs, mouthPattern);
	setTalkTimer(textLength, cursorDurationMs);
}

uint16 Scene::getFaceTextColor(char side) const {
	const Face *face = (side == 'L') ? _faceLeft : _faceRight;
	return face != nullptr ? face->getTextColor() : 0;
}

void Scene::setTalkText(const Common::String &text, int color, int width, const Common::Point &pos, Graphics::TextAlign align, bool bottom, char faceSide, uint16 faceFill, uint32 talkDurationMs, const Common::Array<byte> &mouthPattern) {
	_talkText = text;
	_talkColor = CLIP<int>(color, 0, ARRAYSIZE(_textColors) - 1);
	_talkFaceFill = faceFill;
	// Only explicit TALK LEFT / TALK RIGHT draw and animate the portrait.
	// For person/JACK/POS original TALK sets DAT_0085ce44=1, so FUN_00413dc0
	// advances the cursor but skips face redraw (the left idle blink is still
	// suppressed through FUN_00413cc0's DAT_0089d4ab flag). Reset the other
	// portrait so an earlier TALK cannot leave it animating in parallel.
	if (_faceLeft != nullptr) {
		if (faceSide == 'L')
			_faceLeft->startTalking(mouthPattern, talkDurationMs);
		else
			_faceLeft->stopTalking();
	}
	if (_faceRight != nullptr) {
		if (faceSide == 'R')
			_faceRight->startTalking(mouthPattern, talkDurationMs);
		else
			_faceRight->stopTalking();
	}
	_talkWidth = width;
	_talkPos = pos;
	_talkAlign = align;
	_talkBottom = bottom;
	_talkVisible = true;
}

void Scene::setTalkTimer(uint32 textLength, uint32 cursorDurationMs) {
	// TALK sets DAT_008b07f8 = strlen(text) * 3 + 200. FUN_00426920
	// decrements it every third 5 ms timer callback (15 ms per unit).
	// DAT_008a69b9 remains active after this fallback timer expires; only
	// FUN_00413dc0 finishing the cursor unlocks the waiting TALK macro.
	// Russian localisation needs a longer subtitle fallback timer; keep
	// the original English multiplier for the other versions.
	const uint32 now = _vm->getTotalPlayTime();
	const uint32 ticksPerChar = _vm->isVersionRU() ? 4 : 3;
	const uint32 ticks = textLength * ticksPerChar + 200;
	_talkEndTime = now + ticks * kLogicTickMs;
	_talkCursorEndTime = now + cursorDurationMs;
	_talkActive = true;
	syncDialogueCursorMode();
}

void Scene::cancelTalk() {
	if (_talkDialog != nullptr)
		_talkDialog->skip(_vm);
	clearTalkText();
}

void Scene::clearTalkText() {
	_talkVisible = false;
	_talkDialog = nullptr;
	_talkEndTime = 0;
	_talkCursorEndTime = 0;
	_talkActive = false;
	_talkFaceSide = 0;
	if (_vm->_mixer->isSoundHandleActive(_itemRefusalSound))
		_vm->_mixer->stopHandle(_itemRefusalSound);
	_itemRefusalSound = Audio::SoundHandle();
	_talkRefusal = false;
	if (_faceLeft != nullptr)
		_faceLeft->stopTalking();
	if (_faceRight != nullptr)
		_faceRight->stopTalking();
	syncDialogueCursorMode();
}

void Scene::drawUI() {
	const int kScreenWidth = 640;
	const int kScreenHeight = 480;
	const int kFaceSize = 132;
	const int kFaceY = 2;
	const uint32 time = _vm->getTotalPlayTime();
	GraphicsManager *graphics = _vm->getGraphicsManager();

	graphics->clearUI();
	graphics->beginUI();

	// b660's idle blink branches (DAT_00524e66 for the left face modulo
	// 150, DAT_00524e6c for the right face modulo 160). Each blink runs for
	// 25 frames. The original divides the step by 5 (EAX after IDIV) and
	// uses that quotient as DAT_005036c4 index [0,1,2,1,0], so every eye
	// frame is held for 5 main-loop frames and the blink happens once.
	// A side marked by FUN_00413cc0 is skipped here while its talking blink
	// comes from FUN_00413dc0's cursor.
	static const byte kBlinkSequence[] = { 0, 1, 2, 1, 0 };
	static const uint32 kLeftBlinkInterval = 150;
	static const uint32 kRightBlinkInterval = 160;
	static const uint8 kBlinkDuration = 25;
	static const uint8 kBlinkFrameHold = 5;
	const uint32 blinkCounter = _vm->getBlinkFrameCounter();

	int leftEyeFrame = 0;
	if (_faceLeft != nullptr) {
		if (blinkCounter % kLeftBlinkInterval == 0) {
			_leftBlinkActive = true;
			_leftBlinkStep = 0;
		}
		if (_leftBlinkActive && _talkFaceSide != 'L') {
			leftEyeFrame = kBlinkSequence[_leftBlinkStep / kBlinkFrameHold];
			_leftBlinkStep++;
			if (_leftBlinkStep == kBlinkDuration)
				_leftBlinkActive = false;
		}
		graphics->drawBevelRect(Common::Rect(Common::Point(2, kFaceY), kFaceSize, kFaceSize), 0.5f, 2);
		_faceLeft->draw(graphics, Common::Point(2 + 2, kFaceY + 2), time, leftEyeFrame, _leftMirrored);
	}

	int rightEyeFrame = 0;
	if (_faceRight != nullptr) {
		if (blinkCounter % kRightBlinkInterval == 0) {
			_rightBlinkActive = true;
			_rightBlinkStep = 0;
		}
		if (_rightBlinkActive && _talkFaceSide != 'R') {
			rightEyeFrame = kBlinkSequence[_rightBlinkStep / kBlinkFrameHold];
			_rightBlinkStep++;
			if (_rightBlinkStep == kBlinkDuration)
				_rightBlinkActive = false;
		}
		const int faceX = kScreenWidth - kFaceSize - 2;
		graphics->drawBevelRect(Common::Rect(Common::Point(faceX, kFaceY), kFaceSize, kFaceSize), 0.5f, 2);
		_faceRight->draw(graphics, Common::Point(faceX + 2, kFaceY + 2), time, rightEyeFrame);
	}

	if (_talkVisible && !_talkText.empty()) {
		const int width = (_talkWidth > 0) ? _talkWidth : 300;
		TextColor color = _textColors[_talkColor];
		if (_talkFaceFill != 0)
			color.fill = _talkFaceFill;

		if (_talkBottom)
			graphics->drawTextBottom(_talkText, _talkPos.x, _talkPos.y, width, color, _talkAlign);
		else
			graphics->drawTextWrapped(_talkText, _talkPos, width, color, _talkAlign);
	}

	if (_activeDialog != nullptr) {
		const Common::Array<int> order = getDialogOptionOrder();
		int y = kScreenHeight - 10 - (int)order.size() * 24;
		for (uint i = 0; i < order.size(); i++) {
			const DialogOption &option = _activeDialog->getOption(order[i]);
			TextColor color = _textColors[0];
			if (order[i] == _dialogPressedOption)
				color.fill = 0xffff;
			graphics->drawText(option.text, Common::Point(6, y), kScreenWidth - 12, color, Graphics::kTextAlignLeft);
			y += 24;
		}
	}

	_vm->getMouse()->drawBulletMenu(graphics);
	graphics->endUI();
}

Common::Array<int> Scene::getDialogOptionOrder() const {
	Common::Array<int> order;
	Common::Array<int> widths;

	if (_activeDialog == nullptr)
		return order;

	Graphics::Font *font = _vm->getResourceManager()->getFont();
	for (int i = 0; i < _activeDialog->getOptionCount(); i++) {
		const DialogOption &option = _activeDialog->getOption(i);
		if (!option.enabled)
			continue;

		// The original sorts option windows by their text width (stable for
		// equal widths) before placing them on screen.
		const int width = font->getStringWidth(option.text);
		int pos = (int)order.size();
		order.push_back(i);
		widths.push_back(width);
		while (pos > 0 && widths[pos - 1] > widths[pos]) {
			SWAP(order[pos - 1], order[pos]);
			SWAP(widths[pos - 1], widths[pos]);
			pos--;
		}
	}

	return order;
}

Common::File *Scene::loadFile(const Common::String &filename, bool optional) {
	Common::File *file = nullptr;
	if (_pak->hasFile(Common::Path(filename))) {
		file = _vm->getResourceManager()->loadPakFile(*_pak, filename, optional);
	} else if (_pakEx != nullptr && _pakEx->hasFile(Common::Path(filename))) {
		file = _vm->getResourceManager()->loadPakFile(*_pakEx, filename, optional);
	} else {
		// Scene archives may reference global graphics/audio from RESOURCE.PAK
		// or GLOBAL.PAK (for example the JACK portrait).
		file = _vm->getResourceManager()->loadResourceFile(filename, true);
		if (file == nullptr)
			file = _vm->getResourceManager()->loadGlobalFile(filename, true);
		if (file == nullptr && !optional)
			warning("ResourceManager: File not found in PAK: %s", filename.c_str());
	}
	return file;
}

void Scene::playEffect(const Common::String &sound, int left, int right) {
	const int total = CLIP<int>(left + right, 0, 128);
	const int volume = CLIP<int>(total * Audio::Mixer::kMaxChannelVolume / 128, 0, Audio::Mixer::kMaxChannelVolume);
	const int balance = (total > 0) ? CLIP<int>((right - left) * 127 / total, -127, 127) : 0;

	Common::File *file = loadFile(_vm->getSoundManager()->getSfx(sound));
	if (file != nullptr)
		_vm->getSoundManager()->playFile(file, Audio::Mixer::kSFXSoundType, false, volume, balance);
}

void Scene::stopEffectChannel(int channel) {
	if (channel <= 0 || channel >= kEffectChannelCount)
		return;

	EffectChannel &effect = _effectChannels[channel];
	if (!effect.sound.empty()) {
		Common::HashMap<Common::String, int>::iterator i = _effectChannelsBySound.find(effect.sound);
		if (i != _effectChannelsBySound.end() && i->_value == channel)
			_effectChannelsBySound.erase(effect.sound);
	}

	if (_vm->_mixer->isSoundHandleActive(effect.handle))
		_vm->_mixer->stopHandle(effect.handle);

	effect.sound.clear();
	effect.volume = 0;
}

void Scene::startEffect(const Common::String &sound, int channel, int volume) {
	channel = CLIP<int>(channel, 1, kEffectChannelCount - 1);
	stopEffectChannel(channel);

	if (volume <= 0)
		return;

	Common::File *file = loadFile(_vm->getSoundManager()->getSfx(sound));
	if (file == nullptr)
		return;

	const int channelVolume = CLIP<int>(volume, 0, 64) * Audio::Mixer::kMaxChannelVolume / 64;
	EffectChannel &effect = _effectChannels[channel];
	effect.handle = _vm->getSoundManager()->playFile(file, Audio::Mixer::kSFXSoundType, false, channelVolume);
	if (!_vm->_mixer->isSoundHandleActive(effect.handle))
		return;

	effect.sound = sound;
	effect.volume = volume;
	_effectChannelsBySound[sound] = channel;
}

void Scene::playSoundEffect(const Common::String &sound, int channel, int volume) {
	if (channel == 0) {
		startEffect(sound, 1, volume);
		startEffect(sound, 2, volume);
	} else {
		// Keep 11..20 as separate logical slots. The original normalizes them
		// into 1..10 but reserves those slots in its four-channel mixer pool;
		// without that reservation, normalizing would make volume changes on
		// one sound affect another.
		startEffect(sound, channel, volume);
	}
}

void Scene::setEffectVolume(const Common::String &sound, int volume) {
	Common::HashMap<Common::String, int>::const_iterator i = _effectChannelsBySound.find(sound);
	if (i == _effectChannelsBySound.end())
		return;

	const int channel = i->_value;
	if (channel <= 0 || channel >= kEffectChannelCount)
		return;

	EffectChannel &effect = _effectChannels[channel];
	if (!_vm->_mixer->isSoundHandleActive(effect.handle))
		return;

	if (volume <= 0) {
		stopEffectChannel(channel);
		return;
	}

	effect.volume = CLIP<int>(volume, 0, 64);
	const int channelVolume = effect.volume * Audio::Mixer::kMaxChannelVolume / 64;
	_vm->_mixer->setChannelVolume(effect.handle, channelVolume);
}

void Scene::stopEffect(const Common::String &sound) {
	Common::HashMap<Common::String, int>::const_iterator i = _effectChannelsBySound.find(sound);
	if (i != _effectChannelsBySound.end())
		stopEffectChannel(i->_value);
}

bool Scene::isEffectPlaying(const Common::String &sound) {
	Common::HashMap<Common::String, int>::const_iterator i = _effectChannelsBySound.find(sound);
	if (i == _effectChannelsBySound.end())
		return false;

	const int channel = i->_value;
	if (channel <= 0 || channel >= kEffectChannelCount)
		return false;

	const EffectChannel &effect = _effectChannels[channel];
	return effect.sound == sound && _vm->_mixer->isSoundHandleActive(effect.handle);
}

Graphics::Surface *Scene::loadSurface(const Common::String &filename, int bpp) {
	Common::File *file = loadFile(filename);
	if (file == nullptr || file->size() <= 1)
		return nullptr;

	if (bpp == 16) {
		return _vm->getGraphicsManager()->loadRawBitmap(file);
	} else if (bpp == 8) {
		return _vm->getGraphicsManager()->loadPaletteBitmap(file);
	} else {
		warning("GraphicsManager: Unknown bpp '%d'", bpp);
		return nullptr;
	}
}

void Scene::moveWindowOver(Window *w1, Window *w2) {
	uint32 order1 = w1->getOrder();
	uint32 order2 = w2->getOrder();
	if (order1 >= order2)
		return;

	// Shift all windows back one (between w1 and w2)
	for (uint32 i = order1; i < order2; i++) {
		_windows[i] = _windows[i + 1];
		_windows[i]->setOrder(i);
	}
	// Place w1 at w2 position
	_windows[order2] = w1;
	w1->setOrder(order2);
}

void Scene::moveWindowUnder(Window *w1, Window *w2) {
	uint32 order1 = w1->getOrder();
	uint32 order2 = w2->getOrder();
	if (order1 < order2)
		return;

	// Shift all windows forward one (between w1 and w2)
	for (uint32 i = order1; i > order2; i--) {
		_windows[i] = _windows[i - 1];
		_windows[i]->setOrder(i);
	}
	// Place w1 at w2 position
	_windows[order2] = w1;
	w1->setOrder(order2);
}

void Scene::zSort(Person *person) {
	// SETCHKPRIOR 0 disables the original automatic z-order check for this
	// person (DAT_00856f13 for JACK, DAT_007d30dc[] for scene persons).
	if (!person->isCheckPriorityEnabled())
		return;
	Person *jack = _vm->getJack();
	Window *currentWindow = person->getWindow();
	if (currentWindow == nullptr || !currentWindow->isVisible())
		return;
	const bool currentIsJack = (person == jack);

	// FUN_0042b660 does not compare against every scene object. The original
	// collects the objects whose drawn rectangles overlap the current frame
	// (FUN_004751c0, called from the render registration in FUN_00477bf0) and
	// sorts only against that list. This is essential for SC001: PET.001 is
	// far below POL2/JBKA at the end of the scene and must not be compared
	// against them, otherwise moving POL2 under PET also shifts it under JBKA.
	const Common::Rect currentRect = person->getLastDrawRect();
	if (currentRect.isEmpty())
		return;

	int currentIndex = -1;
	for (uint32 i = 0; i < _windows.size(); i++) {
		if (_windows[i] == currentWindow) {
			currentIndex = (int)i;
			break;
		}
	}
	if (currentIndex < 0)
		return;

	struct SortTarget {
		Person *person;
		Element *element;
	};
	Common::Array<SortTarget> targets;

	auto overlaps = [](const Common::Rect &a, const Common::Rect &b) {
		// FUN_004751c0 uses strict rectangle intersection tests.
		return a.left < b.right && b.left < a.right &&
			a.top < b.bottom && b.top < a.bottom;
	};

	auto collectWindow = [&](Window *window) {
		if (window == nullptr || window == currentWindow || !window->isVisible())
			return;

		Person *ownerPerson = nullptr;
		Element *ownerElement = nullptr;
		if (jack != nullptr && jack->getWindow() == window) {
			ownerPerson = jack;
		} else {
			for (Common::HashMap<Common::String, Person *>::const_iterator i = _persons.begin(); i != _persons.end(); ++i) {
				if (i->_value->getWindow() == window) {
					ownerPerson = i->_value;
					break;
				}
			}
			if (ownerPerson == nullptr) {
				for (Common::HashMap<Common::String, Element *>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
					if (i->_value->getWindow() == window) {
						ownerElement = i->_value;
						break;
					}
				}
			}
		}
		if (ownerPerson == nullptr && ownerElement == nullptr)
			return;

		Common::Rect otherRect = ownerPerson != nullptr
			? ownerPerson->getLastDrawRect()
			: window->getLastDrawRect();
		if (otherRect.isEmpty() && ownerPerson != nullptr)
			otherRect = window->getLastDrawRect();
		if (otherRect.isEmpty() || !overlaps(currentRect, otherRect))
			return;

		SortTarget target;
		target.person = ownerPerson;
		target.element = ownerElement;
		targets.push_back(target);
	};

	// FUN_004751c0 appends overlapping objects below the current draw-order
	// index first, then the ones above it, both in ascending order.
	for (int i = 0; i < currentIndex; i++)
		collectWindow(_windows[i]);
	for (uint32 i = (uint32)currentIndex + 1; i < _windows.size(); i++)
		collectWindow(_windows[i]);

	auto moveCurrentUnder = [&](Window *otherWindow) {
		const uint32 currentOrder = currentWindow->getOrder();
		const uint32 otherOrder = otherWindow->getOrder();
		if (otherOrder < currentOrder)
			moveWindowUnder(currentWindow, otherWindow);
	};
	auto moveCurrentOver = [&](Window *otherWindow) {
		const uint32 currentOrder = currentWindow->getOrder();
		const uint32 otherOrder = otherWindow->getOrder();
		if (otherOrder > currentOrder)
			moveWindowOver(currentWindow, otherWindow);
	};

	auto sortAgainstPerson = [&](Person *other) {
		if (other == person || other == nullptr)
			return;
		Window *otherWindow = other->getWindow();
		if (otherWindow == nullptr || !otherWindow->isVisible())
			return;
		const float currentY = person->getPosition().y;
		const float otherY = other->getPosition().y;
		if (currentY < otherY)
			moveCurrentUnder(otherWindow);
		else if (currentY > otherY)
			moveCurrentOver(otherWindow);
	};

	auto sortAgainstElement = [&](Element *element) {
		if (element == nullptr)
			return;
		Window *elementWindow = element->getWindow();
		if (elementWindow == nullptr || !elementWindow->isVisible())
			return;
		const Vector2 pos = person->getPosition();
		const int px = (int)pos.x;
		const int py = (int)pos.y;

		if (currentIsJack) {
			// Original FUN_0042b660 JACK branch uses the bounding-vertex
			// shortcuts before the polygon edge tests.
			if (element->priorityAboveAllVertices(py)) {
				moveCurrentUnder(elementWindow);
				return;
			}
			if (element->priorityBelowAllVertices(py)) {
				moveCurrentOver(elementWindow);
				return;
			}
		}

		const bool aboveRight = element->priorityAboveRightEdges(px, py);
		if (aboveRight) {
			if (!element->priorityBelowLeftEdges(px, py))
				moveCurrentUnder(elementWindow);
		} else if (element->priorityBelowLeftEdges(px, py)) {
			moveCurrentOver(elementWindow);
		}
	};

	for (Common::Array<SortTarget>::const_iterator i = targets.begin(); i != targets.end(); ++i) {
		if (i->person != nullptr)
			sortAgainstPerson(i->person);
		else
			sortAgainstElement(i->element);
	}
}

bool Scene::initialize() {
	// Original scene setup (0x447a8a, 0x42be99, 0x42bd18/2d): scroll disabled
	// by default, bounds 0..376, margins 120, no direction, POSSCROLL -1000.
	_scrollX = 0;
	_scrollX1 = 0;
	_scrollX2 = 0x178;
	_scrollMarginL = 0x78;
	_scrollMarginR = 0x78;
	_scrollDir = 0;
	_scrollEnabled = false;
	_posScrollLeftX = _posScrollLeftY = -1000;
	_posScrollRightX = _posScrollRightY = -1000;
	_scrollReturnCursor = 0;
	_scrollMoved = false;
	_scrollPrevMoved = false;

	Common::String actionExt = ".PHK";
	Common::String dataExt = ".PH2";
	if (_vm->isVersionSP()) {
		actionExt = ".PAK";
		dataExt = ".PA2";
	}
	_pak = _vm->getResourceManager()->loadPakArchive(_id + actionExt);
	if (Common::File::exists(Common::Path(_id + dataExt)))
		_pakEx = _vm->getResourceManager()->loadPakArchive(_id + dataExt);

	if (_pak == nullptr)
		return false;

	if (_vm->getJack())
		_vm->getJack()->setScene(this);

	if (!loadCcg() ||
		!loadGlobalCcg() ||
		!loadDcn() ||
		!loadFcc() ||
		!loadPcs() ||
		!loadAce() ||
		!loadAci() ||
		!loadGlobalIcs() ||
		!loadIcs() ||
		!loadFcm() ||
		!loadGlobalMcc() ||
		!loadMcc())
		return false;

	// The original loads CIEN1.BM once and uses it as the default shadow
	// mask for SETSHADOW/MINSHADOW/MAXSHADOW.
	_shadowSurface = loadSurface("CIEN1.BM", 8);

	_vm->getJack()->setWindow(addWindow());

	// FUN_0042b660 resets the automatic priority check to enabled for JACK
	// and every scene person at scene start; SETCHKPRIOR can then disable it.
	_vm->getJack()->setCheckPriority(true);
	for (Common::HashMap<Common::String, Person *>::const_iterator i = _persons.begin(); i != _persons.end(); ++i)
		i->_value->setCheckPriority(true);

	// Original 0x42c028 resets the per-person CHKDISTANCE flags at scene start.
	for (Common::HashMap<Common::String, Person *>::const_iterator i = _persons.begin(); i != _persons.end(); ++i)
		i->_value->setCheckDistance(false);
	_scriptLocked = false;
	_saveable = true;
	_checkDistanceAutoWalk = false;
	_jackPath.clear();
	_jackPathIndex = 0;
	_jackPathActive = false;
	_jackPathPointRotateSaved = false;

	// The original resets DAT_007ad60c to 1 at scene start (0x42c179), so
	// Jack's shadow is enabled by default even without SETSHADOW JACK.
	// Scenes that want it off must issue SETSHADOW JACK 0 explicitly.
	getShadowState("JACK").enabled = true;

	// PCS files carry a per-person shadow flag. Values 0 and 2 disable the
	// default mask; other values enable it (DAT_006a19b0 in the original).
	for (Common::HashMap<Common::String, Person *>::const_iterator i = _persons.begin(); i != _persons.end(); ++i) {
		if (i->_value->hasShadow()) {
			ShadowState &state = getShadowState(i->_key);
			state.enabled = true;
		}
	}

	// FUN_0042b660 resets DAT_0089cbdf/DAT_00524b30 to 0 at scene start;
	// scripts opt in with POINTROTATE 1 (e.g. SC026).
	_pointRotate = 0;

	uint32 time = _vm->getTotalPlayTime();
	Macro *preMacro = _macros["PRE"];
	preMacro->setActive(true);
	while (preMacro->isActive())
		preMacro->execute(_vm->getScriptInterpreter(), time);
	_periodicTimer = 2999;
	_periodicLastTime = _vm->getTotalPlayTime();
	_periodicAccumulator = 0;
	_macros["INIT"]->setActive(true);
	syncDialogueCursorMode();

	_scrollLastTime = _vm->getTotalPlayTime();
	_scrollAccumulator = 0;

	return true;
}

bool Scene::isSaveableForNewSave() const {
	// Original b660 0x42c8be..0x42c91b: SC000C and SC002 never allow saving;
	// other scenes (except SC005B) need LAST != 0. SAVABLE modifies the flag
	// used by this check.
	if (_id.equalsIgnoreCase("SC000C") || _id.equalsIgnoreCase("SC002"))
		return false;
	if (!_id.equalsIgnoreCase("SC005B") && _vm->getVariableValue("LAST") == 0)
		return false;
	return _saveable;
}

bool Scene::canOpenInventory() const {
	// Original FUN_0042b660 inventory entry checks (0x43860c..0x4386b8):
	// active gameplay, no bullet menu, no active faces, MENU != 0, no
	// scroll movement this tick, no screen transition, no pending TAKE/item
	// cursor, no film/dialogue/talk. Cutscene macros are normally locked
	// (DAT_006c0488), so also refuse while a locked macro or insertion is
	// running: during SC001's INIT cutscene F1 must not open the inventory.
	Mouse *mouse = _vm->getMouse();
	Jack *jack = _vm->getJack();
	if (jack == nullptr || mouse == nullptr)
		return false;
	if (mouse->isBulletMenuActive())
		return false;
	if (_faceLeft != nullptr || _faceRight != nullptr)
		return false;
	if (_activeFilm != nullptr || _activeDialog != nullptr || _talkVisible)
		return false;
	if (_vm->getVariableValue("MENU") == 0)
		return false;
	if (_scrollMoved)
		return false;
	if (_scriptLocked)
		return false;
	for (Common::HashMap<Common::String, Macro *>::const_iterator i = _macros.begin(); i != _macros.end(); ++i) {
		if (i->_value->isActive() && i->_value->isLocked())
			return false;
	}
	if (Insertion *ins = jack->getInsertion()) {
		if (ins->isPlaying())
			return false;
	}
	for (Common::HashMap<Common::String, Person *>::const_iterator i = _persons.begin(); i != _persons.end(); ++i) {
		if (Insertion *ins = i->_value->getInsertion()) {
			if (ins->isPlaying())
				return false;
		}
	}
	return true;
}

bool Scene::run() {
	uint32 time = _vm->getTotalPlayTime();

	// Original 14 ms timer callback FUN_00426ba0 (0x426e57..0x426f0f):
	// while SETSCROLL is enabled and a scroll direction is requested, move
	// the camera 4 px per tick within the SETSCROLLX1..SETSCROLLX2 bounds.
	if (time >= _scrollLastTime) {
		_scrollAccumulator += time - _scrollLastTime;
		_scrollLastTime = time;
	} else {
		_scrollLastTime = time;
		_scrollAccumulator = 0;
	}
	while (_scrollAccumulator >= 14) {
		_scrollAccumulator -= 14;
		// Original timer clears DAT_00875f08 at the start of each tick and
		// sets it again only when the camera actually moved.
		_scrollMoved = false;
		if (!_scrollEnabled)
			continue;
		if (_scrollDir > 0 && _scrollX < _scrollX2) {
			_scrollX += 4;
			_scrollMoved = true;
		} else if (_scrollDir < 0 && _scrollX > _scrollX1) {
			_scrollX -= 4;
			_scrollMoved = true;
		}
	}

	Inventory *inventory = _vm->getInventory();
	if (inventory != nullptr && !inventory->isOpen()) {
		bool openRequested = _vm->consumeAction(OrlandoAction::Inventory);
		Mouse *mouse = _vm->getMouse();
		// Original 0x4385e4: right mouse button with a held item
		// (cursor mode 5) also opens the inventory.
		if (!openRequested && mouse != nullptr && mouse->getCursor() == kCursorItem)
			openRequested = mouse->consumeRightClick();
		if (openRequested && canOpenInventory()) {
			_scrollDir = 0;
			inventory->open(this);
			// Do not let the same right-button press close the screen
			// immediately in Inventory::update on this frame.
			if (mouse != nullptr)
				mouse->consumeRightClick();
		}
	}
	if (inventory != nullptr && inventory->isOpen()) {
		const bool stillOpen = inventory->update(time, this);
		Mouse *mouse = _vm->getMouse();
		mouse->updateCursorAnimation(time, false, false);
		mouse->setVisible(true);
		if (stillOpen)
			inventory->draw(_vm->getGraphicsManager());
		return true;
	}

	// FUN_0042b660 copies the mouse position into the MOUSEX/MOUSEY script
	// variables (DAT_006c0492 / DAT_006db142) on every main-loop frame.
	// The original adds DAT_009ca6a4 to the hardware X coordinate first, so
	// these variables are in scene/world coordinates.
	const Common::Point screenMousePos = _vm->getMouse()->getPosition();
	const Common::Point scriptMousePos(screenMousePos.x + _scrollX, screenMousePos.y);
	_vm->getVariable("MOUSEX") = scriptMousePos.x;
	_vm->getVariable("MOUSEY") = scriptMousePos.y;

	// Original 0x43023f: only SC000D/SC008B (DAT_00658380 != 0) use direct
	// mouse-edge scrolling without the scroll cursor; normal scenes go
	// through updateScrollCursor() after macros run.
	if (_id.equalsIgnoreCase("SC000D") || _id.equalsIgnoreCase("SC008B")) {
		const int rawWorldMouseX = _vm->getMouse()->getRawPosition().x + _scrollX;
		if (rawWorldMouseX < _scrollX + 20)
			_scrollDir = -1;
		else if (rawWorldMouseX > _scrollX + 620)
			_scrollDir = 1;
	}

	updatePeriodicMacros(time);
	updateActiveMacroAt();

	// b660 increments DAT_00524e66/DAT_00524e6c once per main-loop frame,
	// before its portrait blink branches run.
	_vm->advanceBlinkFrameCounter();

	// Run commands
	bool locked = false;
	for (Common::HashMap<Common::String, Macro*>::const_iterator i = _macros.begin(); i != _macros.end(); ++i) {
		Macro *macro = i->_value;
		macro->execute(_vm->getScriptInterpreter(), time);
		if (!locked && macro->isActive() && macro->isLocked())
			locked = true;
	}
	_scriptLocked = locked;
	syncDialogueCursorMode();
	updateScrollCursor(time);

	// Original b660 case 0x76 region gates the bullet menu on an active
	// scene, no active faces/dialogue/film and a held right button. The
	// original right-click only opens the bullet menu; it never cycles modes.
	const bool bulletAllowed = _vm->getJack() != nullptr && !locked && _activeFilm == nullptr &&
		_faceLeft == nullptr && _faceRight == nullptr;
	const bool bulletConsumed = _vm->getMouse()->updateBulletMenu(bulletAllowed);

	Mouse *mouse = _vm->getMouse();
	const bool cursorDialogueActive = !mouse->isModeSwitchEnabled();

	// Original b660 0x42d9e2..0x42db50: when the normal cursor mode is the
	// pointer (DAT_008fbafa == 0) and the mouse hovers an active exit area,
	// switch to the matching directional cursor (LEWO/PRAWO/DOL/TO_IN/UP/
	// TO_OUT -> modes 0x0a/0x0b/0x0d/0x0e/0x0f/0x11). Leaving the area
	// restores the pointer. Item, dialogue, bullet menu and scroll cursors
	// take precedence.
	if (!cursorDialogueActive && !mouse->isBulletMenuActive()) {
		const CursorMode cursor = mouse->getCursor();
		const bool isArrowCursor = cursor >= kCursorArrowLeft && cursor <= kCursorArrowOut;
		if (cursor == kCursorPointer || isArrowCursor) {
			const Common::Point mousePos = mouse->getPosition();
			const Common::Point worldPos(mousePos.x + _scrollX, mousePos.y);
			const Common::String exitArea = getExitAreaNameAt(worldPos);
			CursorMode exitCursor = kCursorPointer;
			if (exitArea.equalsIgnoreCase("LEWO"))
				exitCursor = kCursorArrowLeft;
			else if (exitArea.equalsIgnoreCase("PRAWO"))
				exitCursor = kCursorArrowRight;
			else if (exitArea.equalsIgnoreCase("DOL"))
				exitCursor = kCursorArrowDown;
			else if (exitArea.equalsIgnoreCase("TO_IN"))
				exitCursor = kCursorArrowIn;
			else if (exitArea.equalsIgnoreCase("UP"))
				exitCursor = kCursorArrowUp;
			else if (exitArea.equalsIgnoreCase("TO_OUT"))
				exitCursor = kCursorArrowOut;
			if (exitCursor != kCursorPointer)
				mouse->setCursor(exitCursor);
			else if (isArrowCursor)
				mouse->setCursor(kCursorPointer);
		}
	}

	// Cursor frame animations and type-change transition (FUN_00425670 /
	// FUN_00426300). The hover animation is active only when the element or
	// area under the cursor has a macro for the current cursor type.
	bool cursorTarget = false;
	const Common::Point hoverMousePos(mouse->getPosition().x + _scrollX, mouse->getPosition().y);
	if (mouse->getCursor() <= kCursorTake && !cursorDialogueActive)
		cursorTarget = hasCursorTarget(hoverMousePos);
	else if (mouse->getCursor() == kCursorItem && !cursorDialogueActive)
		cursorTarget = hasAnySceneTarget(hoverMousePos);
	mouse->updateCursorAnimation(time, cursorTarget, cursorDialogueActive);
	mouse->setVisible(_activeDialog != nullptr || !locked);

	// Handle player input
	if (_vm->getJack()) {
		Jack *jackActor = _vm->getJack();
		const bool jackWasWalking = jackActor->isWalking();
		jackActor->update(time, this);
		updateJackPath(time);
		// Original 0x431a17 clears DAT_006db11d once Jack stops after an
		// automatic CHKDISTANCE move.
		if (_checkDistanceAutoWalk && !jackActor->isWalking() && !jackActor->isTurning())
			_checkDistanceAutoWalk = false;

		// Original 0x431be8..0x431c9c: while Jack is walking, request a
		// camera scroll when both Jack and his walk destination cross the
		// SCROLLMARGINL/R thresholds. The direction persists until changed.
		if (jackWasWalking) {
			const float jackX = jackActor->getPosition().x;
			const int destX = jackActor->getDestination().x;
			const int leftBoundary = _scrollX + _scrollMarginL;
			const int rightBoundary = _scrollX + 640 - _scrollMarginR;
			if (jackX < leftBoundary && destX < leftBoundary)
				_scrollDir = -1;
			else if (jackX > rightBoundary && destX > rightBoundary)
				_scrollDir = 1;
		}

		if (bulletConsumed) {
			// The bullet menu consumed this frame's mouse input; do not let
			// the same left click activate scene elements or walk areas.
		} else if (_activeFilm != nullptr) {
			// Original RUNFILMP (FUN_0040f3f0) runs synchronously until all
			// frames and the final post-delay finish; there is no mouse check
			// in that loop. Swallow clicks while the film is active so they
			// cannot skip it or activate scene macros.
		} else if (_activeDialog == nullptr && _talkVisible && (_talkDialog != nullptr || _talkRefusal) &&
				_vm->getMouse()->getLeftButton() == kButtonReleased) {
			// The original lets a click cut off the current subtitle/voice,
			// including TALK commands with the '+' (non-waiting) flag.
			cancelTalk();
		} else if (_activeDialog != nullptr) {
			const Common::Point mousePos = _vm->getMouse()->getPosition();
			const ButtonState button = _vm->getMouse()->getLeftButton();
			const Common::Array<int> order = getDialogOptionOrder();

			int hoveredOption = -1;
			int y = 480 - 10 - (int)order.size() * 24;
			for (uint i = 0; i < order.size(); i++) {
				if (mousePos.y >= y && mousePos.y < y + 24)
					hoveredOption = order[i];
				y += 24;
			}

			if (button == kButtonPressed && hoveredOption >= 0) {
				// In the original the selected option turns white while the
				// left button is held down (FUN_0040c4f0 / FUN_0040bdc0).
				_dialogPressedOption = hoveredOption;
				_dialogSelectTime = 0;
			} else if (button == kButtonReleased) {
				if (hoveredOption >= 0) {
					_dialogPressedOption = hoveredOption;
					if (_dialogSelectTime == 0)
						_dialogSelectTime = time;
				} else {
					_dialogPressedOption = -1;
					_dialogSelectTime = 0;
				}
			}

			// The original waits 200 ms after the mouse release before it
			// removes the option windows and accepts the answer.
			if (_dialogPressedOption >= 0 && _dialogSelectTime != 0 &&
					time - _dialogSelectTime >= 200) {
				const int option = _dialogPressedOption;
				Dialog *dialog = _activeDialog;
				const DialogOption &selected = dialog->getOption(option);
				const int width = selected.width > 0 ? selected.width : 300;

				// The selected answer is spoken by the DIALOG speaker and must
				// still be displayed as a TALK phrase while its voice plays.
				// The selected-answer path uses __DAT_00502b74 (0.013), while
				// TALK itself uses __DAT_00502b78 (0.014).
				cancelTalk();
				dialog->setAnswer(option);
				dialog->talkOption(_vm, option);
				showTalkPhrase(selected.text, width, _dialogSpeaker, dialog->getSpeechDuration(), 0.013f);
				setTalkDialog(dialog);
				_activeDialog = nullptr;
				_dialogPressedOption = -1;
				_dialogSelectTime = 0;
			}
		} else if (!locked &&
				_vm->getMouse()->getCursor() != kCursorScrollLeft &&
				_vm->getMouse()->getCursor() != kCursorScrollRight) {
			const ButtonState leftButton = _vm->getMouse()->getLeftButton();
			const Common::Point clickMousePos = _vm->getMouse()->getPosition();
			const Common::Point sceneMousePos(clickMousePos.x + _scrollX, clickMousePos.y);
			bool openedJackInventory = false;

			// JACKISMENU (VARIABLE.ALL, toggled by the hidden coat button)
			// makes clicking on Jack open the inventory. Original:
			// FUN_00424860 resolves the target under the held left button
			// and sets DAT_008fba80 when the target is JACK and
			// JACKISMENU != 0; FUN_0042b660 then opens the inventory.
			if (inventory != nullptr && !inventory->isHolding() && _vm->getVariable("JACKISMENU") != 0 &&
					canOpenInventory() &&
					(leftButton == kButtonPressed || leftButton == kButtonReleased)) {
				Jack *jack = _vm->getJack();
				if (jack != nullptr && jack->hitTest(sceneMousePos)) {
					inventory->open(this);
					openedJackInventory = true;
				}
			}

			if (!openedJackInventory && leftButton == kButtonReleased) {
				if (inventory != nullptr && inventory->isHolding()) {
					// Original held-item click handling: areas first
					// (FUN_00424330), then sprite objects/persons
					// (FUN_00424860). Each target first tries "<item>-<id>",
					// then the default "PIERDOLA-<id>" macro. If no active
					// target is hit at all, FUN_00419b30 stows the item back
					// into the inventory (0x4300be).
					const Common::String heldName = inventory->getHeldName();
					bool handled = false;
					bool targetHit = false;
					auto tryTarget = [&](const Common::String &targetId) -> bool {
						Common::String macroName = heldName + "-" + targetId;
						if (getMacro(macroName) != nullptr) {
							activateMacro(macroName);
							return true;
						}
						macroName = "PIERDOLA-" + targetId;
						if (getMacro(macroName) != nullptr) {
							activateMacro(macroName);
							return true;
						}
						return false;
					};

					for (int i = (int)_areas.size() - 1; i >= 0 && !handled; --i) {
						Area *area = _areas[i];
						// Original FUN_00424330 -> FUN_00412de0: in held-item
						// cursor mode 5 SETAREA and IGNOREAREA are bypassed,
						// but SETSPECAREA still hides the area.
						if (!isPointInArea(area, sceneMousePos))
							continue;
						targetHit = true;
						if (tryTarget(area->getId()))
							handled = true;
					}
					for (Common::HashMap<Common::String, Person *>::const_iterator i = _persons.begin();
							i != _persons.end() && !handled; ++i) {
						if (!i->_value->hitTest(sceneMousePos))
							continue;
						targetHit = true;
						if (tryTarget(i->_key))
							handled = true;
					}
					if (!handled) {
						Jack *jack = _vm->getJack();
						if (jack != nullptr && jack->hitTest(sceneMousePos)) {
							targetHit = true;
							if (tryTarget("JACK"))
								handled = true;
						}
					}
					for (Common::HashMap<Common::String, Element *>::const_iterator i = _elements.begin();
							i != _elements.end() && !handled; ++i) {
						if (!i->_value->contains(sceneMousePos))
							continue;
						targetHit = true;
						if (tryTarget(i->_value->getId()))
							handled = true;
					}
					if (!handled) {
						if (targetHit)
							triggerItemRefusal();
						else
							inventory->stowHeldItem();
					}
				} else {
					bool clicked = false;
					Common::Point mousePos = sceneMousePos;

					// Check if the mouse is over an area (original FUN_00424330
					// scans the ACE area list from the last entry backwards).
					// With an arrow exit cursor, FUN_004242f0/FUN_00424270
					// restrict the search to active exit-named areas; this
					// lets PRAWO win over the overlapping ZAULEKL area in
					// SC005B once the policeman is gone (UMYTY == 1).
					const CursorMode clickCursor = _vm->getMouse()->getCursor();
					const bool arrowCursor = clickCursor >= kCursorArrowLeft &&
						clickCursor <= kCursorArrowOut;
					for (int i = (int)_areas.size() - 1; i >= 0; --i) {
						Area *area = _areas[i];
						bool hit = false;
						if (arrowCursor) {
							hit = area->isSpecActive() && area->isActive() &&
								isExitAreaName(area->getId()) && area->contains(mousePos);
						} else {
							hit = isAreaTarget(area, mousePos);
						}
						if (hit) {
							// Original FUN_00424330 (0x424330) only consumes the
							// click if the cursor-prefixed area macro exists
							// (FUN_0040d850), or for the special WALKAREA blocker.
							// Areas without a macro (e.g. SC014 DYWAN carpet used
							// only by PInArea) fall through to ground walking.
							const Common::String macroId = _vm->getMouse()->getCursorMacroName(area->getId());
							if (getMacro(macroId) != nullptr) {
								clicked = true;
								activateMacro(macroId);
							} else if (!arrowCursor && area->getId().equalsIgnoreCase("WALKAREA")) {
								clicked = true;
							}
							break;
						}
					}

					// Check if mouse is over an element only when no area was
					// hit (original b660 calls FUN_00424330 before FUN_00424860).
					if (!clicked) {
						for (Common::HashMap<Common::String, Element *>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
							if (i->_value->contains(mousePos)) {
								// Original FUN_00424860 (0x424860) likewise
								// requires a matching cursor-prefixed macro; a
								// static element without one must not block
								// clicking the walk region behind/under it.
								const Common::String macroId = _vm->getMouse()->getCursorMacroName(i->_value->getId());
								if (getMacro(macroId) != nullptr) {
									clicked = true;
									activateMacro(macroId);
								}
								break;
							}
						}
					}

					// Check if mouse is over a walk region
					if (!clicked && _vm->getMouse()->getCursor() == kCursorPointer) {
						for (Common::Array<Triangle>::const_iterator i = _walkRegions.begin(); i != _walkRegions.end(); ++i) {
							if (i->contains(mousePos)) {
								// Original 42fe66 calls FUN_0042ad50; when a
								// tagged CHKDISTANCE person is within 200*scale
								// of Jack, the click-to-walk is ignored.
								if (!isCheckDistanceGuardActive()) {
									// Original 42fe76 clears DAT_006db11d.
									_checkDistanceAutoWalk = false;
									startJackWalk(mousePos, time, true);
								}
								break;
							}
						}
					}
				}
			}
		}
	}

	// Update scene elements
	for (Common::HashMap<Common::String, Element*>::const_iterator i = _elements.begin(); i != _elements.end(); ++i) {
		i->_value->update(time);
	}
	for (Common::HashMap<Common::String, Person*>::const_iterator i = _persons.begin(); i != _persons.end(); ++i) {
		i->_value->update(time, this);
	}

	if (_activeFilm != nullptr) {
		_activeFilm->update(time);
		if (!_activeFilm->isPlaying())
			_activeFilm = nullptr;
	}

	// DAT_008a69b9 (cursor/face scheduler) runs until FUN_00413dc0 reaches
	// DAT_006c6a78; that is also when the waiting TALK macro is released and
	// when the original stops the speech channels (FUN_004030a0 and the
	// DAT_00863244 channel cleanup in FUN_00413dc0).
	// The DAT_008b07f8 fallback timer calls FUN_0040d710, which only destroys
	// the talk text window and clears DAT_008fbb34: the subtitle disappears,
	// but the voice track keeps playing until the cursor finishes.
	if (_talkActive) {
		if (time >= _talkCursorEndTime) {
			if (_talkDialog != nullptr)
				_talkDialog->skip(_vm);
			clearTalkText();
		} else if (_talkVisible && _talkEndTime != 0 && time >= _talkEndTime) {
			_talkVisible = false;
			_talkEndTime = 0;
		}
	}
	updatePendingFaceHide();

	// Draw scene windows. Person/insertion PBM frames are brightness-scaled
	// into their own windows by Person::draw; the raw background, elements,
	// shadows and UI overlays are not darkened.
	GraphicsManager *graphics = _vm->getGraphicsManager();
	if (_background->w > 640) {
		const int srcX = CLIP<int>(_scrollX, 0, _background->w - 640);
		graphics->draw(*_background, Common::Rect(srcX, 0, srcX + 640, _background->h), Common::Point());
	} else {
		graphics->draw(*_background);
	}
	// The original advances shadow fade/animation counters with its scene
	// frame (about 10 Hz), not with the 120 Hz script tick counter.
	const bool shadowFrame = (time / 100) != _shadowFrameTime;
	_shadowFrameTime = time / 100;
	drawShadows(graphics, shadowFrame);
	for (Common::Array<Window*>::const_iterator i = _windows.begin(); i != _windows.end(); ++i) {
		(*i)->drawTo(graphics, _scrollX);
	}

	// Overlays (films, faces, subtitles) stay unaffected by scene brightness.
	if (_activeFilm != nullptr)
		_activeFilm->draw(graphics);

	drawUI();

	// Original 0x42cc3f: while a held item is over a scene target, draw the
	// RAMKA.BM frame centered on the hardware cursor (raw mouse - (24, 20)).
	if (mouse->getCursor() == kCursorItem && mouse->isCursorTarget() &&
			mouse->isModeSwitchEnabled() && _activeFilm == nullptr &&
			mouse->getItemFrameSurface() != nullptr) {
		const Common::Point raw = mouse->getRawPosition();
		graphics->drawTransparent(*mouse->getItemFrameSurface(), Common::Point(raw.x - 24, raw.y - 20));
	}

	return true;
}

} // End of namespace Orlando
