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
 * This program is distributed in the hope that it will be useful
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
#include "common/debug.h"
#include "common/file.h"
#include "common/util.h"

#include "orlando/interp.h"
#include "orlando/util.h"
#include "orlando/orlando.h"
#include "orlando/area.h"
#include "orlando/scene.h"
#include "orlando/element.h"
#include "orlando/animation.h"
#include "orlando/sound.h"
#include "orlando/avx_video.h"
#include "orlando/person.h"
#include "orlando/dialog.h"
#include "orlando/mouse.h"
#include "orlando/insertion.h"
#include "orlando/window.h"
#include "orlando/jack.h"
#include "orlando/inventory.h"

namespace Orlando {

const ScriptHandler ScriptInterpreter::kCommandHandlers[] = {
	&ScriptInterpreter::cmdUnknown,
	&ScriptInterpreter::cmdChWindow,
	&ScriptInterpreter::cmdSetPosition,
	&ScriptInterpreter::cmdInitFirst,
	&ScriptInterpreter::cmdSetPersonData,
	&ScriptInterpreter::cmdAnima,
	&ScriptInterpreter::cmdStopAnima,
	&ScriptInterpreter::cmdWalkTo,
	&ScriptInterpreter::cmdRunInsertion,
	&ScriptInterpreter::cmdUnknown, // RunFilm: unused
	&ScriptInterpreter::cmdHide,
	&ScriptInterpreter::cmdTalk,
	&ScriptInterpreter::cmdDialog,
	&ScriptInterpreter::cmdActiveMacro,
	&ScriptInterpreter::cmdIfAnswer,
	&ScriptInterpreter::cmdEndIf,
	&ScriptInterpreter::cmdUnknown, // ShowFrame: unused
	&ScriptInterpreter::cmdUnknown, // HideTalk: unused
	&ScriptInterpreter::cmdShadowBy,
	&ScriptInterpreter::cmdSetShadow,
	&ScriptInterpreter::cmdGoToScene,
	&ScriptInterpreter::cmdPUnderP,
	&ScriptInterpreter::cmdPUnderE,
	&ScriptInterpreter::cmdWalkToDir,
	&ScriptInterpreter::cmdShowFace,
	&ScriptInterpreter::cmdHideFace,
	&ScriptInterpreter::cmdLet,
	&ScriptInterpreter::cmdIf,
	&ScriptInterpreter::cmdShowAnimaFrame,
	&ScriptInterpreter::cmdPOverE,
	&ScriptInterpreter::cmdEffect,
	&ScriptInterpreter::cmdEffectVolume,
	&ScriptInterpreter::cmdTalkRandom, // TalkRandom
	&ScriptInterpreter::cmdTake, // Take
	&ScriptInterpreter::cmdRunFilmP,
	&ScriptInterpreter::cmdExtra, // Extra
	&ScriptInterpreter::cmdUnknown, // MoveAR: unused
	&ScriptInterpreter::cmdSetFrame,
	&ScriptInterpreter::cmdNoHave, // NoHave
	&ScriptInterpreter::cmdHideE,
	&ScriptInterpreter::cmdShowE,
	&ScriptInterpreter::cmdSetShiftX,
	&ScriptInterpreter::cmdSetPositionE,
	&ScriptInterpreter::cmdSetPositionEV, // SetPositionEV
	&ScriptInterpreter::cmdIfMouseXM, // IfMouseXM
	&ScriptInterpreter::cmdIfMouseXW, // IfMouseXW
	&ScriptInterpreter::cmdScrollLeft, // ScrollLeft
	&ScriptInterpreter::cmdScrollRight, // ScrollRight
	&ScriptInterpreter::cmdSetScrollX1, // SetScrollX1
	&ScriptInterpreter::cmdSetScrollX2, // SetScrollX2
	&ScriptInterpreter::cmdSetPosXY,
	&ScriptInterpreter::cmdSetChkPrior,
	&ScriptInterpreter::cmdBrightness,
	&ScriptInterpreter::cmdSetPerspY,
	&ScriptInterpreter::cmdMoveP,
	&ScriptInterpreter::cmdUnknown, // StopAnimaFrame: unused
	&ScriptInterpreter::cmdSetDialog,
	&ScriptInterpreter::cmdStopAnimaNeg,
	&ScriptInterpreter::cmdSetAnimaFrame,
	&ScriptInterpreter::cmdDeactiveSelf,
	&ScriptInterpreter::cmdEOverE,
	&ScriptInterpreter::cmdMusic,
	&ScriptInterpreter::cmdMoveE,
	&ScriptInterpreter::cmdBrightnessE, // BrightnessE
	&ScriptInterpreter::cmdWalkEffect,
	&ScriptInterpreter::cmdHaveGun, // HaveGun
	&ScriptInterpreter::cmdNoHaveGun, // NoHaveGun
	&ScriptInterpreter::cmdActiveMacroAt,
	&ScriptInterpreter::cmdHaveTool, // HaveTool
	&ScriptInterpreter::cmdNoHaveTool, // NoHaveTool
	&ScriptInterpreter::cmdInc,
	&ScriptInterpreter::cmdWaitWhile,
	&ScriptInterpreter::cmdStay,
	&ScriptInterpreter::cmdUnknown, // GameOver: unused
	&ScriptInterpreter::cmdMoveEP, // MoveEP
	&ScriptInterpreter::cmdWaitWhileAnima,
	&ScriptInterpreter::cmdUnknown, // ShowFrameDir: unused
	&ScriptInterpreter::cmdStayDef,
	&ScriptInterpreter::cmdUnLock,
	&ScriptInterpreter::cmdUnknown, // CursorAs: unused
	&ScriptInterpreter::cmdAnimaEffect,
	&ScriptInterpreter::cmdSetArea, // SetArea
	&ScriptInterpreter::cmdSetSpecArea, // SetSpecArea
	&ScriptInterpreter::cmdWaitToAnimaFrame,
	&ScriptInterpreter::cmdScrollMarginL, // ScrollMarginL
	&ScriptInterpreter::cmdScrollMarginR, // ScrollMarginR
	&ScriptInterpreter::cmdOutMacro,
	&ScriptInterpreter::cmdNormalMacro,
	&ScriptInterpreter::cmdIff,
	&ScriptInterpreter::cmdUnknown, // AutoIncRange
	&ScriptInterpreter::cmdLock,
	&ScriptInterpreter::cmdHideFaceAt,
	&ScriptInterpreter::cmdUnknown, // Include: unused
	&ScriptInterpreter::cmdLookTo, // LookTo
	&ScriptInterpreter::cmdGetPersonX,
	&ScriptInterpreter::cmdGetPersonY,
	&ScriptInterpreter::cmdIncc,
	&ScriptInterpreter::cmdContinueAnima,
	&ScriptInterpreter::cmdUnknown, // LockWalk
	&ScriptInterpreter::cmdUnknown, // UnLockWalk
	&ScriptInterpreter::cmdWaitWhileEffect,
	&ScriptInterpreter::cmdUnknown, // SetDarknessAnima
	&ScriptInterpreter::cmdSetDirWalk,
	&ScriptInterpreter::cmdUnknown, // Message: unused
	&ScriptInterpreter::cmdPointRotate, // PointRotate
	&ScriptInterpreter::cmdUnknown, // RunGlobalFilmP
	&ScriptInterpreter::cmdDoNothing,
	&ScriptInterpreter::cmdUnknown, // Slap: unused
	&ScriptInterpreter::cmdUnknown, // Shoot: unused
	&ScriptInterpreter::cmdActiveMacroAnima,
	&ScriptInterpreter::cmdUnknown, // Pause: unused
	&ScriptInterpreter::cmdUnknown, // ExitGame: unused
	&ScriptInterpreter::cmdRotateTo, // RotateTo
	&ScriptInterpreter::cmdUnknown, // MacroDestructor
	&ScriptInterpreter::cmdUnknown, // BlockMacro
	&ScriptInterpreter::cmdUnknown, // UnBlockMacro
	&ScriptInterpreter::cmdPinArea, // PinArea
	&ScriptInterpreter::cmdAnimaDelay,
	&ScriptInterpreter::cmdUnknown, // Random
	&ScriptInterpreter::cmdDeactiveMacro,
	&ScriptInterpreter::cmdUnknown, // Mixing: unused
	&ScriptInterpreter::cmdUnknown, // RefreshScreen
	&ScriptInterpreter::cmdClearAnimaBuffer,
	&ScriptInterpreter::cmdRunAvx,
	&ScriptInterpreter::cmdUnknown, // JackTempo
	&ScriptInterpreter::cmdUnknown, // ClearMenuBar
	&ScriptInterpreter::cmdUnknown, // UnLockCanal: unused
	&ScriptInterpreter::cmdUnknown, // PointInSecArea
	&ScriptInterpreter::cmdTalkRandomIndex, // TalkRandomIndex
	&ScriptInterpreter::cmdMouseToTool, // MouseToTool
	&ScriptInterpreter::cmdUnknown, // RelativeMulP
	&ScriptInterpreter::cmdMinShadow,
	&ScriptInterpreter::cmdMaxShadow,
	&ScriptInterpreter::cmdPutShadow,
	&ScriptInterpreter::cmdAnimaShadow,
	&ScriptInterpreter::cmdShiftShadowP,
	&ScriptInterpreter::cmdPickup, // Pickup
	&ScriptInterpreter::cmdUnknown, // MusicVolume
	&ScriptInterpreter::cmdGive, // Give
	&ScriptInterpreter::cmdUnknown, // SlapF
	&ScriptInterpreter::cmdUnknown, // ShootF
	&ScriptInterpreter::cmdReactiveSelf,
	&ScriptInterpreter::cmdSetPosScroll, // SetPosScroll
	&ScriptInterpreter::cmdChkDistance, // ChkDistance
	&ScriptInterpreter::cmdUnknown, // PointInWalkArea
	&ScriptInterpreter::cmdSetScroll, // SetScroll
	&ScriptInterpreter::cmdSetSpecShadow,
	&ScriptInterpreter::cmdShowShadow,
	&ScriptInterpreter::cmdShadowStatus,
	&ScriptInterpreter::cmdHideShadow,
	&ScriptInterpreter::cmdShadowOne, // ShadowOne
	&ScriptInterpreter::cmdItemPresent, // ItemPresent
	&ScriptInterpreter::cmdIgnoreArea, // IgnoreArea
	&ScriptInterpreter::cmdSaveAble, // SaveAble
	&ScriptInterpreter::cmdUnknown, // ExitToDos: unused
	&ScriptInterpreter::cmdUnknown, // AnyKey: unused
};

ScriptInterpreter::ScriptInterpreter(OrlandoEngine *vm) : _vm(vm), _macro(nullptr), _time(0) {
}

bool ScriptInterpreter::runCommand(Macro *macro, const MacroCommand &cmd, uint32 time) {
	_macro = macro;
	_time = time;
	ScriptHandler handler = kCommandHandlers[cmd.type];
	bool done = (this->*handler)(cmd);
	if (done)
		debug("ScriptInterpreter: Executing [%s] %s", macro->getId().c_str(), cmd.line.c_str());
	return done;
}

int ScriptInterpreter::getVarOrLiteral(const Common::String &arg) const {
	if (arg.firstChar() == '*') {
		Common::String var = arg;
		var.deleteChar(0);
		return _vm->getVariable(var);
	} else {
		return toInt(arg);
	}
}

bool ScriptInterpreter::waitUntilComplete(const MacroCommand &cmd) const {
	return (cmd.args.back() == "-");
}

bool ScriptInterpreter::cmdUnknown(const MacroCommand &cmd) {
	warning("ScriptInterpreter: Unknown command %s", cmd.args[0].c_str());
	return true;
}

bool ScriptInterpreter::cmdChWindow(const MacroCommand &cmd) {
	Common::String id = cmd.args[1];
	int x1 = toInt(cmd.args[2]);
	int y1 = toInt(cmd.args[3]);
	int x2 = toInt(cmd.args[4]);
	int y2 = toInt(cmd.args[5]);
	Common::Rect window(x1, y1, x2, y2);

	Person *person = _vm->getScene()->getPerson(id);
	if (person != nullptr) {
		person->getWindow()->setClip(window);
	} else {
		Element *element = _vm->getScene()->getElement(id);
		if (element != nullptr) {
			element->getWindow()->setClip(window);
		} else {
			warning("ScriptInterpreter: Window %s not found", id.c_str());
		}
	}
	return true;
}

bool ScriptInterpreter::cmdSetPosition(const MacroCommand &cmd) {
	Common::String person = cmd.args[1];
	int x = getVarOrLiteral(cmd.args[2]);
	int y = getVarOrLiteral(cmd.args[3]);

	_vm->getScene()->getPerson(person)->setPosition(Vector2(x, y));
	return true;
}

bool ScriptInterpreter::cmdInitFirst(const MacroCommand &cmd) {
	Common::String person = cmd.args[1];
	Common::String insertion = cmd.args[2];
	bool flip = toInt(cmd.args[3]);

	Insertion *ins = _vm->getScene()->getInsertion(insertion);
	Person *p = _vm->getScene()->getPerson(person);
	if (person == "JACK")
		_vm->getScene()->cancelJackPath();
	p->setInsertion(ins);
	ins->init(false, flip, _time, p);
	_vm->getScene()->zSort(p);
	return true;
}

bool ScriptInterpreter::cmdSetPersonData(const MacroCommand &cmd) {
	Common::String id = cmd.args[1];
	int delayTicks = toInt(cmd.args[2]);

	// The original WalkSpeed option only affects Jack's animation delay.
	if (id == "JACK")
		delayTicks = MAX(1, delayTicks - _vm->getWalkSpeed());

	int delay = logicTicksToMs(delayTicks);
	float scale = toFloat(cmd.args[3]);
	int perspY = toInt(cmd.args[4]);
	int walkSpeed = toInt(cmd.args[5]);

	_vm->getScene()->getPerson(id)->setData(delay, scale, perspY, walkSpeed);

	return true;
}

bool ScriptInterpreter::cmdAnima(const MacroCommand &cmd) {
	if (cmd.args.size() < 6)
		return true;
	Common::String anim = cmd.args[1];
	bool reverse = (cmd.args[2] == "1");
	int delay = logicTicksToMs(toInt(cmd.args[3]));
	PlayMode mode = (PlayMode)toInt(cmd.args[4]);
	// The parser only reads the record/FLX entry argument for modes 3..6.
	int rec = 0;
	if (mode >= kPlayRecOnce && mode <= kPlayFlxLoop && cmd.args.size() > 5)
		rec = toInt(cmd.args[5]);
	bool wait = waitUntilComplete(cmd);

	Element *element = _vm->getScene()->getElement(anim);
	Animation *anima = element != nullptr ? element->getAnimation() : nullptr;
	if (anima == nullptr) {
		warning("ScriptInterpreter: Animation %s not found", anim.c_str());
		return true;
	}
	if (!_macro->isWaiting()) {
		anima->play(reverse, delay, mode, rec, _time);
		_macro->setWaiting(wait);
		return !wait;
	} else {
		if (anima->isPlaying()) {
			return false;
		} else {
			_macro->setWaiting(false);
			return true;
		}
	}
}

bool ScriptInterpreter::cmdStopAnima(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	Common::String anim = cmd.args[1];

	Element *element = _vm->getScene()->getElement(anim);
	if (element != nullptr && element->getAnimation() != nullptr)
		element->getAnimation()->stop(_time);
	return true;
}

bool ScriptInterpreter::cmdStopAnimaNeg(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	Element *element = _vm->getScene()->getElement(cmd.args[1]);
	if (element != nullptr && element->getAnimation() != nullptr)
		element->getAnimation()->stopAtNegative();
	return true;
}

bool ScriptInterpreter::cmdSetAnimaFrame(const MacroCommand &cmd) {
	if (cmd.args.size() < 4)
		return true;
	Element *element = _vm->getScene()->getElement(cmd.args[1]);
	if (element != nullptr && element->getAnimation() != nullptr)
		element->getAnimation()->setFrame(toInt(cmd.args[2]), toInt(cmd.args[3]), element);
	return true;
}

bool ScriptInterpreter::cmdShowAnimaFrame(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	Element *element = _vm->getScene()->getElement(cmd.args[1]);
	if (element != nullptr && element->getAnimation() != nullptr)
		element->getAnimation()->showFrame(toInt(cmd.args[2]), element);
	return true;
}

bool ScriptInterpreter::cmdWaitWhileAnima(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	Element *element = _vm->getScene()->getElement(cmd.args[1]);
	Animation *anima = element != nullptr ? element->getAnimation() : nullptr;
	return anima == nullptr || !anima->isPlaying();
}

bool ScriptInterpreter::cmdWaitToAnimaFrame(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	Element *element = _vm->getScene()->getElement(cmd.args[1]);
	Animation *anima = element != nullptr ? element->getAnimation() : nullptr;
	return anima == nullptr || anima->getCurrentPhysicalFrame() == toInt(cmd.args[2]);
}

bool ScriptInterpreter::cmdAnimaDelay(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	Element *element = _vm->getScene()->getElement(cmd.args[1]);
	if (element != nullptr && element->getAnimation() != nullptr)
		element->getAnimation()->setDelay(logicTicksToMs(toInt(cmd.args[2])));
	return true;
}

bool ScriptInterpreter::cmdClearAnimaBuffer(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	Element *element = _vm->getScene()->getElement(cmd.args[1]);
	if (element != nullptr && element->getAnimation() != nullptr)
		element->getAnimation()->clearBuffer();
	return true;
}

bool ScriptInterpreter::cmdAnimaEffect(const MacroCommand &cmd) {
	if (cmd.args.size() < 8)
		return true;

	Element *element = _vm->getScene()->getElement(cmd.args[1]);
	Animation *anima = element != nullptr ? element->getAnimation() : nullptr;
	if (anima == nullptr)
		return true;

	// ANIMAEFFECT <anim> <record> <frame/pos> <sound> <channel> <unused> <volume>
	// Original parser resolves cmd[0x2d] from the sound name; handler stores
	// cmd[0x29] (frame/pos), cmd[0x2a] (channel), cmd[0x2d] (sound),
	// cmd[0x2e] (record) and cmd[0x2f] (volume). cmd[0x2b] is ignored.
	const int record = toInt(cmd.args[2]);
	const int frame = toInt(cmd.args[3]);
	const Common::String &sound = cmd.args[4];
	const int channel = toInt(cmd.args[5]);
	const int volume = toInt(cmd.args[7]);
	anima->addEffect(record, frame, sound, channel, volume);
	return true;
}

bool ScriptInterpreter::cmdWalkTo(const MacroCommand &cmd) {
	Common::String id = cmd.args[1];
	int x = getVarOrLiteral(cmd.args[2]);
	int y = getVarOrLiteral(cmd.args[3]);
	bool wait = waitUntilComplete(cmd);

	Person *person = _vm->getScene()->getPerson(id);
	if (!_macro->isWaiting()) {
		if (id == "JACK") {
			// Original interpreter case 6 uses FUN_00458730 pathfinding around
			// walk regions and element obstacle quads (405920(0) mode).
			_vm->getScene()->startJackWalk(Common::Point(x, y), _time, false);
		} else {
			person->walkTo(Common::Point(x, y), _time);
		}
		_macro->setWaiting(wait);
		return !wait;
	} else {
		if (person->isWalking() || (id == "JACK" && _vm->getScene()->isJackPathActive())) {
			return false;
		} else {
			_macro->setWaiting(false);
			return true;
		}
	}
}

bool ScriptInterpreter::cmdRunInsertion(const MacroCommand &cmd) {
	Common::String person = cmd.args[1];
	Common::String insertion = cmd.args[2];
	// The original parser stores the float argument at cmd+0x60, but the
	// RUNINSERTION handler never reads it. Frame timing comes from the
	// person's SETPERSONDATA animSpeed instead.
	int flipMode = cmd.args.size() > 4 ? toInt(cmd.args[4]) : 0;
	bool wait = waitUntilComplete(cmd);

	Insertion *ins = _vm->getScene()->getInsertion(insertion);
	Person *p = _vm->getScene()->getPerson(person);
	if (!_macro->isWaiting()) {
		if (person == "JACK")
			_vm->getScene()->cancelJackPath();
		bool flip = false;
		if (flipMode == 1) {
			flip = true;
		} else if (flipMode == 2) {
			flip = p->isFlipped();
		}
		p->setInsertion(ins);
		ins->init(true, flip, _time, p);
		_vm->getScene()->zSort(p);
		_macro->setWaiting(wait);
		return !wait;
	} else {
		if (ins->isPlaying()) {
			return false;
		} else {
			_macro->setWaiting(false);
			return true;
		}
	}
	return true;
}

bool ScriptInterpreter::cmdRunFilmP(const MacroCommand &cmd) {
	if (cmd.args.size() < 5)
		return true;

	Common::String id = cmd.args[1];
	int x = toInt(cmd.args[2]);
	int y = toInt(cmd.args[3]);
	int mode = toInt(cmd.args[4]);

	if (!_macro->isWaiting()) {
		if (!_vm->getScene()->playFilm(id, Common::Point(x, y), mode))
			return true;
		// The original runs the film synchronously.
		_macro->setWaiting(true);
		return false;
	}

	if (_vm->getScene()->isFilmActive())
		return false;

	_macro->setWaiting(false);
	return true;
}

bool ScriptInterpreter::cmdHide(const MacroCommand &cmd) {
	Common::String person = cmd.args[1];

	_vm->getScene()->getPerson(person)->getWindow()->setVisible(false);
	return true;
}

bool ScriptInterpreter::cmdTalk(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;

	Common::String person = cmd.args[1];
	int id = toInt(cmd.args[2]);
	// The third TALK argument selects the speaker/position, not a color;
	// showTalkPhrase uses the scene's last [kolor_liter] pair.
	bool wait = waitUntilComplete(cmd);

	Dialog *dialog = _vm->getScene()->getDialog(id);
	if (dialog == nullptr) {
		warning("ScriptInterpreter: Dialog %d not found", id);
		return true;
	}

	if (!_macro->isWaiting()) {
		_vm->getScene()->cancelTalk();
		dialog->talk(_vm);
		if (dialog->getOptionCount() > 0) {
			const DialogOption &option = dialog->getOption(0);
			const int width = option.width > 0 ? option.width : 300;
			_vm->getScene()->showTalkPhrase(option.text, width, person, dialog->getSpeechDuration(), 0.014f);
			_vm->getScene()->setTalkDialog(dialog);
		}
		_macro->setWaiting(wait);
		return !wait;
	} else {
		// Skip dialog
		if (_vm->getMouse()->getLeftButton() == kButtonReleased) {
			_vm->getScene()->cancelTalk();
		}
		if (_vm->getScene()->isTalkActive()) {
			return false;
		} else {
			dialog->skip(_vm);
			_vm->getScene()->clearTalkText();
			_macro->setWaiting(false);
			return true;
		}
	}
}

bool ScriptInterpreter::cmdTalkRandom(const MacroCommand &cmd) {
	return executeTalkRandom(cmd, false);
}

bool ScriptInterpreter::cmdTalkRandomIndex(const MacroCommand &cmd) {
	return executeTalkRandom(cmd, true);
}

bool ScriptInterpreter::executeTalkRandom(const MacroCommand &cmd, bool useIndex) {
	if (cmd.args.size() < (useIndex ? 4 : 3))
		return true;

	const Common::String person = cmd.args[1];
	const int base = toInt(cmd.args[2]);
	const bool wait = waitUntilComplete(cmd);

	Dialog *dialog = _vm->getScene()->getDialog(base);
	if (dialog == nullptr) {
		warning("ScriptInterpreter: Dialog %d not found", base);
		return true;
	}

	if (!_macro->isWaiting()) {
		const int count = dialog->getOptionCount();
		if (count <= 0) {
			warning("ScriptInterpreter: TALKRANDOM dialog %d has no entries", base);
			_macro->setWaiting(false);
			return true;
		}

		int index = 0;
		if (useIndex) {
			// Original FUN_0041a2c0 case 0x87 reads the explicit index
			// from cmd[0x2c] (second numeric argument).
			index = toInt(cmd.args[3]);
			if (index < 0 || index >= count) {
				warning("ScriptInterpreter: TALKRANDOMINDEX dialog %d index %d out of range (count %d)",
					base, index, count);
				_macro->setWaiting(false);
				return true;
			}
		} else {
			// Original FUN_0041a2c0 case 0x20:
			//   local_8 = 0x7fff / count;
			//   local_6 = FUN_00487180() / local_8;
			if (count > 1) {
				const uint32 divisor = 0x7fffU / (uint32)count;
				const uint32 value = _vm->getRandom15();
				if (divisor != 0)
					index = (int)(value / divisor);
				if (index >= count)
					index = count - 1;
			}
		}
		// Both cases store the chosen entry index in the RAND variable.
		_vm->getVariable("RAND") = index;

		_vm->getScene()->cancelTalk();
		dialog->talkOption(_vm, index);
		const DialogOption &option = dialog->getOption(index);
		const int width = option.width > 0 ? option.width : 300;
		// TALKRANDOM / TALKRANDOMINDEX use DAT_00502b74 (0.013).
		_vm->getScene()->showTalkPhrase(option.text, width, person,
			dialog->getSpeechDuration(), 0.013f);
		_vm->getScene()->setTalkDialog(dialog);
		_macro->setWaiting(wait);
		return !wait;
	}

	if (_vm->getMouse()->getLeftButton() == kButtonReleased)
		_vm->getScene()->cancelTalk();

	if (_vm->getScene()->isTalkActive())
		return false;

	dialog->skip(_vm);
	_vm->getScene()->clearTalkText();
	_macro->setWaiting(false);
	return true;
}

bool ScriptInterpreter::cmdDialog(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;

	int id = toInt(cmd.args[2]);
	Common::String speaker = cmd.args[1];
	Dialog *dialog = _vm->getScene()->getDialog(id);
	if (dialog == nullptr) {
		warning("ScriptInterpreter: Dialog %d not found", id);
		return true;
	}

	if (!_macro->isWaiting()) {
		_vm->getScene()->showDialog(dialog, speaker);
		_macro->setWaiting(true);
		return false;
	}

	if (_vm->getScene()->isDialogActive())
		return false;

	if (!dialog->hasAnswer())
		return false;

	if (_vm->getScene()->isTalkActive()) {
		if (_vm->getMouse()->getLeftButton() == kButtonReleased)
			_vm->getScene()->cancelTalk();
		return false;
	}

	_macro->setWaiting(false);
	return true;
}

bool ScriptInterpreter::cmdActiveMacro(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	Common::String id = cmd.args[1];

	_vm->getScene()->activateMacro(id);
	return true;
}

bool ScriptInterpreter::cmdActiveMacroAt(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;

	_vm->getScene()->scheduleMacroAt(cmd.args[1], toInt(cmd.args[2]));
	return true;
}

bool ScriptInterpreter::cmdActiveMacroAnima(const MacroCommand &cmd) {
	if (cmd.args.size() < 5)
		return true;

	// Original parser stores the first numeric argument (record/FLX entry)
	// in cmd[0x2b] and the second numeric argument (frame) in cmd[0x29].
	_vm->getScene()->addAnimationMacroTrigger(cmd.args[1], cmd.args[2],
			toInt(cmd.args[3]), toInt(cmd.args[4]));
	return true;
}

bool ScriptInterpreter::cmdIfAnswer(const MacroCommand &cmd) {
	int dialog = toInt(cmd.args[1]);
	int value = toInt(cmd.args[2]);

	bool condition = (_vm->getScene()->getDialog(dialog)->getAnswer() == value);
	if (condition) {
		return true;
	} else {
		_macro->skipIf();
		return false;
	}
}

bool ScriptInterpreter::cmdEndIf(const MacroCommand &cmd) {
	return true;
}

bool ScriptInterpreter::cmdGoToScene(const MacroCommand &cmd) {
	Common::String scene = cmd.args[1];
	// Remove extension if any
	if (scene.hasSuffix(".CFG")) {
		scene.erase(scene.size() - 4);
	}

	_vm->gotoScene(new Scene(_vm, scene));
	return true;
}

bool ScriptInterpreter::cmdShowFace(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;

	const Common::String &side = cmd.args[2];
	const bool starred = side.size() > 1 && side.lastChar() == '*';
	_vm->getScene()->showFace(cmd.args[1], side.firstChar(), !starred);
	return true;
}

bool ScriptInterpreter::cmdHideFace(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;

	_vm->getScene()->hideFace(cmd.args[1].firstChar());
	return true;
}

bool ScriptInterpreter::cmdHideFaceAt(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;

	_vm->getScene()->hideFaceAt(cmd.args[1].firstChar());
	return true;
}

bool ScriptInterpreter::cmdPUnderP(const MacroCommand &cmd) {
	Common::String id1 = cmd.args[1];
	Common::String id2 = cmd.args[2];
	Person *person1 = _vm->getScene()->getPerson(id1);
	Person *person2 = _vm->getScene()->getPerson(id2);

	_vm->getScene()->moveWindowUnder(person1->getWindow(), person2->getWindow());
	return true;
}

bool ScriptInterpreter::cmdPUnderE(const MacroCommand &cmd) {
	Common::String id1 = cmd.args[1];
	Common::String id2 = cmd.args[2];
	Person *person = _vm->getScene()->getPerson(id1);
	Element *element = _vm->getScene()->getElement(id2);

	_vm->getScene()->moveWindowUnder(person->getWindow(), element->getWindow());
	return true;
}

bool ScriptInterpreter::cmdWalkToDir(const MacroCommand &cmd) {
	Common::String id = cmd.args[1];
	int x = getVarOrLiteral(cmd.args[2]);
	int y = getVarOrLiteral(cmd.args[3]);
	int dir = toInt(cmd.args[4]);
	bool wait = waitUntilComplete(cmd);

	Person *person = _vm->getScene()->getPerson(id);
	if (!_macro->isWaiting()) {
		if (id == "JACK")
			_vm->getScene()->cancelJackPath();
		person->walkTo(Common::Point(x, y), _time, dir);
		_macro->setWaiting(wait);
		return !wait;
	} else {
		if (person->isWalking()) {
			return false;
		} else {
			_macro->setWaiting(false);
			return true;
		}
	}
}

bool ScriptInterpreter::cmdLet(const MacroCommand &cmd) {
	Common::String var = cmd.args[1];
	int value = getVarOrLiteral(cmd.args[2]);

	_vm->getVariable(var) = value;
	return true;
}

bool ScriptInterpreter::cmdIf(const MacroCommand &cmd) {
	Common::String var = cmd.args[1];
	int value = toInt(cmd.args[2]);

	bool condition = (_vm->getVariable(var) == value);
	if (condition) {
		return true;
	} else {
		_macro->skipIf();
		return false;
	}
}

bool ScriptInterpreter::cmdIfMouseXM(const MacroCommand &cmd) {
	// Original FUN_0041a2c0 case 0x2c: skip the block when limit < MOUSEX.
	// The world-space mouse X is stored in MOUSEX each main-loop frame.
	const int limit = (cmd.args.size() > 1) ? toInt(cmd.args[1]) : 0;
	const int mouseX = _vm->getVariable("MOUSEX");
	if (mouseX <= limit)
		return true;
	_macro->skipIf();
	return false;
}

bool ScriptInterpreter::cmdIfMouseXW(const MacroCommand &cmd) {
	// Original FUN_0041a2c0 case 0x2d: skip the block when MOUSEX < limit.
	const int limit = (cmd.args.size() > 1) ? toInt(cmd.args[1]) : 0;
	const int mouseX = _vm->getVariable("MOUSEX");
	if (mouseX >= limit)
		return true;
	_macro->skipIf();
	return false;
}

bool ScriptInterpreter::cmdPOverE(const MacroCommand &cmd) {
	Common::String id1 = cmd.args[1];
	Common::String id2 = cmd.args[2];
	Person *person = _vm->getScene()->getPerson(id1);
	Element *element = _vm->getScene()->getElement(id2);

	_vm->getScene()->moveWindowOver(person->getWindow(), element->getWindow());
	return true;
}

bool ScriptInterpreter::cmdEffect(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;

	Common::String effect = cmd.args[1];
	// The original parser keeps the last numeric argument as the volume and
	// ignores the preceding balance-like value.
	const int channel = cmd.args.size() > 2 ? toInt(cmd.args[2]) : 0;
	const int volume = cmd.args.size() > 4 ? toInt(cmd.args[4]) :
		(cmd.args.size() > 3 ? toInt(cmd.args[3]) : 64);

	_vm->getScene()->playSoundEffect(effect, channel, volume);
	return true;
}

bool ScriptInterpreter::cmdEffectVolume(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;

	Common::String effect = cmd.args[1];
	// The original command uses the last numeric argument as the volume.
	int volume = cmd.args.size() > 2 ? toInt(cmd.args[cmd.args.size() - 1]) : 0;

	if (volume <= 0)
		_vm->getScene()->stopEffect(effect);
	else
		_vm->getScene()->setEffectVolume(effect, volume);

	return true;
}

bool ScriptInterpreter::cmdWaitWhileEffect(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;

	Common::String effect = cmd.args[1];
	return !_vm->getScene()->isEffectPlaying(effect);
}

bool ScriptInterpreter::cmdHideE(const MacroCommand &cmd) {
	Common::String element = cmd.args[1];

	_vm->getScene()->getElement(element)->getWindow()->setVisible(false);
	return true;
}

bool ScriptInterpreter::cmdShowE(const MacroCommand &cmd) {
	Common::String element = cmd.args[1];

	_vm->getScene()->getElement(element)->getWindow()->setVisible(true);
	return true;
}

bool ScriptInterpreter::cmdSetPositionE(const MacroCommand &cmd) {
	Common::String element = cmd.args[1];
	int x = toInt(cmd.args[2]);
	int y = toInt(cmd.args[3]);

	_vm->getScene()->getElement(element)->setPosition(Common::Point(x, y));
	return true;
}

bool ScriptInterpreter::cmdSetPositionEV(const MacroCommand &cmd) {
	if (cmd.args.size() < 4)
		return true;
	// Original parser 0x70 (SETPOSITIONEV) accepts literal x/y only (no
	// variable flags like SETPOSITIONE) and resolves the element name to its
	// name-table index (FUN_004131d0). Interpreter case 0x6f (0x41d...):
	// maps that index through FUN_00413310/FUN_00477b70, writes the image
	// descriptor x/y fields (DAT_00b2ffe2/00b2ffe4) and the per-element
	// DAT_007c6468/DAT_007cc530 arrays directly, without FUN_00477bf0's
	// placement/dirty-rect path. In the port descriptor and element position
	// are unified in Element::_pos, so update it and redraw the window.
	Scene *scene = _vm->getScene();
	Element *element = scene != nullptr ? scene->getElement(cmd.args[1]) : nullptr;
	if (element == nullptr) {
		warning("ScriptInterpreter: SETPOSITIONEV: Element %s not found", cmd.args[1].c_str());
		return true;
	}
	element->setPosition(Common::Point(toInt(cmd.args[2]), toInt(cmd.args[3])));
	return true;
}

bool ScriptInterpreter::cmdSetPosXY(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	_vm->getScene()->setTalkPosXY(toInt(cmd.args[1]), toInt(cmd.args[2]));
	return true;
}

bool ScriptInterpreter::cmdSetShiftX(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getScene()->setShiftX(toInt(cmd.args[1]));
	return true;
}

bool ScriptInterpreter::cmdScrollLeft(const MacroCommand &cmd) {
	_vm->getScene()->scrollLeft();
	return true;
}

bool ScriptInterpreter::cmdScrollRight(const MacroCommand &cmd) {
	_vm->getScene()->scrollRight();
	return true;
}

bool ScriptInterpreter::cmdSetScrollX1(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getScene()->setScrollX1(getVarOrLiteral(cmd.args[1]));
	return true;
}

bool ScriptInterpreter::cmdSetScrollX2(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getScene()->setScrollX2(getVarOrLiteral(cmd.args[1]));
	return true;
}

bool ScriptInterpreter::cmdScrollMarginL(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getScene()->setScrollMarginL(getVarOrLiteral(cmd.args[1]));
	return true;
}

bool ScriptInterpreter::cmdScrollMarginR(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getScene()->setScrollMarginR(getVarOrLiteral(cmd.args[1]));
	return true;
}

bool ScriptInterpreter::cmdSetPosScroll(const MacroCommand &cmd) {
	if (cmd.args.size() < 4)
		return true;
	Common::String dir = cmd.args[1];
	dir.toUppercase();
	bool right = false;
	if (dir == "L")
		right = false;
	else if (dir == "R")
		right = true;
	else
		right = getVarOrLiteral(cmd.args[1]) != 0;
	_vm->getScene()->setPosScroll(right, getVarOrLiteral(cmd.args[2]), getVarOrLiteral(cmd.args[3]));
	return true;
}

bool ScriptInterpreter::cmdChkDistance(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	Person *person = _vm->getScene()->getPerson(cmd.args[1]);
	if (person == nullptr) {
		warning("ScriptInterpreter: Person %s not found", cmd.args[1].c_str());
		return true;
	}
	// Original case 0x96 stores the byte flag in DAT_006c6aa4[personIndex].
	person->setCheckDistance(toInt(cmd.args[2]) != 0);
	return true;
}

bool ScriptInterpreter::cmdSetScroll(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getScene()->setScrollEnabled(getVarOrLiteral(cmd.args[1]));
	return true;
}

bool ScriptInterpreter::cmdSetChkPrior(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	Person *person = _vm->getScene()->getPerson(cmd.args[1]);
	if (person == nullptr) {
		warning("ScriptInterpreter: Person %s not found", cmd.args[1].c_str());
		return true;
	}
	// Original stores the value as a byte flag; JACK uses its dedicated
	// global DAT_00857f13 and regular persons DAT_007d40dc[personIndex].
	person->setCheckPriority((int8)toInt(cmd.args[2]) != 0);
	return true;
}

bool ScriptInterpreter::cmdBrightnessE(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	Element *element = _vm->getScene()->getElement(cmd.args[1]);
	if (element == nullptr) {
		warning("ScriptInterpreter: Element %s not found", cmd.args[1].c_str());
		return true;
	}
	// Original BRIGHTNESSE case 0x40 (0x41e7af..0x41e979) reads the float
	// directly without clipping and scales the element's palette in place.
	element->applyBrightness(toFloat(cmd.args[2]));
	return true;
}

bool ScriptInterpreter::cmdBrightness(const MacroCommand &cmd) {
	float brightness = CLIP<float>(toFloat(cmd.args[1]), 0.0f, 1.0f);
	debug("ScriptInterpreter: BRIGHTNESS %f", brightness);

	if (_vm->getScene() != nullptr)
		_vm->getScene()->setBrightness(brightness);

	return true;
}

bool ScriptInterpreter::cmdShadowBy(const MacroCommand &cmd) {
	if (cmd.args.size() < 5)
		return true;
	_vm->getScene()->shadowBy(cmd.args[1], toInt(cmd.args[2]), toInt(cmd.args[3]), toInt(cmd.args[4]));
	return true;
}

bool ScriptInterpreter::cmdSetShadow(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	_vm->getScene()->setShadow(cmd.args[1], toInt(cmd.args[2]));
	return true;
}

bool ScriptInterpreter::cmdMinShadow(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	const int frames = toInt(cmd.args.size() > 3 ? cmd.args[3] : cmd.args[2]);
	_vm->getScene()->minShadow(cmd.args[1], frames);
	return true;
}

bool ScriptInterpreter::cmdMaxShadow(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	const int frames = toInt(cmd.args.size() > 3 ? cmd.args[3] : cmd.args[2]);
	_vm->getScene()->maxShadow(cmd.args[1], frames);
	return true;
}

bool ScriptInterpreter::cmdPutShadow(const MacroCommand &cmd) {
	if (cmd.args.size() < 4)
		return true;
	_vm->getScene()->putShadow(toInt(cmd.args[1]), toInt(cmd.args[2]), toFloat(cmd.args[3]));
	return true;
}

bool ScriptInterpreter::cmdShiftShadowP(const MacroCommand &cmd) {
	if (cmd.args.size() < 4)
		return true;
	_vm->getScene()->shiftShadow(cmd.args[1], toInt(cmd.args[2]), toInt(cmd.args[3]));
	return true;
}

bool ScriptInterpreter::cmdShowShadow(const MacroCommand &cmd) {
	if (cmd.args.size() < 5)
		return true;
	_vm->getScene()->showShadow(cmd.args[1], toInt(cmd.args[2]), toInt(cmd.args[3]), toFloat(cmd.args[4]));
	return true;
}

bool ScriptInterpreter::cmdShadowStatus(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	_vm->getScene()->shadowStatus(cmd.args[1], toInt(cmd.args[2]) != 0);
	return true;
}

bool ScriptInterpreter::cmdHideShadow(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getScene()->hideShadow(cmd.args[1]);
	return true;
}

bool ScriptInterpreter::cmdSetSpecShadow(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	_vm->getScene()->setSpecShadow(cmd.args[1], cmd.args[2]);
	return true;
}

bool ScriptInterpreter::cmdShadowOne(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getScene()->shadowOne(cmd.args[1]);
	return true;
}

bool ScriptInterpreter::cmdAnimaShadow(const MacroCommand &cmd) {
	if (cmd.args.size() < 5)
		return true;
	const bool removeAtEnd = toInt(cmd.args[4]) != 0;
	_vm->getScene()->animaShadow(cmd.args[1], cmd.args[2], cmd.args[3], removeAtEnd);
	return true;
}

bool ScriptInterpreter::cmdSetPerspY(const MacroCommand &cmd) {
	Common::String person = cmd.args[1];
	int y = toInt(cmd.args[2]);

	_vm->getScene()->getPerson(person)->setPerspectiveYMin(y);
	return true;
}

bool ScriptInterpreter::cmdSetDialog(const MacroCommand &cmd) {
	int dialog = toInt(cmd.args[1]);
	int option = toInt(cmd.args[2]);
	bool enabled = toInt(cmd.args[3]) != 0;

	_vm->getScene()->getDialog(dialog)->setOption(option, enabled);
	return true;
}

bool ScriptInterpreter::cmdMoveP(const MacroCommand &cmd) {
	Common::String person = cmd.args[1];
	int x = toInt(cmd.args[2]);
	int y = toInt(cmd.args[3]);

	Person *p = _vm->getScene()->getPerson(person);
	p->setPosition(p->getPosition() + Vector2(x, y));
	return true;
}

bool ScriptInterpreter::cmdDeactiveSelf(const MacroCommand &cmd) {
	_macro->setActive(false);
	return true;
}

bool ScriptInterpreter::cmdEOverE(const MacroCommand &cmd) {
	Common::String id1 = cmd.args[1];
	Common::String id2 = cmd.args[2];
	Element *element1 = _vm->getScene()->getElement(id1);
	Element *element2 = _vm->getScene()->getElement(id2);

	_vm->getScene()->moveWindowOver(element1->getWindow(), element2->getWindow());
	return true;
}

bool ScriptInterpreter::cmdMoveE(const MacroCommand &cmd) {
	Common::String element = cmd.args[1];
	int x = toInt(cmd.args[2]);
	int y = toInt(cmd.args[3]);

	Element *e = _vm->getScene()->getElement(element);
	e->setPosition(e->getPosition() + Common::Point(x, y));
	return true;
}

bool ScriptInterpreter::cmdMoveEP(const MacroCommand &cmd) {
	warning("ScriptInterpreter: MOVEEP is using the MOVEE fallback");
	return cmdMoveE(cmd);
}

bool ScriptInterpreter::cmdWalkEffect(const MacroCommand &cmd) {
	if (cmd.args.size() < 4) {
		warning("ScriptInterpreter: WALKEFFECT requires at least a person, frame and sound");
		return true;
	}

	Common::String personId = cmd.args[1];
	int frame = toInt(cmd.args[2]);
	Common::String sound = cmd.args[3];
	int left = 64;
	int right = 64;

	if (personId != "JACK") {
		if (cmd.args.size() < 7) {
			warning("ScriptInterpreter: WALKEFFECT for %s requires channel, enable and volume", personId.c_str());
			return true;
		}

		// The original uses the last argument as volume and the preceding
		// one as an enable flag. The channel argument is stored by the
		// original but not used by its walk-effect playback.
		const int enabled = toInt(cmd.args[5]);
		const int volume = toInt(cmd.args[6]);
		left = right = (enabled > 0) ? volume : 0;
	}

	Person *person = _vm->getScene()->getPerson(personId);
	if (person != nullptr)
		person->addWalkEffect(frame, sound, left, right);
	else
		warning("ScriptInterpreter: Person %s not found", personId.c_str());

	return true;
}

bool ScriptInterpreter::cmdMusic(const MacroCommand &cmd) {
	if (cmd.args.size() < 2) {
		_vm->getSoundManager()->stopMusic();
		return true;
	}

	Common::String music = cmd.args[1];
	const int fadeOut = cmd.args.size() > 2 ? toInt(cmd.args[2]) : 0;
	const int fadeIn = cmd.args.size() > 3 ? toInt(cmd.args[3]) : 0;

	_vm->getSoundManager()->playMusic(music, fadeOut, fadeIn);
	return true;
}

bool ScriptInterpreter::cmdInc(const MacroCommand &cmd) {
	Common::String var = cmd.args[1];

	_vm->getVariable(var)++;
	return true;
}

bool ScriptInterpreter::cmdWaitWhile(const MacroCommand &cmd) {
	Common::String var = cmd.args[1];
	int value = toInt(cmd.args[2]);

	if (_vm->getVariable(var) == value)
		return false;
	else
		return true;
}

bool ScriptInterpreter::cmdStay(const MacroCommand &cmd) {
	const char *kDirStrings[] = { "D", "LD", "L", "LU", "U", "RU", "R", "RD" };
	Common::String dir = cmd.args[1];
	if (dir.lastChar() == '*') {
		// TODO: What does this do
		dir.deleteLastChar();
	}

	int newDir = kDirectionNone;
	for (int i = 0; i < ARRAYSIZE(kDirStrings); i++) {
		if (dir == kDirStrings[i]) {
			newDir = i;
			break;
		}
	}
	_vm->getScene()->cancelJackPath();
	_vm->getJack()->stay(newDir);
	return true;
}

bool ScriptInterpreter::cmdStayDef(const MacroCommand &cmd) {
	_vm->getScene()->cancelJackPath();
	_vm->getJack()->stay();
	return true;
}

bool ScriptInterpreter::cmdUnLock(const MacroCommand &cmd) {
	_macro->setLocked(false);
	return true;
}

bool ScriptInterpreter::cmdOutMacro(const MacroCommand &cmd) {
	_macro->setOut(true);
	return true;
}

bool ScriptInterpreter::cmdNormalMacro(const MacroCommand &cmd) {
	_macro->setOut(false);
	return true;
}

bool ScriptInterpreter::cmdIff(const MacroCommand &cmd) {
	Common::String var = cmd.args[1];
	Common::String op = cmd.args[2];
	int value = toInt(cmd.args[3]);
	int varValue = _vm->getVariable(var);

	bool condition = false;
	if (op == "<")
		condition = (varValue < value);
	else if (op == ">")
		condition = (varValue > value);
	else if (op == "<=")
		condition = (varValue <= value);
	else if (op == ">=")
		condition = (varValue >= value);
	else if (op == "==" || op == "=")
		condition = (varValue == value);
	else if (op == "!=" || op == "<>")
		condition = (varValue != value);
	else
		warning("ScriptInterpreter: IFF: Unknown operator '%s'", op.c_str());

	if (condition) {
		return true;
	} else {
		_macro->skipIf();
		return false;
	}
}

bool ScriptInterpreter::cmdLock(const MacroCommand &cmd) {
	_macro->setLocked(true);
	return true;
}

bool ScriptInterpreter::cmdGetPersonX(const MacroCommand &cmd) {
	Common::String person = cmd.args[1];
	Common::String var = cmd.args[2];

	_vm->getVariable(var) = _vm->getScene()->getPerson(person)->getPosition().x;
	return true;
}

bool ScriptInterpreter::cmdGetPersonY(const MacroCommand &cmd) {
	Common::String person = cmd.args[1];
	Common::String var = cmd.args[2];

	_vm->getVariable(var) = _vm->getScene()->getPerson(person)->getPosition().y;
	return true;
}

bool ScriptInterpreter::cmdIncc(const MacroCommand &cmd) {
	Common::String var = cmd.args[1];
	int value = toInt(cmd.args[2]);

	_vm->getVariable(var) += value;
	return true;
}

bool ScriptInterpreter::cmdContinueAnima(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	Common::String anim = cmd.args[1];

	Element *element = _vm->getScene()->getElement(anim);
	if (element != nullptr && element->getAnimation() != nullptr)
		element->getAnimation()->continuePlay(_time);
	return true;
}

bool ScriptInterpreter::cmdSetDirWalk(const MacroCommand &cmd) {
	Common::String person = cmd.args[1];
	bool invert = toInt(cmd.args[2]);

	_vm->getScene()->getPerson(person)->setDirWalk(invert);
	return true;
}

bool ScriptInterpreter::cmdLookTo(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;

	Jack *jack = _vm->getJack();
	if (jack == nullptr)
		return true;

	const int x = getVarOrLiteral(cmd.args[1]);
	const int y = getVarOrLiteral(cmd.args[2]);
	_vm->getScene()->cancelJackPath();
	jack->lookTo(Common::Point(x, y), _time);
	return true;
}

bool ScriptInterpreter::cmdRotateTo(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;

	Jack *jack = _vm->getJack();
	if (jack == nullptr)
		return true;

	const int x = getVarOrLiteral(cmd.args[1]);
	const int y = getVarOrLiteral(cmd.args[2]);

	if (!_macro->isWaiting()) {
		_vm->getScene()->cancelJackPath();
		if (jack->rotateTo(Common::Point(x, y), _time)) {
			_macro->setWaiting(true);
			return false;
		}
		return true;
	}

	if (jack->isTurning())
		return false;

	_macro->setWaiting(false);
	return true;
}

bool ScriptInterpreter::cmdPointRotate(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;

	const int value = getVarOrLiteral(cmd.args[1]);
	if (_vm->getScene() != nullptr)
		_vm->getScene()->setPointRotate(value);
	return true;
}

bool ScriptInterpreter::cmdSetFrame(const MacroCommand &cmd) {
	if (cmd.args.size() < 4)
		return true;

	Person *person = _vm->getScene()->getPerson(cmd.args[1]);
	if (person != nullptr) {
		int frame = getVarOrLiteral(cmd.args[2]);
		int mode = getVarOrLiteral(cmd.args[3]);
		person->setFrame(frame, mode);
		// SETFRAME sets the original person's forced-update flag; the next
		// b660 processing pass draws the walk frame and runs the priority check.
		person->redraw();
		_vm->getScene()->zSort(person);
	}
	return true;
}

bool ScriptInterpreter::cmdDoNothing(const MacroCommand &cmd) {
	uint32 delay = frameTicksToMs(toInt(cmd.args[1]));

	if (!_macro->isWaiting()) {
		_macro->setTime(_time + delay);
		_macro->setWaiting(true);
		return false;
	} else {
		if (_time < _macro->getTime()) {
			return false;
		} else {
			_macro->setWaiting(false);
			return true;
		}
	}
}

bool ScriptInterpreter::cmdDeactiveMacro(const MacroCommand &cmd) {
	Common::String id = cmd.args[1];

	_vm->getScene()->getMacro(id)->setActive(false);
	return true;
}

bool ScriptInterpreter::cmdRunAvx(const MacroCommand &cmd) {
	Common::String avx = cmd.args[1];
	// Remove extension if any
	if (avx.hasSuffix(".AVX")) {
		avx.erase(avx.size() - 4);
	}
	avx += "16";

	_vm->gotoScene(new AvxVideo(_vm, avx));
	return true;
}

bool ScriptInterpreter::cmdReactiveSelf(const MacroCommand &cmd) {
	_macro->reset();
	return true;
}

namespace {

void playJackInsertion(OrlandoEngine *vm, const Common::String &name, bool flip = false) {
	Scene *scene = vm->getScene();
	Jack *jack = vm->getJack();
	if (scene == nullptr || jack == nullptr)
		return;

	Insertion *ins = scene->getInsertion(name);
	if (ins == nullptr) {
		warning("ScriptInterpreter: Global insertion '%s' not found", name.c_str());
		return;
	}
	jack->setInsertion(ins);
	ins->init(true, flip, vm->getTotalPlayTime(), jack);
	scene->zSort(jack);
}

Common::String giveInsertionName(OrlandoEngine *vm, int mode) {
	const bool uniform = vm->getVariable("JACKISWOJ") != 0;
	int dir = 0;
	int sign = 1;
	if (Jack *jack = vm->getJack())
		jack->getOriginalFacing(dir, sign);

	const char *action = "OPUSZCZA_WYC";
	if (mode == 0)
		action = "DAJE_DO_WYC";
	else if (mode == 1)
		action = "CHOWA_WYC";
	else if (mode == 2)
		action = "STAY_DO_WYC";

	const char *direction = "D";
	switch (dir) {
	case 1: direction = "L"; break;
	case 2: direction = "U"; break;
	case 3: direction = "LD"; break;
	case 4: direction = "RU"; break;
	default: break;
	}
	return Common::String::format("%s_%s_%s", action, uniform ? "DM" : "DP", direction);
}

Common::String pickupInsertionName(OrlandoEngine *vm, int phase) {
	const bool uniform = vm->getVariable("JACKISWOJ") != 0;
	int dir = 0;
	int sign = 1;
	if (Jack *jack = vm->getJack())
		jack->getOriginalFacing(dir, sign);

	const int phaseIndex = (phase == 0) ? 0 : 1;
	if (dir == 3) {
		if (uniform)
			return Common::String::format("PM_LD%d", phaseIndex);
		return Common::String::format("SC34P%d", phaseIndex);
	}

	const char *direction = "D";
	switch (dir) {
	case 1: direction = "L"; break;
	case 2: direction = "U"; break;
	case 4: direction = "RU"; break;
	default: break;
	}
	return Common::String::format("%s_%s%d", uniform ? "PM" : "PP", direction, phaseIndex);
}

} // End of anonymous namespace

bool ScriptInterpreter::cmdTake(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getInventory()->takeItem(cmd.args[1], _vm->getScene());
	return true;
}

bool ScriptInterpreter::cmdGive(const MacroCommand &cmd) {
	int mode = (cmd.args.size() > 1) ? toInt(cmd.args[1]) : 3;
	// Original treats any value other than 0/1/2 as OPUSZCZA.
	if (mode < 0 || mode > 3)
		mode = 3;
	int dir = 0, sign = 1;
	if (Jack *jack = _vm->getJack())
		jack->getOriginalFacing(dir, sign);
	// Original FUN_00403110 receives DAT_00503780 (the facing sign) and
	// mirrors the global insertion when Jack faces the opposite way (R/RD/LU).
	playJackInsertion(_vm, giveInsertionName(_vm, mode), sign < 0);
	return true;
}

bool ScriptInterpreter::cmdPickup(const MacroCommand &cmd) {
	int phase = (cmd.args.size() > 1) ? toInt(cmd.args[1]) : 0;
	int dir = 0, sign = 1;
	if (Jack *jack = _vm->getJack())
		jack->getOriginalFacing(dir, sign);
	playJackInsertion(_vm, pickupInsertionName(_vm, phase), sign < 0);
	return true;
}

bool ScriptInterpreter::cmdNoHave(const MacroCommand &cmd) {
	_vm->getInventory()->clearHeld(true);
	return true;
}

bool ScriptInterpreter::cmdHaveTool(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getInventory()->addItemFromScene(cmd.args[1], _vm->getScene());
	return true;
}

bool ScriptInterpreter::cmdNoHaveTool(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	_vm->getInventory()->removeItem(cmd.args[1], true);
	return true;
}

bool ScriptInterpreter::cmdMouseToTool(const MacroCommand &cmd) {
	if (_vm->getInventory()->isHolding())
		_vm->getInventory()->stowHeldItem();
	return true;
}

bool ScriptInterpreter::cmdItemPresent(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	_vm->getVariable(cmd.args[2]) = _vm->getInventory()->hasItem(cmd.args[1]) ? 1 : 0;
	return true;
}

bool ScriptInterpreter::cmdSetArea(const MacroCommand &cmd) {
	if (cmd.args.size() < 4)
		return true;
	Scene *scene = _vm->getScene();
	Area *area = scene ? scene->getArea(cmd.args[1], toInt(cmd.args[2])) : nullptr;
	if (area == nullptr) {
		warning("ScriptInterpreter: SETAREA area %s (%s) not found", cmd.args[1].c_str(), cmd.args[2].c_str());
		return true;
	}
	// Original parser resolves <name> <occurrence> to a flat area index, then
	// case 0x54 stores the byte value in DAT_00876ce8[area].
	area->setActive(toInt(cmd.args[3]) != 0);
	return true;
}

bool ScriptInterpreter::cmdSetSpecArea(const MacroCommand &cmd) {
	if (cmd.args.size() < 4)
		return true;
	Scene *scene = _vm->getScene();
	Area *area = scene ? scene->getArea(cmd.args[1], toInt(cmd.args[2])) : nullptr;
	if (area == nullptr) {
		warning("ScriptInterpreter: SETSPECAREA area %s (%s) not found", cmd.args[1].c_str(), cmd.args[2].c_str());
		return true;
	}
	// Original case 0x75 stores the byte value in DAT_006b410c[area].
	area->setSpecActive(toInt(cmd.args[3]) != 0);
	return true;
}

bool ScriptInterpreter::cmdIgnoreArea(const MacroCommand &cmd) {
	if (cmd.args.size() < 3)
		return true;
	Scene *scene = _vm->getScene();
	Area *area = scene ? scene->getArea(cmd.args[1], toInt(cmd.args[2])) : nullptr;
	if (area == nullptr) {
		warning("ScriptInterpreter: IGNOREAREA area %s (%s) not found", cmd.args[1].c_str(), cmd.args[2].c_str());
		return true;
	}
	// Original case 0x9f sets DAT_006dea34[area] = 1.
	area->setIgnored(true);
	return true;
}

bool ScriptInterpreter::cmdPinArea(const MacroCommand &cmd) {
	if (cmd.args.size() < 5)
		return true;
	Scene *scene = _vm->getScene();
	Person *person = scene ? scene->getPerson(cmd.args[1]) : nullptr;
	Area *area = scene ? scene->getArea(cmd.args[2], toInt(cmd.args[3])) : nullptr;
	if (person == nullptr || area == nullptr) {
		if (scene && person != nullptr)
			warning("ScriptInterpreter: PINAREA area %s (%s) not found", cmd.args[2].c_str(), cmd.args[3].c_str());
		_vm->getVariable(cmd.args[4]) = 0;
		return true;
	}
	// Original case 0x7a converts the person's float coordinates to int with
	// truncation (FUN_0048628c) and passes them to FUN_00412de0(area, x, y).
	const Vector2 pos = person->getPosition();
	const Common::Point point((int)pos.x, (int)pos.y);
	_vm->getVariable(cmd.args[4]) = scene->isPointInArea(area, point) ? 1 : 0;
	return true;
}

bool ScriptInterpreter::cmdSaveAble(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;
	// Original FUN_0041a2c0 case 0xa0 (0x421b8f): stores the low byte of the
	// first argument in DAT_0087686e. Scripts only use 0/1.
	if (Scene *scene = _vm->getScene())
		scene->setSaveable((byte)toInt(cmd.args[1]) != 0);
	return true;
}

bool ScriptInterpreter::cmdHaveGun(const MacroCommand &cmd) {
	_vm->getVariable("GUN") = 1;
	if (Mouse *mouse = _vm->getMouse())
		mouse->resetBulletMenu(true);
	return true;
}

bool ScriptInterpreter::cmdNoHaveGun(const MacroCommand &cmd) {
	_vm->getVariable("GUN") = 0;
	if (Mouse *mouse = _vm->getMouse()) {
		mouse->resetBulletMenu(false);
		if (mouse->getCursor() == kCursorGun)
			mouse->setCursor(kCursorPointer);
	}
	return true;
}

bool ScriptInterpreter::cmdExtra(const MacroCommand &cmd) {
	if (cmd.args.size() < 2)
		return true;

	const int type = toInt(cmd.args[1]);
	switch (type) {
	case 1:
		// Original EXTRA 1 loads POCISK2 and sets GUN=1.
		cmdHaveGun(cmd);
		break;
	case 4:
		// Original FUN_004145a0 is an empty stub.
		break;
	case 10:
		// Original EXTRA 10 closes/clears a menu state; no ported UI yet.
		break;
	case 11:
		// Rebuilds the inventory belt and compacts the second slot bank.
		if (_vm->getInventory() != nullptr)
			_vm->getInventory()->compact();
		break;
	default:
		warning("ScriptInterpreter: EXTRA %d is not implemented yet", type);
		break;
	}
	return true;
}

} // End of namespace Orlando
