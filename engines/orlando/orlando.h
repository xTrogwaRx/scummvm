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

#ifndef ORLANDO_ORLANDO_H
#define ORLANDO_ORLANDO_H

#include "engines/engine.h"
#include "common/hash-str.h"
#include "common/language.h"
#include "orlando/debugger.h"

struct ADGameDescription;

namespace Orlando {

/** Game actions exposed in ScummVM's Keymaps settings tab. */
enum class OrlandoAction : uint32 {
	Inventory = 1,
	InventoryUp,
	InventoryDown,
	InventoryPageUp,
	InventoryPageDown,
	InventoryHome,
	InventoryEnd,
	Save,
	Load,
	PauseMenu,
	QuickSave,
	QuickLoad,
	Quit,
	Map,
	LeaveLocation,
	Skip
};

class GraphicsManager;
class ResourceManager;
class SoundManager;
class ScriptInterpreter;
class Mouse;
class Scene;
class Jack;
class Inventory;

/**
 * Engine for the Jack Orlando adventure game.
 */
class OrlandoEngine : public Engine {
	GraphicsManager *_graphics;
	ResourceManager *_resources;
	SoundManager *_sound;
	ScriptInterpreter *_interp;
	Mouse *_mouse;
	Inventory *_inventory;

	Scene *_scene, *_newScene;
	Common::HashMap<Common::String, int> _vars;
	Jack *_jack;
	uint32 _blinkFrameCounter;
	uint32 _randState;
	uint32 _actionPressed;
	uint32 _actionHeld;

	void debugScenes();
	void handleActionStart(OrlandoAction action);
	void handleActionEnd(OrlandoAction action);
	static uint32 actionBit(OrlandoAction action) { return 1U << (uint32)action; }
public:
	OrlandoEngine(OSystem *syst, const ADGameDescription *gameDesc);
	~OrlandoEngine();

	Common::Error run() override;
	bool newGame();
	void gotoScene(Scene *scene);

	// ScummVM save/load integration. The on-disk format mirrors the fields
	// stored by the original FUN_00408560/FUN_00409090: scene id, variables,
	// inventory (with item bitmaps), music and mode. Loading re-enters the
	// scene from scratch so PRE/INIT rebuild object state from variables.
	Common::Error saveGameStream(Common::WriteStream *stream, bool isAutosave = false) override;
	Common::Error loadGameStream(Common::SeekableReadStream *stream) override;
	bool canSaveGameStateCurrently(Common::U32String *msg = nullptr) override;
	bool canLoadGameStateCurrently(Common::U32String *msg = nullptr) override;
	int getAutosaveSlot() const override { return -1; }

	GraphicsManager *getGraphicsManager() { return _graphics; }
	ResourceManager *getResourceManager() { return _resources; }
	SoundManager *getSoundManager() { return _sound; }
	ScriptInterpreter *getScriptInterpreter() { return _interp; }
	Mouse *getMouse() { return _mouse; }
	Inventory *getInventory() { return _inventory; }
	Common::String getHeldItemName() const;
	Scene *getScene() { return _scene; }
	int &getVariable(const Common::String &id) { return _vars[id]; }
	int getVariableValue(const Common::String &id) const { return _vars.getValOrDefault(id, 0); }
	Jack *getJack() { return _jack; }
	uint32 getBlinkFrameCounter() const { return _blinkFrameCounter; }
	void advanceBlinkFrameCounter() { _blinkFrameCounter++; }
	/** Original FUN_00487180 MSVC rand() helper (0..32767). */
	uint32 getRandom15();
	int getWalkSpeed() const;
	/** Returns true once for an action press in the current frame. */
	bool consumeAction(OrlandoAction action);
	/** Returns whether an action is currently held down. */
	bool isActionHeld(OrlandoAction action) const { return (_actionHeld & actionBit(action)) != 0; }

	// Detection related functions
	const ADGameDescription *_gameDescription;
	Common::Language getLanguage() const;
	bool isVersionSP() const;
	bool isVersionHP() const;
	bool isVersionDC() const;
	bool isVersionRU() const;
	bool hasFeature(EngineFeature f) const override;
};

} // End of namespace Orlando

#endif
