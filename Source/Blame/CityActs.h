// The six acts: layout, people and dialogue. Edit this file to redesign the game.
// One character = one 4 m x 4 m tile. Every line must be 21 characters. The player walks DOWN the map (+X).
//
//  (space) abyss        @ outer wall (GBE cannot break)   # wall (GBE breaks it)
//  . floor              L floor + lamp                    c low cover: crouch behind it
//  a wall group A  \    The City shifts: when one group   T walking past this row starts the shift
//  b wall group B  /    is shut, the other is open
//  d locked door: a partner who can open doors opens it
//  S start              H rest point in a human pocket    h pocket floor (enemies cannot enter)
//  l pocket lamp        n human in a pocket               N human outside a pocket
//  C partner waits here E end of the act                  P units arrive here after a GBE shot
//  1-2, 3-4, 5-6, 7-8   patrol end points of each Safeguard
//  s Silicon Life sleeps here
//  X hunter appears here, once the player walks past row R
//
// All dialogue is original. Act names and order come from the team's concept document.
// The document says the order must still be checked against the manga volumes.
#pragma once
#include "CoreMinimal.h"

enum class EPartner : uint8 { None, Scientist, Guardian, Child };

namespace CityActs
{
	static constexpr int32 Width = 21;

	struct FPerson { const TCHAR* Greeting; const TCHAR* ScanResult; };

	struct FAct
	{
		const TCHAR* Name;
		const TCHAR* Intro;
		const TCHAR* Outro;
		const TCHAR* const* Lines;
		int32 Height;
		const FPerson* People;      // in map order, top to bottom
		int32 PeopleCount;
		EPartner Partner;
		bool bPartnerFromStart;     // false: the partner waits at C
		bool bPartnerDiesAtReveal;  // when the hunter appears
		bool bScanToFinish;         // scan the last human instead of walking to E
		const TCHAR* PartnerLine;   // said when the partner joins
	};

