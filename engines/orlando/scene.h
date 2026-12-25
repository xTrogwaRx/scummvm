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

#ifndef ORLANDO_SCENE_H
#define ORLANDO_SCENE_H

#include "common/str.h"
#include "common/array.h"
#include "common/hash-str.h"
#include "common/list.h"
#include "audio/mixer.h"
#include "orlando/polygon.h"
#include "orlando/graphics.h"

namespace Common {
	class Archive;
	class File;
}
namespace Graphics {
	struct Surface;
}

namespace Orlando {

class OrlandoEngine;
class GraphicsManager;
class Element;
class Dialog;
class Face;
class Person;
class Area;
class Insertion;
class Film;
class Macro;
class Window;

/** One element walk-region quad used as an obstacle for Jack's pathfinding. */
struct PathObstacle {
	Quad quad;
	Common::Point center;
};

/**
 * Represents a game room, screen, etc.
 */
class Scene {
	friend class Debugger;

protected:
	OrlandoEngine *_vm;
	Common::String _id;
	Common::Archive *_pak, *_pakEx;

	Graphics::Surface *_background;
	int _scrollX, _perspYMin, _perspYMax;
	// Original scrolling globals: DAT_008fbb1c / DAT_008fbaf8 /
	// DAT_00503686 / DAT_008ace70 / DAT_006c28ca / DAT_0055868c /
	// DAT_008ace72 and the SETPOSSCROLL points (DAT_008b2578/7a,
	// DAT_006c048c/8e). The 14 ms timer at FUN_00426ba0 moves _scrollX by
	// 4 px per callback while _scrollDir is set and scrolling is enabled.
	int _scrollX1, _scrollX2;
	int _scrollMarginL, _scrollMarginR;
	int _scrollDir;
	bool _scrollEnabled;
	int _posScrollLeftX, _posScrollLeftY;
	int _posScrollRightX, _posScrollRightY;
	int _scrollReturnCursor;
	bool _scrollMoved, _scrollPrevMoved;
	uint32 _scrollLastTime, _scrollAccumulator;
	float _scalePersp;
	float _brightness;
	/** POINTROTATE flag (original DAT_0089cbdf): 0 allows walking turns, non-zero forces in-place ROTP turns. */
	byte _pointRotate;
	/** True while any active macro is locked (original DAT_006c0488). */
	bool _scriptLocked;
	/** SAVABLE flag (original DAT_0087686e), reset on scene start. */
	bool _saveable;
	/** True while Jack is auto-walking to a CHKDISTANCE step-aside point (DAT_006db11d). */
	bool _checkDistanceAutoWalk;
	/** Jack's click/script WalkTo waypoint path (original DAT_0089d318/1a, DAT_00728108). */
	Common::Array<Common::Point> _jackPath;
	uint _jackPathIndex;
	bool _jackPathActive;
	bool _jackPathPointRotateSaved;
	byte _jackPathPrevPointRotate;
	Common::Array<Common::Point> _lightSources;
	Common::Array<Triangle> _walkRegions;
	TextColor _textColors[3];
	Common::Array<Window*> _windows;

	Common::HashMap<Common::String, Element*> _elements;
	Common::HashMap<int, Dialog*> _dialogs;
	Common::HashMap<Common::String, Face*> _faces;
	Common::HashMap<Common::String, Person*> _persons;
	// Original ACE order, including duplicate area names (the occurrence
	// index is part of the script command arguments, DAT_007ccf84).
	Common::Array<Area*> _areas;
	Common::HashMap<Common::String, Insertion*> _insertions;
	Common::HashMap<Common::String, Film*> _films;
	Common::HashMap<Common::String, Macro*> _macros;

	/** Pending ACTIVEMACROANIMA registrations (original DAT_006e00a0). */
	struct AnimationMacroTrigger {
		Common::String macroId;
		Common::String animationId;
		int record;
		int frame;

		AnimationMacroTrigger() : record(0), frame(0) {}
	};
	Common::Array<AnimationMacroTrigger> _animationMacroTriggers;

