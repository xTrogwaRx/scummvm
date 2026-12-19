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

#ifndef ORLANDO_JACK_H
#define ORLANDO_JACK_H

#include "orlando/person.h"

namespace Orlando {

class OrlandoEngine;
class Scene;

/**
 * The player character Jack Orlando.
 */
class Jack : public Person {
	struct TurnEntry {
		int group;
		int flip;
	};

	OrlandoEngine *_vm;
	PFrame _framesStay[kDirections];

	// ROTP01..17 (or ROTW01..17 for army Jack). These are the in-place
	// turn frames, selected by POINTROTATE or while standing still.
	Common::Array<PFrame> _framesRot;

	// Turn groups 0..7: OBPL (4 frames each, OBPL_0..7.SFB),
	// 8: PROPRO (8 frames), 9: OBPLBF (8 frames), 10: OBPLFB (8 frames).
	// These are the original walking-turn frames selected when already
	// moving with POINTROTATE 0.
	Common::Array< Common::Array<PFrame> > _turnGroups;

	Common::Array<TurnEntry> _turnEntries;
	uint _turnEntry;
	int _turnCol;
	bool _turning;
	bool _turnUseIdleCounts;
	bool _turnResumeWalk;

	// Directional walking/stay shadow masks (SH_FR/SH_PR/SH_BA/SHSFR/SHSBA,
	// 12 frames each) and rotation masks SHROT01..17, loaded from RESOURCE.PAK
	// like the original startup loader (DAT_0085a450 / DAT_007cce18 tables).
	Graphics::Surface *_shadowWalk[5][12];
	Graphics::Surface *_shadowRot[17];
	void loadShadowFrames();
	void freeShadowFrame(Graphics::Surface *&surface);

	Common::Array<PFrame> loadAnimation(const char *id, const int frames);
	Graphics::Surface *loadFrame(const char *id);
	void loadTurnFrames();

	void getFacingForPoint(const Common::Point &target, int &dir, int &sign) const;
	void setOriginalFacing(int dir, int sign);
	bool turnToward(const Common::Point &target, uint32 time, bool requireShown);
	void setTurnQueue(int count, int group0, int flip0, int group1 = 0, int flip1 = 0,
		int group2 = 0, int flip2 = 0, int group3 = 0, int flip3 = 0);
	void buildTurnQueue(int oldDir, int oldSign, int newDir, int newSign, bool bVar1, bool rotateInPlace = false);
	const PFrame *getTurnFrame(int group, int col) const;
	void applyTurnDelta(int group, int flip);
	void drawTurnFrame(Scene *scene);
	bool advanceTurn();

public:
	Jack(OrlandoEngine *vm);
	~Jack();
	bool initialize();

	void setScene(Scene *scene) override;
	void setPosition(const Vector2 &pos) override;
	void setPerspective(int yMin, int yMax, float scale);
	void update(uint32 time, Scene *scene) override;
	void walkTo(const Common::Point &dest, uint32 time, int dir = kDirectionNone) override;
	/** Returns the original 0..4 facing direction and facing sign. */
	void getOriginalFacing(int &dir, int &sign) const;
	/** Jack-specific mask, anchor and per-frame offset for the current pose. */
	struct ShadowMask {
		const Graphics::Surface *surface;
		int anchorX;
		int anchorY;
		float offsetX;
		float offsetY;
		bool flipped;
	};
	/**
	 * Original FUN_00427ab0 mask selection: SH_*[direction][frame] for
	 * standing/walking/walking-turn frames, SHROT[group][col] for ROTP/ROTW
	 * groups 13..20, with direction-dependent anchor tables. Returns false
	 * while a Jack insertion is active so the caller can use the generic
	 * insertion shadow path.
	 */
	bool getShadowMask(ShadowMask &mask);
	/** Implements ROTATETO: stop walking and turn in place toward target (returns true if a turn queue started). */
	bool rotateTo(const Common::Point &target, uint32 time);
	/**
	 * Implements LOOKTO: same facing/turn logic as ROTATETO (original case
	 * 0x60 vs 0x76), but without the DAT_0085cd8a/_shown gate and without
	 * waiting for the turn queue to finish.
	 */
	bool lookTo(const Common::Point &target, uint32 time);
	bool isTurning() const { return _turning; }
	void stay(int dir = kDirectionNone) override;
};

} // End of namespace Orlando

#endif
