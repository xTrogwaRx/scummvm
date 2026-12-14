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
	float _scalePersp;
	float _brightness;
	Common::Array<Common::Point> _lightSources;
	Common::Array<Triangle> _walkRegions;
	TextColor _textColors[3];
	Common::Array<Window*> _windows;

	Common::HashMap<Common::String, Element*> _elements;
	Common::HashMap<int, Dialog*> _dialogs;
	Common::HashMap<Common::String, Face*> _faces;
	Common::HashMap<Common::String, Person*> _persons;
	Common::HashMap<Common::String, Area*> _areas;
	Common::HashMap<Common::String, Insertion*> _insertions;
	Common::HashMap<Common::String, Film*> _films;
	Common::HashMap<Common::String, Macro*> _macros;

	Film *_activeFilm;
	Face *_faceLeft;
	Face *_faceRight;
	Dialog *_activeDialog;
	Dialog *_talkDialog;
	Common::String _dialogSpeaker;
	uint32 _talkEndTime;
	int _dialogPressedOption;
	uint32 _dialogSelectTime;
	Common::String _talkText;
	int _talkColor;
	uint16 _talkFaceFill;
	int _talkWidth;
	Common::Point _talkPos;
	Graphics::TextAlign _talkAlign;
	bool _talkBottom;
	bool _talkVisible;

	static const int kEffectChannelCount = 21;
	struct EffectChannel {
		Audio::SoundHandle handle;
		Common::String sound;
		int volume;

		EffectChannel() : volume(0) {}
	};
	EffectChannel _effectChannels[kEffectChannelCount];
	Common::HashMap<Common::String, int> _effectChannelsBySound;

	void startEffect(const Common::String &sound, int channel, int volume);
	void stopEffectChannel(int channel);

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
	/** Activates a macro if it exists. */
	void activateMacro(const Common::String &id);

public:
	Scene(OrlandoEngine *vm, const Common::String &id);
	virtual ~Scene();

	GraphicsManager *getGraphicsManager() const;
	Common::String getId() const { return _id; }
	Element *getElement(const Common::String &id) { return _elements.getValOrDefault(id, nullptr); }
	Dialog *getDialog(int id) { return _dialogs.getValOrDefault(id, nullptr); }
	Face *getFace(const Common::String &id) { return _faces.getValOrDefault(id, nullptr); }
	void showFace(const Common::String &id, char side);
	void hideFace(char side);
	void showDialog(Dialog *dialog, const Common::String &speaker = Common::String());
	void hideDialog() { _activeDialog = nullptr; }
	bool isDialogActive() const { return _activeDialog != nullptr; }
	bool playFilm(const Common::String &id, const Common::Point &pos, int mode);
	bool isFilmActive() const;
	void showTalkPhrase(const Common::String &text, int width, const Common::String &speaker);
	void setTalkText(const Common::String &text, int color, int width, const Common::Point &pos, Graphics::TextAlign align, bool bottom = false, char faceSide = 0, uint16 faceFill = 0);
	void setTalkDialog(Dialog *dialog) { _talkDialog = dialog; }
	void setTalkTimer(uint32 textLength);
	bool isTalkTimerActive() const;
	uint16 getFaceTextColor(char side) const;
	void clearTalkText() { _talkVisible = false; _talkDialog = nullptr; _talkEndTime = 0; }
	Person *getPerson(const Common::String &id);
	Area *getArea(const Common::String &id) { return _areas.getValOrDefault(id, nullptr); }
	Insertion *getInsertion(const Common::String &id) { return _insertions.getValOrDefault(id, nullptr); }
	Film *getFilm(const Common::String &id) { return _films.getValOrDefault(id, nullptr); }
	Macro *getMacro(const Common::String &id) { return _macros.getValOrDefault(id, nullptr); }
	int getPerspectiveYMin() const { return _perspYMin; }
	int getPerspectiveYMax() const { return _perspYMax; }
	float getPerspectiveScale() const { return _scalePersp; }
	float getBrightness() const { return _brightness; }
	float getEffectiveBrightness() const;
	void setBrightness(float brightness) { _brightness = brightness; }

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