	Film *_activeFilm;
	Face *_faceLeft;
	Face *_faceRight;
	Dialog *_activeDialog;
	Dialog *_talkDialog;
	Common::String _dialogSpeaker;
	uint32 _talkEndTime;
	uint32 _talkCursorEndTime;
	bool _talkActive;
	char _talkFaceSide;
	bool _leftBlinkActive;
	bool _rightBlinkActive;
	uint8 _leftBlinkStep;
	uint8 _rightBlinkStep;
	bool _leftMirrored;
	int _dialogPressedOption;
	uint32 _dialogSelectTime;
	bool _talkRefusal;
	Audio::SoundHandle _itemRefusalSound;
	int _itemRefusalIndex;
	Common::String _talkText;
	int _talkColor;
	uint16 _talkFaceFill;
	int _talkWidth;
	Common::Point _talkPos;
	Common::Point _fixedTalkPos;
	Graphics::TextAlign _talkAlign;
	bool _talkBottom;
	bool _talkVisible;
	bool _pendingHideFace;
	char _pendingHideFaceSide;

	static const int kEffectChannelCount = 21;
	struct EffectChannel {
		Audio::SoundHandle handle;
		Common::String sound;
		int volume;

		EffectChannel() : volume(0) {}
	};
	EffectChannel _effectChannels[kEffectChannelCount];
	Common::HashMap<Common::String, int> _effectChannelsBySound;

	/**
	 * Per-object sprite shadow state. The original keeps these in parallel
	 * arrays indexed by the drawable object id.
	 */
	struct ShadowState {
		bool enabled;
		bool minActive;
		bool maxActive;
		bool explicitVisible;
		int mode;
		int minFrames;
		int minCounter;
		int maxFrames;
		int maxCounter;
		int shiftX;
		int shiftY;
		Common::Point explicitPos;
		float explicitScale;
		float currentFactor;
		uint32 lastOwnerSequence;
		Graphics::Surface *customSurface;

		ShadowState() : enabled(false), minActive(false), maxActive(false),
			explicitVisible(false), mode(8), minFrames(0), minCounter(0),
			maxFrames(0), maxCounter(0), shiftX(0), shiftY(0),
			explicitScale(1.0f), currentFactor(1.0f), lastOwnerSequence(0), customSurface(nullptr) {}
	};

	/** A shadow created by SHADOWBY/PUTSHADOW at a fixed position. */
	struct StaticShadow {
		Graphics::Surface *surface;
		Common::Point pos;
		float scale;
		float anchorX;
		float anchorY;
		int mode;
		bool topLeft;

		StaticShadow() : surface(nullptr), scale(1.0f), anchorX(0.0f), anchorY(0.0f), mode(8), topLeft(false) {}
	};

	struct ShadowAnimation {
		Common::String elementId;
		Common::String ownerId;
		Common::String pathId;
		int frame;
		bool removeAtEnd;
		bool active;

		ShadowAnimation() : frame(0), removeAtEnd(false), active(false) {}
	};

	Graphics::Surface *_shadowSurface;
	Common::HashMap<Common::String, ShadowState> _shadows;
	Common::Array<StaticShadow> _staticShadows;
	Common::HashMap<Common::String, Common::Array<Common::Point> > _shadowPaths;
	Common::Array<ShadowAnimation> _shadowAnimations;
	uint32 _shadowFrameTime;
	bool _shadowOne;
	Common::String _shadowOneTarget;

	// Periodic scene macro scheduler (original DAT_00524c6c): decremented
	// once per 15 ms logic tick; CO60/CO30/CO10 macros fire on 3000/1000/300.
	int _periodicTimer;
	uint32 _periodicLastTime;
	uint32 _periodicAccumulator;
	bool _activeMacroAtPending;
	int _activeMacroAtCounter;
	int _activeMacroAtDelay;
	Common::String _activeMacroAtMacroId;
	void updatePeriodicMacros(uint32 time);
	void updateActiveMacroAt();

