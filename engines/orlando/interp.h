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

#ifndef ORLANDO_INTERP_H
#define ORLANDO_INTERP_H

#include "orlando/macro.h"
#include "orlando/util.h"

namespace Orlando {

class OrlandoEngine;

typedef bool (ScriptInterpreter:: *ScriptHandler)(const MacroCommand &);

/**
 * Interprets and executes scene macros (scripts).
 */
class ScriptInterpreter {
	static const ScriptHandler kCommandHandlers[];
	OrlandoEngine *_vm;
	Macro *_macro;
	uint32 _time;

	/** ANIMA/SETPERSONDATA delays use the original 15 ms logic timer. */
	int logicTicksToMs(int ticks) { return ticks * kLogicTickMs; }
	/** DONOTHING counts script-interpreter calls, i.e. main-loop frames. */
	int frameTicksToMs(int ticks) { return ticks * kMainLoopTickMs; }
	/** Some commands can be passed either a literal or a *VAR reference */
	int getVarOrLiteral(const Common::String &arg) const;
	/** Commands with a - at the end wait for the action to complete, + ignores it */
	bool waitUntilComplete(const MacroCommand &cmd) const;
	/** Shared implementation of TALKRANDOM / TALKRANDOMINDEX. */
	bool executeTalkRandom(const MacroCommand &cmd, bool useIndex);