	static const TCHAR* const Map1[] =
	{
		TEXT("@@@@@@@@@@@@@@@@@@@@@"),
		TEXT("@@@@@@@@@...@@@@@@@@@"),
		TEXT("@@@@@@@@@.S.@@@@@@@@@"),
		TEXT("@@@@@@@@@.L.@@@@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("          ....       "),
		TEXT("             .       "),
		TEXT("           L..       "),
		TEXT("           .         "),
		TEXT("          ..         "),
		TEXT("          .          "),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@...........c......1@"),
		TEXT("@.###.#######.####..@"),
		TEXT("@.#...#.....#....#c.@"),
		TEXT("@.#.###.L.c.####.#..@"),
		TEXT("@.c.....#.#......c..@"),
		TEXT("@.#####.#.#.#######.@"),
		TEXT("@2......c...c......L@"),
		TEXT("@#########.#########@"),
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hnh.H.hhh@@@@@@"),
		TEXT("@@@@@@hhhhlhhnh@@@@@@"),
		TEXT("@#########.#########@"),
		TEXT("@3...c....T....c...P@"),
		TEXT("@..c....c...c.....c.@"),
		TEXT("@.....#.......#.....@"),
		TEXT("@.c..L#..c.c..#L..c.@"),
		TEXT("@.....#.......#....4@"),
		TEXT("@####a#########b####@"),
		TEXT("@5..c.....#.....c...@"),
		TEXT("@.....c...#..c......@"),
		TEXT("@..c...L..#..L...c..@"),
		TEXT("@.....c.......c....6@"),
		TEXT("@####b#########a####@"),
		TEXT("@..c......c.....c..7@"),
		TEXT("@.c.....c....c....c.@"),
		TEXT("@8..c......L....c..P@"),
		TEXT("@@@@@@@@@###@@@@@@@@@"),
		TEXT("         ...         "),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("        .....        "),
		TEXT("        .N.E.        "),
		TEXT("        .....        "),
	};
	static const FPerson People1[] =
	{
		{ TEXT("You crossed the bridge? Nobody crosses the bridge."), TEXT("GENE: ABSENT") },
		{ TEXT("When dust falls, the walls are about to move."), TEXT("GENE: ABSENT") },
		{ TEXT("I stopped walking here. It looked like an end."), TEXT("GENE: TRACE. SOURCE FURTHER UP.") },
	};

	static const TCHAR* const Map2[] =
	{
		TEXT("@@@@@@@@@@@@@@@@@@@@@"),
		TEXT("@@@@@@@@@.S.@@@@@@@@@"),
		TEXT("@@@@@@@@@.L.@@@@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@....c.........c....@"),
		TEXT("@.##.###.###.###.##.@"),
		TEXT("@.#...#...#...#...#.@"),
		TEXT("@.#.s.#.L.#.s.#...#1@"),
		TEXT("@.#...#...#...#...#.@"),
		TEXT("@.##.###.###.###.##.@"),
		TEXT("@...................@"),
		TEXT("@..c..c......c...c..@"),
		TEXT("@2######.###.######.@"),
		TEXT("@....c...........c..@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hnhhHhhCh@@@@@@"),
		TEXT("@@@@@@hhhhlhhhh@@@@@@"),
		TEXT("@@@@@@@@@@d@@@@@@@@@@"),
		TEXT("@3..................@"),
		TEXT("@....c...c....c.....@"),
		TEXT("@.####.#######.####.@"),
		TEXT("@.#..#.#.....#.#..#.@"),
		TEXT("@.#s...#..L..#...s#.@"),
		TEXT("@.#..#.#.....#.#..#.@"),
		TEXT("@.####.###.###.####.@"),
		TEXT("@...c.....T......c.4@"),
		TEXT("@####a#########b####@"),
		TEXT("@5.c.............c..@"),
		TEXT("@....c..L....c......@"),
		TEXT("@.c......c......c..6@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("        .....        "),
		TEXT("        ..E..        "),
		TEXT("        .....        "),
	};
	static const FPerson People2[] =
	{
		{ TEXT("Something sleeps in the side rooms. Step softly."), TEXT("GENE: ABSENT") },
	};

	static const TCHAR* const Map3[] =
	{
		TEXT("@@@@@@@@@@@@@@@@@@@@@"),
		TEXT("@@@@@@@@@.S.@@@@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("          .          "),
		TEXT("          ...        "),
		TEXT("            .        "),
		TEXT("         L...        "),
		TEXT("         .           "),
		TEXT("@@@@@@@@@.@@@@@@@@@@@"),
		TEXT("@1...c.......c.....2@"),
		TEXT("@.##.###.###.###.##.@"),
		TEXT("@........L..........@"),
		TEXT("@.##.###.###.###.##.@"),
		TEXT("@....c.......c...s..@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@@@@hhhhhhhhhhhhh@@@@"),
		TEXT("@@@@hnhhlhhhhhhnh@@@@"),
		TEXT("@@@@hhhhhhHhhhhhh@@@@"),
		TEXT("@@@@hhnhhhhhhlhhh@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@...c....T....c.....@"),
		TEXT("@.c....c....c....c..@"),
		TEXT("@3......L..........4@"),
		TEXT("@####a#########b####@"),
		TEXT("     .         .     "),
		TEXT("     .         .     "),
		TEXT("     ...     ...     "),
		TEXT("       .     .       "),
		TEXT("       ...L...       "),
		TEXT("          .          "),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@..s....c....c...s..@"),
		TEXT("@.c...#....#....c...@"),
		TEXT("@5....#.L..#.......6@"),
		TEXT("@..c..#....#..c.....@"),
		TEXT("@.....c....c......P.@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("        .....        "),
		TEXT("        ..E..        "),
		TEXT("        .....        "),
	};
	static const FPerson People3[] =
	{
		{ TEXT("We fish for current here. Mind the cables."), TEXT("GENE: ABSENT") },
		{ TEXT("Our visitor has not eaten in days. She says she is fine."), TEXT("GENE: ABSENT") },
		{ TEXT("Stay as long as you like. I am staying too."), TEXT("GENE: READING REFUSED") },
	};

	static const TCHAR* const Map4[] =
	{
		TEXT("@@@@@@@@@@@@@@@@@@@@@"),
		TEXT("@@@@@@@@@.S.@@@@@@@@@"),
		TEXT("@@@@@@@@@.L.@@@@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@1...c..c...c..c....@"),
		TEXT("@.....#.......#.....@"),
		TEXT("@.c...#...L...#...c.@"),
		TEXT("@.....#.......#....2@"),
		TEXT("@####...##.##...####@"),
		TEXT("@3.c......c......c..@"),
		TEXT("@......c.....c.....4@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hnhhHhhlh@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@..c...........c....@"),
		TEXT("@.......L..R.....X..@"),
		TEXT("@..c...........c....@"),
		TEXT("@####.###.###.######@"),
		TEXT("@.....#.....#.......@"),
		TEXT("@.###...#.#...#####.@"),
		TEXT("@.#.....#.#.....#...@"),
		TEXT("@.#.#####.#####.#.#.@"),
		TEXT("@...L.........L...#.@"),
		TEXT("@#####.###.###.####.@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("          .          "),
		TEXT("          ....       "),
		TEXT("             .       "),
		TEXT("        L.....       "),
		TEXT("        .            "),
		TEXT("@@@@@@@@.@@@@@@@@@@@@"),
		TEXT("@.....c.......c.....@"),
		TEXT("@.c.......c.......c.@"),
		TEXT("@.....s...L...s.....@"),
		TEXT("@..c.....c.......c..@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("        .....        "),
		TEXT("        ..E..        "),
		TEXT("        .....        "),
	};
	static const FPerson People4[] =
	{
		{ TEXT("Our visitor left before the lamps went out."), TEXT("GENE: ABSENT") },
	};

	static const TCHAR* const Map5[] =
	{
		TEXT("@@@@@@@@@@@@@@@@@@@@@"),
		TEXT("@@@@@@@@@.S.@@@@@@@@@"),
		TEXT("@@@@@@@@@.L.@@@@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@1....c.....c......2@"),
		TEXT("@..#...  ...  ...#..@"),
		TEXT("@..#.L.  ...  ...#..@"),
		TEXT("@..#...  ...  ...#..@"),
		TEXT("@.....c.....c.......@"),
		TEXT("@..  ....  ....  ...@"),
		TEXT("@3.  ..c.  .c..  ..4@"),
		TEXT("@..  ....  ....  ...@"),
		TEXT("@...s.....T.....s...@"),
		TEXT("@####a#########b####@"),
		TEXT("@..c.....  .....c...@"),
		TEXT("@5....c......c.....6@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hlhhHhhnh@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@7......c...c......8@"),
		TEXT("@.##..  .....  ..##.@"),
		TEXT("@.#L..  ..c..  ...#.@"),
		TEXT("@.##..  .....  ..##.@"),
		TEXT("@..s.............s..@"),
		TEXT("@####b#########a####@"),
		TEXT("@.....c.......c.....@"),
		TEXT("@.c.......L.......cP@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("        .....        "),
		TEXT("        ..E..        "),
		TEXT("        .....        "),
	};
	static const FPerson People5[] =
	{
		{ TEXT("That thing beside you. It nodded at me."), TEXT("GENE: ABSENT") },
	};

	static const TCHAR* const Map6[] =
	{
		TEXT("@@@@@@@@@@@@@@@@@@@@@"),
		TEXT("@@@@@@@@@.S.@@@@@@@@@"),
		TEXT("@@@@@@@@@.L.@@@@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hnhhHhlCh@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@1...c..c...c..c...2@"),
		TEXT("@..c....c...c....c..@"),
		TEXT("@.....#...L...#.....@"),
		TEXT("@.c...#.......#...c.@"),
		TEXT("@3....#..c.c..#....4@"),
		TEXT("@.........T.........@"),
		TEXT("@####a#########b####@"),
		TEXT("@..c.....c......c...@"),
		TEXT("@5....c...L..c.....6@"),
		TEXT("@.c.............c...@"),
		TEXT("@####b#########a####@"),
		TEXT("@..s.....c.c.....s..@"),
		TEXT("@7...c....L....c...8@"),
		TEXT("@..c....c...c....cP.@"),
		TEXT("@@@@@@@@@###@@@@@@@@@"),
		TEXT("         ...         "),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("          ....       "),
		TEXT("             .       "),
		TEXT("        L.....       "),
		TEXT("        .            "),
		TEXT("        ...          "),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("          .          "),
		TEXT("       .......       "),
		TEXT("       ...E...       "),
		TEXT("       .......       "),
	};
	static const FPerson People6[] =
	{
		{ TEXT("The air changes past the last wall. I have felt it."), TEXT("GENE: ABSENT") },
	};

	static const FAct All[] =
	{
		{ TEXT("The Wanderer"), TEXT("Find a human who still carries the gene."), TEXT("A trace. Somewhere above."), Map1, UE_ARRAY_COUNT(Map1), People1, UE_ARRAY_COUNT(People1),
			EPartner::None, false, false, true, TEXT("") },
		{ TEXT("The Capitol"), TEXT("Someone here can read the trace."), TEXT("She walks behind you now."), Map2, UE_ARRAY_COUNT(Map2), People2, UE_ARRAY_COUNT(People2),
			EPartner::Scientist, false, false, false, TEXT("I can read it. I can open doors too. Do not run ahead of me.") },
		{ TEXT("The Electro-Fishers"), TEXT("People live here. It has been a long time."), TEXT("The village lamps go out behind you."), Map3, UE_ARRAY_COUNT(Map3), People3, UE_ARRAY_COUNT(People3),
			EPartner::Scientist, true, false, false, TEXT("Voices. Real ones.") },
		{ TEXT("The Safeguard Revealed"), TEXT("The visitor from the village is following."), TEXT("You carry what is left of her work."), Map4, UE_ARRAY_COUNT(Map4), People4, UE_ARRAY_COUNT(People4),
			EPartner::Scientist, true, true, false, TEXT("I know that walk. Keep moving.") },
		{ TEXT("Transformation"), TEXT("She came back as one of them."), TEXT("She stops at the last door. She cannot cross it."), Map5, UE_ARRAY_COUNT(Map5), People5, UE_ARRAY_COUNT(People5),
			EPartner::Guardian, true, false, false, TEXT("I remember you. Mostly.") },
		{ TEXT("The Edge"), TEXT("Take the child to the edge of the City."), TEXT("The child breathes in. The City continues."), Map6, UE_ARRAY_COUNT(Map6), People6, UE_ARRAY_COUNT(People6),
			EPartner::Child, false, false, false, TEXT("Is it far?") },
	};
	static constexpr int32 Count = UE_ARRAY_COUNT(All);
}
