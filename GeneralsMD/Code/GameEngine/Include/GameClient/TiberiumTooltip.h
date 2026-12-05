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

// FILE: TiberiumTooltip.h ////////////////////////////////////////////////////////////////////////
// Tiberium Project @feature (11.25) tooltips that say why (TiberiumGameData Tooltips = Yes; the user's directive of 4/12,
// section 6.2): what a command cannot do now is said, and why, not only shown dim.
//   - whyNot: for a command button and the object that would use it (the selected one, a producer, a builder, a power's
//     source), what it still needs, under C&C4's "Requires:" (the structures and upgrades missing: a tech tier, a
//     General's promotion), and what else stands in the way, each a sentence with its numbers: the credits still to find,
//     the command points needed and free, the support points, the queue's length, the limit, the seconds to wait for a
//     power or a reload, and what disables the object (no power, an EMP, a hacker, subdual). It asks what the control
//     bar asks (ControlBar::getCommandAvailability), in its order, so a dim button and its reasons agree.
//   - Zero Hour's tooltip over a command button adds these lines (ControlBarPopupDescription), in place of its own few
//     ("Insufficient funds"); the HUD keeps it current while it shows.
//   - The command bar's builds, its powers and C&C4's buttons (CALL CRAWLER, TIER IV) get a tooltip of their own, drawn
//     as C&C4's (the 18 Nov recording): a box in the side's colour above the bar at the screen's right; the name in white,
//     "Requires:" in yellow with what is missing below it, the reasons in a warning colour, then the time and the price,
//     then the description.
// Its words are labels a mod's strings may give (TOOLTIP:...), each with its English here.
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Lib/BaseType.h"
#include "Common/UnicodeString.h"

#include <vector>

class CommandButton;
class Object;
class Player;
class SpecialPowerTemplate;
class ThingTemplate;
class UpgradeTemplate;

class TiberiumTooltip
{
public:
	/// why a command cannot be used now: what it still needs ("Requires:"), and what else stands in the way
	struct Why
	{
		std::vector<UnicodeString> needs;
		std::vector<UnicodeString> reasons;
		void clear() { needs.clear(); reasons.clear(); }
		Bool empty() const { return needs.empty() && reasons.empty(); }
	};

	/// the command bar's tooltip: its name, the time and the price, the description, and why not
	struct Card
	{
		UnicodeString title;
		std::vector<UnicodeString> facts;
		UnicodeString description;
		Why why;
		void clear() { title.clear(); facts.clear(); description.clear(); why.clear(); }
	};

	/// TiberiumGameData Tooltips
	static Bool isOn();

	/// why 'button' cannot be used now by 'obj' (null: what the player alone lacks), added to 'why'
	static void whyNot( const CommandButton *button, Object *obj, Why *why );
	/// the object Zero Hour's tooltip over 'button' speaks for: the selection's first, or a shortcut power's most ready source
	static Object *objectFor( const CommandButton *button );
	/// what a power still needs and what stands in its way (its upgrade, its charge, its price, its source's state)
	static void whyNotPower( const SpecialPowerTemplate *power, Object *source, Why *why );

	/// the lines as Zero Hour's tooltip takes them: "Requires: A, B", then a reason a line
	static UnicodeString joined( const Why &why );
	/// the command bar's card for a build: its name, time, price (credits, command points), description
	static void cardForBuild( const CommandButton *button, const ThingTemplate *thing, const UpgradeTemplate *upgrade,
		Player *player, Card *card );
	/// the card for a power of the cog: its name, price (support points, credits), recharge, description, and why not
	static void cardForPower( const CommandButton *button, const SpecialPowerTemplate *power, Object *source, Card *card );

	/// a label's text, else the English given (a mod's strings may say it otherwise)
	static UnicodeString text( const char *label, const wchar_t *english );
	/// an upgrade's name: its DisplayName's text, else its own name spelt out
	static UnicodeString upgradeName( const UpgradeTemplate *upgrade );
	/// a button's label without the '&' that marks its hotkey
	static UnicodeString plainLabel( const AsciiString &label );
	/// frames as C&C4's clock: "0:45"
	static UnicodeString clock( UnsignedInt frames );

	/// the command bar's tooltip drawn: its right edge at 'right', its foot at 'bottom', in the side's colour
	static void draw( const Card &card, Int right, Int bottom, Color accent );
	/// test runs: the card's lines, for the log
	static void describe( const Card &card, char *buffer, Int size );
	/// the end of a game, a new screen size: its strings let go
	static void reset();
};