	bool cmdUnknown(const MacroCommand &cmd);
	/**
	 * CHWINDOW <id> <x1> <y1> <x2> <y2>
	 * Changes the draw window of an element or person.
	 * The draw window acts as a clipping rect, nothing is drawn outside of it.
	 */
	bool cmdChWindow(const MacroCommand &cmd);
	/**
	 * SETPOSITION <person> <x> <y>
	 * Changes a person's position.
	 */
	bool cmdSetPosition(const MacroCommand &cmd);
	/**
	 * INITFIRST <person> <insertion> <flip>
	 * Assigns an insertion to a person but does not play it.
	 */
	bool cmdInitFirst(const MacroCommand &cmd);
	/**
	 * SETPERSONDATA <id> <animSpeed> <scale> <perspectiveY> <walkSpeed>
	 * Sets some parameters for person <id>:
	 * <animSpeed> time between frames in 15 ms logic ticks
	 * <scale> 0.1-1.0 scaling factor (2.0 = no perspective scaling, 3.0 = ?)
	 * <perspectiveY> Y position to use for perspective scaling
	 * <walkSpeed> pixels walked every tick
	 */
	bool cmdSetPersonData(const MacroCommand &cmd);
	/**
	 * ANIMA <id> <dir> <delay> <mode> <rec> <+->
	 * Starts playing animation <id>:
	 * <dir> 0 = play forward, 1 = play backward
	 * <delay> time between frames in 15 ms logic ticks
	 * <mode> 1 = play once, 2 = loop, 3 rec once, 4 rec loop, 5 flx once, 6 flx loop
	 * <rec> record to play (optional)
	 */
	bool cmdAnima(const MacroCommand &cmd);
	/**
	 * STOPANIMA <id>
	 * Pauses animation <id>, preserving its current frame, record position,
	 * mode, direction, delay and remaining timer in a backup slot.
	 */
	bool cmdStopAnima(const MacroCommand &cmd);
	/**
	 * STOPANIMANEG <id>
	 * Requests animation <id> to stop at the next negative record entry.
	 */
	bool cmdStopAnimaNeg(const MacroCommand &cmd);
	/**
	 * SETANIMAFRAME <id> <arg1> <arg2>
	 * Selects a record position (modes 3/4) or physical frame and redraws it.
	 */
	bool cmdSetAnimaFrame(const MacroCommand &cmd);
	/**
	 * SHOWANIMAFRAME <id> <frame>
	 * Draws one physical frame without starting playback.
	 */
	bool cmdShowAnimaFrame(const MacroCommand &cmd);
	/**
	 * WAITWHILEANIMA <id>
	 * Waits while animation <id> is still active.
	 */
	bool cmdWaitWhileAnima(const MacroCommand &cmd);
	/**
	 * WAITTOANIMAFRAME <id> <frame>
	 * Waits until animation <id> reaches the given physical frame.
	 */
	bool cmdWaitToAnimaFrame(const MacroCommand &cmd);
	/** ANIMADELAY <id> <ticks> changes the reload delay in 15 ms ticks. */
	bool cmdAnimaDelay(const MacroCommand &cmd);
	/** CLEARANIMABUFFER <id> clears the decoded FLX frame buffer. */
	bool cmdClearAnimaBuffer(const MacroCommand &cmd);
	/**
	 * ANIMAEFFECT <anim> <record> <frame/pos> <sound> <channel> <unused> <volume>
	 * Registers a sound effect triggered when the animation reaches the given
	 * record position/frame/FLX frame. Volume is 0..64 and is doubled/clamped
	 * by the original sound handler; the sixth argument is ignored.
	 */
	bool cmdAnimaEffect(const MacroCommand &cmd);
	/**
	 * WALKTO <person> <x> <y> <+->
	 * Moves a person on the scene.
	 */
	bool cmdWalkTo(const MacroCommand &cmd);
	/**
	 * RUNINSERTION <person> <insertion> <unused> <flip> <+->
	 * Starts playing an insertion on a person. The float argument is ignored
	 * by the original handler; frame delay uses SETPERSONDATA animSpeed.
	 * <flip>: 0 = normal, 1 = flipped, 2 = person's current facing.
	 */
	bool cmdRunInsertion(const MacroCommand &cmd);
	/**
	 * RUNFILMP <id> <x> <y> <mode>
	 * Plays a stand-alone film centered at (<x>, <y>). <mode> controls
	 * horizontal mirroring (2/3) and reverse playback (1/3).
	 */
	bool cmdRunFilmP(const MacroCommand &cmd);
	/**
	 * HIDE <person>
	 * Makes a person invisible.
	 */
	bool cmdHide(const MacroCommand &cmd);
	/**
	 * TALK <person> <dialog> <color> <+->
	 * Plays a dialog line:
	 * <person> person speaking (LEFT = left face, RIGHT = right face, POS = fixed position)
	 * <dialog> dialog line
	 * <color> scene text color
	 */
	bool cmdTalk(const MacroCommand &cmd);
	/**
	 * TALKRANDOM <person> <dialog-base> <unused/voice> <+|->:
	 * Picks a random option from an R-group dialog (DCN `R <id>`) using the
	 * original FUN_00487180 RNG range formula, stores the index in `RAND`,
	 * and displays it with TALK timing/mouth cursor (factor DAT_00502b74).
	 */
	bool cmdTalkRandom(const MacroCommand &cmd);
	/**
	 * TALKRANDOMINDEX <person> <dialog-base> <index> <unused/voice> <+|->:
	 * Same as TALKRANDOM but selects the explicit 0-based entry index
	 * (original FUN_0041a2c0 case 0x87) and still stores it in `RAND`.
	 */
	bool cmdTalkRandomIndex(const MacroCommand &cmd);
	/**
	 * DIALOG <person> <dialog>
	 * Shows a list of <dialog> options to choose from and <person> speaks the answer.
	 */
	bool cmdDialog(const MacroCommand &cmd);
	/**
	 * ACTIVEMACRO <id>
	 * Enables a script macro.
	 */
	bool cmdActiveMacro(const MacroCommand &cmd);
	/**
	 * ACTIVEMACROAT <macro> <delay>
	 * Activates <macro> after <delay> main-loop iterations.
	 */
	bool cmdActiveMacroAt(const MacroCommand &cmd);
	/**
	 * ACTIVEMACROANIMA <macro> <animation> <record> <frame>
	 * Activates <macro> when <animation> reaches <frame> on <record>.
	 */
	bool cmdActiveMacroAnima(const MacroCommand &cmd);
	/**
	 * IFANSWER <dialog> <option>
	 * Executes block if <dialog> was answered with <option>.
	 */
	bool cmdIfAnswer(const MacroCommand &cmd);
	/**
	 * ENDIF
	 * End of an If block.
	 */
	bool cmdEndIf(const MacroCommand &cmd);
	/**
	 * GOTOSCENE <id>
	 * Changes the active scene.
	 */
	bool cmdGoToScene(const MacroCommand &cmd);
	/**
	 * PUNDERP <person1> <person2>
	 * Draws <person1> under <person2>.
	 */
	bool cmdPUnderP(const MacroCommand &cmd);
	/**
	 * PUNDERE <person> <element>
	 * Draws <person> under <element>.
	 */
	bool cmdPUnderE(const MacroCommand &cmd);
	/**
	 * WALKTODIR <person> <x> <y> <dir> <+->
	 * Moves a person on the scene in a fixed direction.
	 */
	bool cmdWalkToDir(const MacroCommand &cmd);
	/**
	 * SHOWFACE <id> <L|R>
	 * Shows a conversation portrait on the left or right side.
	 */
	bool cmdShowFace(const MacroCommand &cmd);
	/**
	 * HIDEFACE <L|R>
	 * Hides the conversation portrait on the left or right side.
	 */
	bool cmdHideFace(const MacroCommand &cmd);
	/**
	 * HIDEFACEAT <L|R>
	 * Hides the face after the current talk cursor finishes.
	 */
	bool cmdHideFaceAt(const MacroCommand &cmd);
	/**
	 * LET <var> <value>
	 * Assigns <value> to <var>.
	 */
	bool cmdLet(const MacroCommand &cmd);
	/**
	 * IF <var> <value>
	 * Executes block if <var> is equal to <var>.
	 */
	bool cmdIf(const MacroCommand &cmd);
	bool cmdIfMouseXM(const MacroCommand &cmd);
	bool cmdIfMouseXW(const MacroCommand &cmd);
	/**
	 * POVERE <person> <element>
	 * Draws <person> over <element>.
	 */
	bool cmdPOverE(const MacroCommand &cmd);
	/**
	 * EFFECT <id> <channel> <left> <right>
	 * Plays a trackable sound effect.
	 */
	bool cmdEffect(const MacroCommand &cmd);
	/**
	 * EFFECTVOLUME <id> <left> <right>
	 * Changes the volume of a trackable sound effect. A volume of 0 stops it.
	 */
	bool cmdEffectVolume(const MacroCommand &cmd);
	/**
	 * WAITWHILEEFFECT <id>
	 * Waits while the sound effect <id> is still playing.
	 */
	bool cmdWaitWhileEffect(const MacroCommand &cmd);
	/**
	 * HIDEE <element>
	 * Makes an element invisible.
	 */
	bool cmdHideE(const MacroCommand &cmd);
	/**
	 * SHOWE <element>
	 * Makes an element visible.
	 */
	bool cmdShowE(const MacroCommand &cmd);
	/**
	 * SETPOSITIONE <element> <x> <y>
	 * Changes an element's position.
	 */
	bool cmdSetPositionE(const MacroCommand &cmd);
	/**
	 * SETPOSITIONEV <element> <x> <y>
	 * Original parser 0x70 / case 0x6f: literal element position update that
	 * writes descriptor and element coordinate arrays directly.
	 */
	bool cmdSetPositionEV(const MacroCommand &cmd);
	bool cmdSetPosXY(const MacroCommand &cmd);
	/**
	 * SETSHIFTX <x>
	 * Sets the horizontal scene/camera shift (clamped to 0..376 and aligned
	 * down to a multiple of 4, matching original FUN_0041a2c0 case 0x2a).
	 */
	bool cmdSetShiftX(const MacroCommand &cmd);
	/** SCROLLLEFT / SCROLLRIGHT: request camera scrolling (DAT_0055868c = -1/+1). */
	bool cmdScrollLeft(const MacroCommand &cmd);
	bool cmdScrollRight(const MacroCommand &cmd);
	/** SETSCROLLX1 / SETSCROLLX2: camera scroll bounds (DAT_008fbaf8 / DAT_00503686). */
	bool cmdSetScrollX1(const MacroCommand &cmd);
	bool cmdSetScrollX2(const MacroCommand &cmd);
	/** SCROLLMARGINL / SCROLLMARGINR: edge margins for automatic scrolling. */
	bool cmdScrollMarginL(const MacroCommand &cmd);
	bool cmdScrollMarginR(const MacroCommand &cmd);
	/** SETPOSSCROLL <L|R> <x> <y>: scroll callback positions. */
	bool cmdSetPosScroll(const MacroCommand &cmd);
	/**
	 * CHKDISTANCE <person> <0|1>
	 * Enables/disables the automatic distance check that makes Jack step
	 * aside (or stop) when this person gets close.
	 */
	bool cmdChkDistance(const MacroCommand &cmd);
	/** SETSCROLL <0|1>: enables/disables the 4 px camera scroll timer. */
	bool cmdSetScroll(const MacroCommand &cmd);
	/**
	 * SETCHKPRIOR <person> <enabled>
	 * Enables or disables automatic z-order priority checks for a person.
	 */
	bool cmdSetChkPrior(const MacroCommand &cmd);
	/**
	 * BRIGHTNESS <value>
	 * Sets the scene brightness multiplier.
	 */
	bool cmdBrightness(const MacroCommand &cmd);
	/**
	 * BRIGHTNESSE <element> <value>
	 * Scales the PBM element's palette brightness in place.
	 */
	bool cmdBrightnessE(const MacroCommand &cmd);
	/** SAVABLE <0/1>: controls whether the current scene can be saved. */
	bool cmdSaveAble(const MacroCommand &cmd);
	/** SHADOWBY <file> <x> <y> <mode> */
	bool cmdShadowBy(const MacroCommand &cmd);
	/** SETSHADOW <object> <mode> */
	bool cmdSetShadow(const MacroCommand &cmd);
	/** MINSHADOW <object> <unused> <frames> */
	bool cmdMinShadow(const MacroCommand &cmd);
	/** MAXSHADOW <object> <unused> <frames> */
	bool cmdMaxShadow(const MacroCommand &cmd);
	/** PUTSHADOW <x> <y> <scale> */
	bool cmdPutShadow(const MacroCommand &cmd);
	/** SHIFTSHADOWP <person/object> <dx> <dy> */
	bool cmdShiftShadowP(const MacroCommand &cmd);
	/** SHOWSHADOW <object> <x> <y> <scale> */
	bool cmdShowShadow(const MacroCommand &cmd);
	/** SHADOWSTATUS <object> <visible> */
	bool cmdShadowStatus(const MacroCommand &cmd);
	/** HIDESHADOW <object> */
	bool cmdHideShadow(const MacroCommand &cmd);
	/** SETSPECSHADOW <object> <file> */
	bool cmdSetSpecShadow(const MacroCommand &cmd);
	/** SHADOWONE <file> */
	bool cmdShadowOne(const MacroCommand &cmd);
	/** ANIMASHADOW <animation> <owner> <shadow-path> <remove-at-end> */
	bool cmdAnimaShadow(const MacroCommand &cmd);
	/**
	 * SETPERSPY <person> <y>
	 * Changes a person's Y perspective.
	 */
	bool cmdSetPerspY(const MacroCommand &cmd);
	/**
	 * SETDIALOG <dialog> <option> <enabled>
	 * Toggles a dialog option off (0) or on (1).
	 */
	bool cmdSetDialog(const MacroCommand &cmd);
	/**
	 * MOVEP <person> <x> <y>
	 * Moves a person by a relative amount.
	 */
	bool cmdMoveP(const MacroCommand &cmd);
	/**
	 * DEACTIVESELF
	 * Disables the current macro.
	 */
	bool cmdDeactiveSelf(const MacroCommand &cmd);
	/**
	 * EOVERE <element1> <element2>
	 * Draws <element1> over <element2>.
	 */
	bool cmdEOverE(const MacroCommand &cmd);
	/**
	 * WALKEFFECT <person> <frame> <sound> [channel] [enable] [volume]
	 * Plays a footstep sound when a person reaches an animation frame.
	 * JACK only uses frame 0 / non-zero to select one of two sounds.
	 */
	bool cmdWalkEffect(const MacroCommand &cmd);
	/**
	 * MUSIC <id> <fadeOut> <fadeIn>
	 * Plays a music track. With no arguments, stops the current track.
	 */
	bool cmdMusic(const MacroCommand &cmd);
	/**
	 * MOVEE <element> <x> <y>
	 * Moves an element by a relative amount.
	 */
	bool cmdMoveE(const MacroCommand &cmd);
	/**
	 * MOVEEP <element> <x> <y>
	 * Approximated by cmdMoveE; logs a warning before delegating.
	 */
	bool cmdMoveEP(const MacroCommand &cmd);
	/**
	 * INC <var>
	 * Increments <var> by 1.
	 */
	bool cmdInc(const MacroCommand &cmd);
	/**
	 * WAITWHILE <var> <value>
	 * Pauses this macro while <var> is equal to <value>.
	 */
	bool cmdWaitWhile(const MacroCommand &cmd);
	/**
	 * STAY <dir>
	 * Stops Jack in the specified direction (L/R/U/D).
	 */
	bool cmdStay(const MacroCommand &cmd);
	/**
	 * STAYDEF
	 * Stops Jack in place.
	 */
	bool cmdStayDef(const MacroCommand &cmd);
	/**
	 * UNLOCK
	 * Unlocks the macro. Unlocked macros run in the background.
	 */
	bool cmdUnLock(const MacroCommand &cmd);
	/**
	 * OUTMACRO
	 * Out Macros can be interrupted by the player.
	 */
	bool cmdOutMacro(const MacroCommand &cmd);
	/**
	 * NORMALMACRO
	 * Normal Macros cannot be interrupted.
	 */
	bool cmdNormalMacro(const MacroCommand &cmd);
	/**
	 * IFF <var> <op> <value>
	 * Executes block if <var> matches the comparison.
	 * Supported operators: <, >, <=, >=, ==, != (and = / <> aliases).
	 */
	bool cmdIff(const MacroCommand &cmd);
	/**
	 * LOCK
	 * Locks the macro. Locked macros block player control.
	 */
	bool cmdLock(const MacroCommand &cmd);
	/**
	 * GETPERSONX <person> <var>
	 * Sets <var> to the <person>'s X position.
	 */
	bool cmdGetPersonX(const MacroCommand &cmd);
	/**
	 * GETPERSONY <person> <var>
	 * Sets <var> to the <person>'s Y position.
	 */
	bool cmdGetPersonY(const MacroCommand &cmd);
	/**
	 * INCC <var> <value>
	 * Increments <var> by <value>.
	 */
	bool cmdIncc(const MacroCommand &cmd);
	/**
	 * CONTINUEANIMA <id>
	 * Restores the state saved by STOPANIMA and resumes animation <id>.
	 */
	bool cmdContinueAnima(const MacroCommand &cmd);
	/**
	 * SETDIRWALK <person> <dir>
	 * Sets the direction of the walking animation (0 = forward, 1 = backward).
	 */
	bool cmdSetDirWalk(const MacroCommand &cmd);
	/**
	 * POINTROTATE <0|1>
	 * Original FUN_0041a2c0 case 0x6c: stores the byte argument in
	 * DAT_0089cbdf/DAT_00524b30. While already moving, 0 selects OBPL/PROPRO
	 * walking-turn frames and non-zero selects ROTP rotation-in-place frames.
	 */
	bool cmdPointRotate(const MacroCommand &cmd);
	/**
	 * SETAREA <area> <occurrence> <0|1>
	 * Toggles the area's normal visibility/activity flag (DAT_00876ce8).
	 * Original FUN_0041a2c0 case 0x54.
	 */
	bool cmdSetArea(const MacroCommand &cmd);
	/**
	 * SETSPECAREA <area> <occurrence> <0|1>
	 * Toggles the area's special flag (DAT_006b410c); a disabled special area
	 * is ignored by PINAREA and scene target hit-testing in all cursor modes.
	 * Original FUN_0041a2c0 case 0x75.
	 */
	bool cmdSetSpecArea(const MacroCommand &cmd);
	/**
	 * IGNOREAREA <area> <occurrence>
	 * Marks the area ignored for pointer-mode hover/click lookups
	 * (DAT_006dea34). Original FUN_0041a2c0 case 0x9f.
	 */
	bool cmdIgnoreArea(const MacroCommand &cmd);
	/**
	 * PINAREA <person> <area> <occurrence> <var>
	 * Stores 1 in <var> when the person's (truncated) position lies inside the
	 * selected area; mirrors FUN_00412de0/FUN_0041a2c0 case 0x7a.
	 */
	bool cmdPinArea(const MacroCommand &cmd);
	/**
	 * ROTATETO <x> <y>:
	 * Stops Jack, turns him in place toward (x,y), and waits for the ROTP
	 * rotation queue to finish (original FUN_0041a2c0 case 0x76).
	 */
	bool cmdRotateTo(const MacroCommand &cmd);
	/**
	 * LOOKTO <x> <y>
	 * Turns Jack toward (x,y) using the same FUN_00410440/FUN_004108a0 or
	 * FUN_00415090 branch as ROTATETO, but without waiting for the turn
	 * queue and without ROTATETO's shown/INIT gates (original case 0x60,
	 * parser 0x61).
	 */
	bool cmdLookTo(const MacroCommand &cmd);
	/**
	 * SETFRAME <person> <frame> <mode>
	 * Selects the current walk frame. Mode 0 stores it directly; modes 2/4
	 * mirror it with (frame + 6) % 12 depending on the current/previous
	 * facing sign, matching FUN_0041a2c0 case 0x26.
	 */
	bool cmdSetFrame(const MacroCommand &cmd);
	/**
	 * DONOTHING <time>
	 * Pauses this macro for <time> main-loop frames (~10 ms each).
	 */
	bool cmdDoNothing(const MacroCommand &cmd);
	/**
	 * DEACTIVEMACRO <id>
	 * Disables a script macro.
	 */
	bool cmdDeactiveMacro(const MacroCommand &cmd);
	/**
	 * RUNAVX <avx> <background>
	 * Plays a AVX video with a background surface.
	 */
	bool cmdRunAvx(const MacroCommand &cmd);
	/**
	 * REACTIVESELF
	 * Resets the macro back to the start.
	 */
	bool cmdReactiveSelf(const MacroCommand &cmd);
	/** TAKE <item>: holds an item bitmap on the cursor. */
	bool cmdTake(const MacroCommand &cmd);
	/** GIVE <0..3>: plays Jack's give/hide/hold/lower item insertion. */
	bool cmdGive(const MacroCommand &cmd);
	/** PICKUP <0|1>: plays Jack's pickup insertion. */
	bool cmdPickup(const MacroCommand &cmd);
	/** NOHAVE: clears the item held on the cursor. */
	bool cmdNoHave(const MacroCommand &cmd);
	/** HAVETOOL <item>: adds an item to the inventory. */
	bool cmdHaveTool(const MacroCommand &cmd);
	/** NOHAVETOOL <item>: removes an item from the inventory. */
	bool cmdNoHaveTool(const MacroCommand &cmd);
	/** MOUSETOTOOL: puts the held item back into the inventory. */
	bool cmdMouseToTool(const MacroCommand &cmd);
	/** ITEMPRESENT <item> <var>: stores whether the inventory contains item. */
	bool cmdItemPresent(const MacroCommand &cmd);
	/** HAVEGUN / NOHAVEGUN: switches gun mode and bullet-menu assets. */
	bool cmdHaveGun(const MacroCommand &cmd);
	bool cmdNoHaveGun(const MacroCommand &cmd);
	/** EXTRA<number>: UI dispatcher (inventory/gun parts implemented). */
	bool cmdExtra(const MacroCommand &cmd);
public:
	ScriptInterpreter(OrlandoEngine *vm);
	bool runCommand(Macro *macro, const MacroCommand &cmd, uint32 time);
};

} // End of namespace Orlando

#endif