	void startEffect(const Common::String &sound, int channel, int volume);
	void stopEffectChannel(int channel);
	/** Draws all sprite shadows before the scene objects. */
	void drawShadows(GraphicsManager *graphics, bool advance);
	/** Draws one object's animated shadow. */
	void drawObjectShadow(GraphicsManager *graphics, const Common::String &id, ShadowState &state, bool advance);
	/** Returns the shadow state, syncing its owner redraw counter. */
	ShadowState &getShadowState(const Common::String &id);
	/** Number of owner redraws since the last shadow update. */
	int consumeShadowUpdates(const Common::String &id, ShadowState &state, bool fallbackAdvance);
	/** Finds the screen anchor, scale and clip for a shadow owner. */
	bool getShadowTarget(const Common::String &id, Common::Point &pos, float &scale, float &shiftScale, Common::Rect &clip);
	/** Reads SHIFTSHADOWP offsets without touching the shadow fade state. */
	bool getShadowShift(const Common::String &id, int &x, int &y) const;
	/** Original FUN_00405480: point is inside an element's walk-region quad. */
	bool isPointInElementWalkRegion(int x, int y) const;
	/** Original FUN_004039c0: point is inside one of the scene's walk regions. */
	bool isPointInWalkRegion(int x, int y) const;
	/** Original FUN_0042ad50: tagged person is close enough to block click-to-walk. */
	bool isCheckDistanceGuardActive();

	/** Collects valid element walk-region quads (original 55c7b8 obstacles). */
	void collectPathObstacles(Common::Array<PathObstacle> &obstacles) const;
	/** Original FUN_00458730: shortest path through the scene's walk-region triangles. */
	bool findWalkRegionPath(const Common::Point &start, const Common::Point &goal, Common::Array<Common::Point> &path) const;
	/** Original FUN_004056e0: nearest walkable point around a position. */
	Common::Point nearestWalkablePoint(const Common::Point &point) const;
	/** Original FUN_00403ce0: perspective scale factor used by detour points. */
	float pathPerspectiveFactor(int y) const;
	/** Original FUN_00405920: routes a polyline around element obstacle quads. */
	bool adjustPathForObstacles(Common::Array<Common::Point> &path, bool clickWalk) const;
	/** Original FUN_00405520: sampled segment walkability/obstacle check. */
	bool isPathSegmentClear(const Common::Point &a, const Common::Point &b, const Common::Array<PathObstacle> &obstacles) const;
	/** Advances Jack's queued waypoint path when a waypoint is reached. */
	void updateJackPath(uint32 time);
	void finishJackPath();
	/** Returns the mask used by an object's shadow. */
	Graphics::Surface *getShadowSurface(const ShadowState &state) const;

	/** Keeps dialogues on the standard cursor and blocks right-click mode changes. */
	void syncDialogueCursorMode();
	/** Returns true when the inventory hotkey may open the coat screen. */
	bool canOpenInventory() const;
	/** Returns true if an element/area under the cursor has a macro for the current cursor mode. */
	bool hasCursorTarget(const Common::Point &pos);
	Common::String getExitAreaNameAt(const Common::Point &pos) const;
	/** Returns true if any area/person/element under the cursor is a scene target. */
	bool hasAnySceneTarget(const Common::Point &pos) const;
	/** Original FUN_00423f40: generic refusal when using an item on an invalid target. */
	void triggerItemRefusal();
	/** Applies HIDEFACEAT once the active talk cursor has finished. */
	void updatePendingFaceHide();
	/** Draws dialog faces and the current talk text. */
	void drawUI();
	/** Returns enabled dialog option indices in the original display order. */
	Common::Array<int> getDialogOptionOrder() const;
	/** Loads configurations and graphics. */
	bool loadCcg();
	/** Loads global elements, insertions and macros shared by all scenes. */
	bool loadGlobalCcg();
	bool loadGlobalIcs();
	bool loadGlobalMcc();
	/** Loads dialogs. */
	bool loadDcn();
	/** Loads faces. */
	bool loadFcc();
	/** Loads the hard-coded global JACK portraits from RESOURCE.PAK. */
	bool loadGlobalFaces();
	/** Loads persons. */
	bool loadPcs();
	/** Loads areas. */
	bool loadAce();
	/** Loads animations. */
	bool loadAci();
	/** Loads sounds. */
	bool loadSsd();
	/** Loads insertions. */
	bool loadIcs();
	/** Loads films. */
	bool loadFcm();
	/** Loads script macros. */
	bool loadMcc();
	/** Adds a new window to the scene. */
	Window *addWindow();
	/** Removes a window whose object is being discarded. */
	void removeWindow(Window *window);

public:
	/** Activates a macro from the beginning if it exists. */
	void activateMacro(const Common::String &id);
	/** Schedules a macro activation after the given number of main-loop iterations. */
	void scheduleMacroAt(const Common::String &id, int delay);
	/** Registers an ACTIVEMACROANIMA trigger for an animation record/frame. */
	void addAnimationMacroTrigger(const Common::String &macroId, const Common::String &animationId, int record, int frame);
	/** Activates macros registered for the current animation record/frame. */
	void checkAnimationMacroTriggers(const Common::String &animationId, int record, int frame);
	Scene(OrlandoEngine *vm, const Common::String &id);
	virtual ~Scene();

