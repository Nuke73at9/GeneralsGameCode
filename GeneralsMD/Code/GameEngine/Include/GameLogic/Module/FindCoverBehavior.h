/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// FILE: FindCoverBehavior.h //////////////////////////////////////////////////////////////////////
// Tiberium Project @feature infantry cover (08.24): SAGE's FindCoverBehavior, which Kane's Wrath and Tiberium Wars give
// their infantry, as C&C4's build of the engine runs it (research R24: its search, states and exits read in its binary).
//
// Each time the unit goes idle (not while in cover, on a bridge or inside something) it looks for a spot by cover,
// in the pathfinding cells round it out to CoverScanRange (half a cell for each 10: SAGE's 0.05 a unit) past its own,
// nearest first. A spot is one where its footprint's cells are passable and held by no other unit, one of them lies
// next to an obstacle, a line from the unit to it is passable, and a cell touching the footprint's sides is part of a
// cover object: an object with any of CoverKindOf and none of ForbiddenCoverKindOf, whoever holds it. It walks there;
// within two cells of the spot, idle again, it takes cover (the pathfinder ends a walk a cell short of a cell beside a
// structure, so a soldier crouches about a cell off the wall; SAGE allows the same 20): the IN_COVER status,
// CoverModifier (Kane's Wrath's: the COVER look, crouched, three quarters of the damage, all but never pinned down),
// turned away from the middle of the cover objects beside it. It fights from there as from anywhere it stands. It
// leaves cover as soon as it moves (not as it turns to aim), is put inside something or takes any of ForbiddenStatus;
// and when its cover object is gone (looked at once a second), then looking again at once. Idle with no cover found, it
// looks again each second (as SAGE's guard stance returns to its idle state). Holding position, it only takes cover
// where it stands. A squad's formation leaves a soldier in cover, or on his way to it, where he is.
//
//   Behavior = FindCoverBehavior ModuleTag_FindCover
//     CoverScanRange = 13.6                      ; how far round it looks (13.6: Kane's Wrath's 10 at the port's scale)
//     CoverModifier = KWAM_Modifier_Cover        ; carried while in cover
//     CoverKindOf = COVER STRUCTURE              ; what is cover: any of these kinds
//     ForbiddenCoverKindOf = NO_COVER BRIDGE     ; and none of these
//     ForbiddenStatus = AIRBORNE_TARGET          ; no cover while it has any of these (a squad's ForbiddenCoverStatus)
//   End
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/KindOf.h"
#include "Common/ObjectStatusTypes.h"
#include "GameLogic/Module/UpdateModule.h"

//-------------------------------------------------------------------------------------------------
class FindCoverBehaviorModuleData : public UpdateModuleData
{
public:
	Real m_scanRange;											///< how far round it looks for a spot
	NameKeyType m_coverModifier;						///< carried while in cover
	KindOfMaskType m_coverKindOf;						///< what is cover: any of these
	KindOfMaskType m_forbiddenCoverKindOf;	///< and none of these
	ObjectStatusMaskType m_forbiddenStatus;	///< no cover with any of these

	FindCoverBehaviorModuleData();
	static void buildFieldParse( MultiIniFieldParse &p );
};

//-------------------------------------------------------------------------------------------------
class FindCoverBehavior : public UpdateModule
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( FindCoverBehavior, "FindCoverBehavior" )
	MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA( FindCoverBehavior, FindCoverBehaviorModuleData )

public:
	enum CoverState CPP_11(: Int)
	{
		COVER_NONE = 0,		///< not in cover
		COVER_HEADING,		///< walking to a spot by cover
		COVER_IN					///< in cover
	};

	FindCoverBehavior( Thing *thing, const ModuleData *moduleData );
	// virtual destructor prototype provided by memory pool declaration

	virtual UpdateSleepTime update() override;
	/// it watches while disabled too: a soldier in cover stays in it while stunned
	virtual DisabledMaskType getDisabledTypesToProcess() const override { return DISABLEDMASK_ALL; }

	CoverState getCoverState() const { return (CoverState)m_state; }
	const Coord3D &getSpot() const { return m_spot; }
	ObjectID getCoverID() const { return m_coverID; }
	Real getFacing() const { return m_facing; }
	/// whether that object counts as cover for this unit
	Bool isCover( const Object *obj ) const;

	static FindCoverBehavior *find( const Object *obj );
	/// in cover or on its way to it (the squad leaves such a soldier where he is)
	static Bool isTakingCover( const Object *obj );

private:
	/// whether it may take cover (or stay in it) just now: on the ground, not inside, not dead, none of ForbiddenStatus
	Bool mayTakeCover() const;
	/// the nearest spot by cover round it (SAGE's search), its facing and the cover object; FALSE when there is none
	Bool findCover( Coord3D *spot, Real *facing, ObjectID *coverID ) const;
	/// what it looks for when it goes idle: cover where it stands, or a spot to walk to; FALSE when there is none
	Bool lookForCover();
	void enterCover();
	void leaveCover( const char *why );

	Int m_state;									///< CoverState
	Coord3D m_spot;								///< its spot by cover
	Real m_facing;								///< which way it faces there
	ObjectID m_coverID;						///< the cover object beside it
	Coord3D m_coverPos;						///< where it stood as it took cover (it leaves cover once moved off it)
	Bool m_wasIdle;								///< idle at its last look (a search waits until it goes idle again)
	UnsignedInt m_nextCoverCheck;	///< frame it next checks that its cover still stands (out of cover: that it looks again)
};