	GraphicsManager *getGraphicsManager() const;
	Common::String getId() const { return _id; }
	Element *getElement(const Common::String &id) { return _elements.getValOrDefault(id, nullptr); }
	Dialog *getDialog(int id) { return _dialogs.getValOrDefault(id, nullptr); }
	Face *getFace(const Common::String &id) { return _faces.getValOrDefault(id, nullptr); }
	void showFace(const Common::String &id, char side, bool mirrored = true);
	void hideFace(char side);
	void hideFaceAt(char side);
	void showDialog(Dialog *dialog, const Common::String &speaker = Common::String());
	void hideDialog();
	bool isDialogActive() const { return _activeDialog != nullptr; }
	bool playFilm(const Common::String &id, const Common::Point &pos, int mode);
	bool isFilmActive() const;
	void showTalkPhrase(const Common::String &text, int width, const Common::String &speaker, float speechDurationSeconds = 0.0f, float cursorFactor = 0.014f);
	void setTalkText(const Common::String &text, int color, int width, const Common::Point &pos, Graphics::TextAlign align, bool bottom, char faceSide, uint16 faceFill, uint32 talkDurationMs, const Common::Array<byte> &mouthPattern);
	void setTalkDialog(Dialog *dialog) { _talkDialog = dialog; }
	void setTalkTimer(uint32 textLength, uint32 cursorDurationMs);
	bool isTalkActive() const { return _talkActive; }
	void cancelTalk();
	void setTalkPosXY(int x, int y) { _fixedTalkPos = Common::Point(x - _scrollX, y); }
	uint16 getFaceTextColor(char side) const;
	void clearTalkText();
	Person *getPerson(const Common::String &id);
	/** Finds an area by name and duplicate-occurrence index (0-based). */
	Area *getArea(const Common::String &id, int occurrence = 0);
	/**
	 * Original FUN_00412de0: tests the point against the area's polygons.
	 * SETAREA can disable an area in pointer mode (DAT_008fbb06 == 0), while
	 * SETSPECAREA disables it in all cursor modes.
	 */
	bool isPointInArea(const Area *area, const Common::Point &pos) const;
	/** Area hover/click visibility including the IGNOREAREA flag. */
	bool isAreaTarget(const Area *area, const Common::Point &pos) const;
	Insertion *getInsertion(const Common::String &id) { return _insertions.getValOrDefault(id, nullptr); }
	Film *getFilm(const Common::String &id) { return _films.getValOrDefault(id, nullptr); }
	Macro *getMacro(const Common::String &id) { return _macros.getValOrDefault(id, nullptr); }
	int getPerspectiveYMin() const { return _perspYMin; }
	int getPerspectiveYMax() const { return _perspYMax; }
	float getPerspectiveScale() const { return _scalePersp; }
	float getBrightness() const { return _brightness; }
	float getPersonBrightness(float posX, float posY, float drawScale, float shadowScale) const;
	void setBrightness(float brightness) { _brightness = brightness; }
	/** SETSHIFTX: sets the scene horizontal camera/world shift. */
	void setShiftX(int shiftX);
	int getShiftX() const { return _scrollX; }
	/** SCROLLLEFT / SCROLLRIGHT: sets the camera scroll direction (-1/+1). */
	void scrollLeft() { _scrollDir = -1; }
	void scrollRight() { _scrollDir = 1; }
	/** SETSCROLLX1 / SETSCROLLX2: camera scroll bounds. */
	void setScrollX1(int x);
	void setScrollX2(int x);
	void setScrollMarginL(int margin) { _scrollMarginL = margin; }
	void setScrollMarginR(int margin) { _scrollMarginR = margin; }
	/** SETSCROLL: enables/disables automatic and scripted scrolling. */
	void setScrollEnabled(int enabled) { _scrollEnabled = enabled != 0; }
	/** SETPOSSCROLL L/R <x> <y>: stores the two scroll callback positions. */
	void setPosScroll(bool right, int x, int y);
	/**
	 * Original FUN_0042a780: automatic CHKDISTANCE check for one person.
	 * Makes Jack step aside when the tagged person is close, or stop Jack
	 * while the person moves away from him.
	 */
	void updateCheckDistance(Person *person, uint32 time);
	/**
	 * Starts Jack walking to a target using original walk-region pathfinding
	 * and obstacle routing (FUN_0042a300 for click-like requests or the
	 * script WALKTO JACK path for clickWalk == false).
	 * @return True if a path was built; false when Jack fell back to a direct walk.
	 */
	bool startJackWalk(const Common::Point &target, uint32 time, bool clickWalk);
	/** Cancels the queued Jack waypoint path without moving him. */
	void cancelJackPath();
	bool isJackPathActive() const { return _jackPathActive; }
	/** Original scroll-cursor handling (0x42fae3..0x42fd0e). */
	void updateScrollCursor(uint32 time);
	void scrollCallbackLeft(uint32 time);
	void scrollCallbackRight(uint32 time);
	bool isPointRotate() const { return _pointRotate != 0; }
	void setPointRotate(int value) { _pointRotate = (byte)value; }
	/** SAVABLE command (original interpreter case 0xa0). */
	void setSaveable(bool saveable) { _saveable = saveable; }
	/** Applies the original b660 scene/LAST restrictions plus SAVABLE. */
	bool isSaveableForNewSave() const;

	/** Sprite-shadow commands (SETSHADOW and friends). */
	void setShadow(const Common::String &id, int mode);
	void minShadow(const Common::String &id, int frames);
	void maxShadow(const Common::String &id, int frames);
	void shiftShadow(const Common::String &id, int x, int y);
	void showShadow(const Common::String &id, int x, int y, float scale);
	void hideShadow(const Common::String &id);
	void shadowStatus(const Common::String &id, bool visible);
	void putShadow(int x, int y, float scale);
	void shadowBy(const Common::String &filename, int x, int y, int mode);
	void setSpecShadow(const Common::String &id, const Common::String &filename);
	void shadowOne(const Common::String &filename);
	void animaShadow(const Common::String &elementId, const Common::String &ownerId,
		const Common::String &pathId, bool removeAtEnd);

	Common::File *loadFile(const Common::String &filename, bool optional = false);
	/** Plays a sound effect with separate left/right volumes (0-64). */
	void playEffect(const Common::String &sound, int left, int right);
	/**
	 * Plays a trackable sound effect on an original effect channel.
	 * Channel 0 plays on channels 1 and 2.
	 */
	void playSoundEffect(const Common::String &sound, int channel, int volume);
	/** Changes the volume of an effect started with playSoundEffect(). */
	void setEffectVolume(const Common::String &sound, int volume);
	/** Stops an effect started with playSoundEffect(). */
	void stopEffect(const Common::String &sound);
	/** Checks whether an effect started with playSoundEffect() is still playing. */
	bool isEffectPlaying(const Common::String &sound);
	Graphics::Surface *loadSurface(const Common::String &filename, int bpp);
	/** Places w1 after (over) w2. */
	void moveWindowOver(Window *w1, Window *w2);
	/** Places w1 before (under) w2. */
	void moveWindowUnder(Window *w1, Window *w2);
	/** Updates the sorting order of a person. */
	void zSort(Person *person);
	/**
	 * Initializes the scene and its contents.
	 * @return False if a resource is missing.
	 */
	virtual bool initialize();
	/**
	 * Executes scene logic every frame.
	 * @return False if an error occurs.
	 */
	virtual bool run();
};

} // End of namespace Orlando

#endif
