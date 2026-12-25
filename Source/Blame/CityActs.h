// The six acts: layout, people and dialogue. Edit this file to redesign the game.
// One character = one 4 m x 4 m tile. Every line must be 21 characters. The player walks DOWN the map (+X).
//
//  (space) abyss        @ outer wall (GBE cannot break)   # wall (GBE breaks it)
//  . floor              L floor + lamp                    c low cover: crouch behind it
//  a wall group A  \    The City shifts: when one group   T walking past this row starts the shift
//  b wall group B  /    is shut, the other is open
//  d locked door: a partner who can open doors opens it
//  S start              H rest point (several allowed)    h pocket floor (enemies cannot enter)
//  l pocket lamp        n human in a pocket               N human outside a pocket
//  C partner waits here E end of the act                  P units arrive here after a GBE shot
//  1-2, 3-4, 5-6, 7-8   patrol end points of each Safeguard. Reused pairs match up in map order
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

	enum class EScene : uint8 { Intro, Reveal, End };

	/** One camera move in a cutscene. Points are offsets in cm (x forward, y right, z up) from a map mark. Mark 'p' is the partner. */
	struct FShot
	{
		EScene Scene;
		const TCHAR* Line;
		float Seconds;
		TCHAR From;
		float FromStart[3];
		float FromEnd[3];
		TCHAR To;
		float ToStart[3];
		float ToEnd[3];
	};

	/** How one act looks. The numbers multiply the values in act 1. */
	struct FLook
	{
		const TCHAR* Walls;    // Concrete, Panel, Plate or Growth. Floors are always concrete
		float Haze;            // how bright the fog is
		float Thickness;       // how dense the fog is
		float Lamps;
		float Stone;           // how pale the walls are
		float Wet;             // how much of the floor is under water, 0 to 1
		const TCHAR* Props;    // Blender parts named prop_..., separated by spaces
	};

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
		const FShot* Shots;
		int32 ShotCount;
		FLook Look;
	};

	static const FShot Shots1[] =
	{
		{ EScene::Intro, TEXT("The City has been building itself for longer than anyone has counted."), 6.5f, TEXT('S'), { 2800.f, -3000.f, 1500.f }, { 3000.f, -2300.f, 1100.f }, TEXT('S'), { 4200.f, 0.f, 0.f }, { 4300.f, 0.f, 100.f } },
		{ EScene::Intro, TEXT("Somewhere in it, a human still carries the gene that could make it stop."), 6.5f, TEXT('L'), { 3300.f, -60.f, 40.f }, { 3300.f, -160.f, 70.f }, TEXT('S'), { 3900.f, 1500.f, 900.f }, { 3900.f, 1500.f, 500.f } },
		{ EScene::Intro, TEXT("Walk."), 3.0f, TEXT('S'), { 560.f, 90.f, 120.f }, { 400.f, 60.f, 150.f }, TEXT('S'), { 0.f, 0.f, 135.f }, { 0.f, 0.f, 145.f } },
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
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hhlhHhhhh@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@1...c.........c...2@"),
		TEXT("@..c...  ...  ...c..@"),
		TEXT("@......  .L.  ......@"),
		TEXT("@..c...  ...  ...c..@"),
		TEXT("@.....c.......c.....@"),
		TEXT("@##.#####...#####.##@"),
		TEXT("@1...c.........c...2@"),
		TEXT("@.c......c.c......c.@"),
		TEXT("@....L.........L....@"),
		TEXT("@..c.....c.c.....c..@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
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

	static const FShot Shots2[] =
	{
		{ EScene::Intro, TEXT("The Capitol. Nobody has worked here in an age."), 5.0f, TEXT('S'), { 840.f, -1500.f, 560.f }, { 840.f, -1200.f, 300.f }, TEXT('S'), { 900.f, 1500.f, 60.f }, { 1000.f, 1500.f, 90.f } },
		{ EScene::Intro, TEXT("Something is asleep in the side rooms."), 4.5f, TEXT('s'), { -330.f, 300.f, 230.f }, { -260.f, 240.f, 150.f }, TEXT('s'), { 0.f, 0.f, 40.f }, { 0.f, 0.f, 50.f } },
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
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hhlhHhhhh@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@1.....c.....c.....2@"),
		TEXT("@.###.###.#.###.###.@"),
		TEXT("@.#s....#.#.#....s#.@"),
		TEXT("@.#..L..#.#.#..L..#.@"),
		TEXT("@.###.###.#.###.###.@"),
		TEXT("@...................@"),
		TEXT("@..c...c.....c...c..@"),
		TEXT("@#########d#########@"),
		TEXT("@..s....c...c....s..@"),
		TEXT("@.....c.......c.....@"),
		TEXT("@1...c....L....c...2@"),
		TEXT("@..c.............c..@"),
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

	static const FShot Shots3[] =
	{
		{ EScene::Intro, TEXT("Light, a long way off. Then voices."), 5.5f, TEXT('S'), { 1300.f, -2300.f, 1000.f }, { 1700.f, -1700.f, 700.f }, TEXT('S'), { 3000.f, 100.f, 0.f }, { 3000.f, 100.f, 100.f } },
		{ EScene::Intro, TEXT("They fish current out of the old cables, and share it."), 5.5f, TEXT('n'), { -330.f, -250.f, 190.f }, { -200.f, -290.f, 120.f }, TEXT('n'), { 20.f, 60.f, 55.f }, { 20.f, 40.f, 50.f } },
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
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hhlhHhhhh@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@1..c...........c..2@"),
		TEXT("@....    ...    ....@"),
		TEXT("@..c.    .L.    .c..@"),
		TEXT("@....    ...    ....@"),
		TEXT("@.......c...c.......@"),
		TEXT("@..s...............s@"),
		TEXT("@####a#########b####@"),
		TEXT("@1..c...........c..2@"),
		TEXT("@.....    .    .....@"),
		TEXT("@.c...    .    ...c.@"),
		TEXT("@.....    .    .....@"),
		TEXT("@...c.....L.....c...@"),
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

	static const FShot Shots4[] =
	{
		{ EScene::Intro, TEXT("The village lamps went out an hour ago."), 5.0f, TEXT('S'), { 840.f, -1400.f, 460.f }, { 860.f, -1000.f, 240.f }, TEXT('S'), { 1500.f, 900.f, 90.f }, { 1600.f, 900.f, 120.f } },
		{ EScene::Reveal, TEXT("It was wearing her face."), 4.5f, TEXT('X'), { -520.f, -150.f, 80.f }, { -300.f, -80.f, 170.f }, TEXT('X'), { 0.f, 0.f, 180.f }, { 0.f, 0.f, 212.f } },
		{ EScene::Reveal, TEXT("Take my notes. Go."), 4.5f, TEXT('p'), { -260.f, -240.f, 150.f }, { -210.f, -190.f, 70.f }, TEXT('p'), { 0.f, 0.f, 30.f }, { 0.f, 0.f, 20.f } },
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
		TEXT("@.....#.......#.....@"),
		TEXT("@.c...#..c.c..#...c.@"),
		TEXT("@.....c...L...c.....@"),
		TEXT("@.###.###.#.###.###.@"),
		TEXT("@.....#...#...#.....@"),
		TEXT("@.#.#.#.#.#.#.#.#.#.@"),
		TEXT("@.#...#.#...#.#...#.@"),
		TEXT("@.#####.#####.#####.@"),
		TEXT("@.........L.........@"),
		TEXT("@..c...c.....c...c..@"),
		TEXT("@1...c..c...c..c...2@"),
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

	static const FShot Shots5[] =
	{
		{ EScene::Intro, TEXT("She died. The City kept what it could use."), 5.5f, TEXT('S'), { 300.f, 420.f, 60.f }, { 270.f, 330.f, 120.f }, TEXT('S'), { 0.f, 130.f, 120.f }, { 0.f, 130.f, 150.f } },
		{ EScene::Intro, TEXT("Now she walks like one of them."), 4.5f, TEXT('S'), { 520.f, 60.f, 150.f }, { 430.f, 60.f, 160.f }, TEXT('S'), { 0.f, 65.f, 140.f }, { 0.f, 65.f, 145.f } },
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
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hhlhHhhhh@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@1...c..c...c..c...2@"),
		TEXT("@...................@"),
		TEXT("@####a#########b####@"),
		TEXT("@..  ....   ....  ..@"),
		TEXT("@..  .L..   ..L.  ..@"),
		TEXT("@..  ....   ....  ..@"),
		TEXT("@...................@"),
		TEXT("@####b#########a####@"),
		TEXT("@1.................2@"),
		TEXT("@..c..s..c.c..s..c..@"),
		TEXT("@.........L.........@"),
		TEXT("@.c...c.......c...c.@"),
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

	static const FShot Shots6[] =
	{
		{ EScene::Intro, TEXT("The child has never seen an outside."), 4.5f, TEXT('C'), { -330.f, -330.f, 130.f }, { -270.f, -250.f, 80.f }, TEXT('C'), { 0.f, 0.f, 50.f }, { 0.f, 0.f, 55.f } },
		{ EScene::Intro, TEXT("Nobody has."), 4.0f, TEXT('E'), { -2700.f, 1900.f, 1100.f }, { -2300.f, 1700.f, 900.f }, TEXT('E'), { -600.f, 0.f, 0.f }, { -300.f, 0.f, 0.f } },
		{ EScene::End, TEXT("There is nothing past this. Only air."), 6.0f, TEXT('E'), { -420.f, 260.f, 150.f }, { -900.f, 420.f, 330.f }, TEXT('E'), { 500.f, 0.f, 150.f }, { 600.f, 0.f, 200.f } },
		{ EScene::End, TEXT(""), 5.0f, TEXT('E'), { -1500.f, -900.f, 300.f }, { -3200.f, -1500.f, 1200.f }, TEXT('E'), { 0.f, 0.f, 100.f }, { 0.f, 0.f, 0.f } },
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
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@@@@@@hhhhhhhhh@@@@@@"),
		TEXT("@@@@@@hhlhHhhhh@@@@@@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
		TEXT("@1....c.......c....2@"),
		TEXT("@.##.###.....###.##.@"),
		TEXT("@.#s...#..L..#...s#.@"),
		TEXT("@.##.###.....###.##.@"),
		TEXT("@....c...c.c...c....@"),
		TEXT("@.......     .......@"),
		TEXT("@..c....     ....c..@"),
		TEXT("@.......     .......@"),
		TEXT("@1...c.........c...2@"),
		TEXT("@..c.....L.......c..@"),
		TEXT("@@@@@@@@@@.@@@@@@@@@@"),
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
			EPartner::None, false, false, true, TEXT(""), Shots1, UE_ARRAY_COUNT(Shots1),
			{ TEXT("Concrete"), 1.f, 1.f, 1.f, 1.f, 0.42f, TEXT("pipes rubble sign") } },
		{ TEXT("The Capitol"), TEXT("Someone here can read the trace."), TEXT("She walks behind you now."), Map2, UE_ARRAY_COUNT(Map2), People2, UE_ARRAY_COUNT(People2),
			EPartner::Scientist, false, false, false, TEXT("I can read it. I can open doors too. Do not run ahead of me."), Shots2, UE_ARRAY_COUNT(Shots2),
			{ TEXT("Panel"), 1.15f, 0.9f, 1.1f, 1.15f, 0.24f, TEXT("desk cabinet chair sign") } },
		{ TEXT("The Electro-Fishers"), TEXT("People live here. It has been a long time."), TEXT("The village lamps go out behind you."), Map3, UE_ARRAY_COUNT(Map3), People3, UE_ARRAY_COUNT(People3),
			EPartner::Scientist, true, false, false, TEXT("Voices. Real ones."), Shots3, UE_ARRAY_COUNT(Shots3),
			{ TEXT("Plate"), 0.85f, 1.1f, 0.95f, 1.f, 0.62f, TEXT("crate net pipes") } },
		{ TEXT("The Safeguard Revealed"), TEXT("The visitor from the village is following."), TEXT("You carry what is left of her work."), Map4, UE_ARRAY_COUNT(Map4), People4, UE_ARRAY_COUNT(People4),
			EPartner::Scientist, true, true, false, TEXT("I know that walk. Keep moving."), Shots4, UE_ARRAY_COUNT(Shots4),
			{ TEXT("Concrete"), 0.42f, 1.35f, 0.6f, 0.72f, 0.5f, TEXT("rubble pipes sign") } },
		{ TEXT("Transformation"), TEXT("She came back as one of them."), TEXT("She stops at the last door. She cannot cross it."), Map5, UE_ARRAY_COUNT(Map5), People5, UE_ARRAY_COUNT(People5),
			EPartner::Guardian, true, false, false, TEXT("I remember you. Mostly."), Shots5, UE_ARRAY_COUNT(Shots5),
			{ TEXT("Growth"), 0.68f, 1.15f, 0.8f, 0.9f, 0.52f, TEXT("growth growth pipes") } },
		{ TEXT("The Edge"), TEXT("Take the child to the edge of the City."), TEXT("The child breathes in. The City continues."), Map6, UE_ARRAY_COUNT(Map6), People6, UE_ARRAY_COUNT(People6),
			EPartner::Child, false, false, false, TEXT("Is it far?"), Shots6, UE_ARRAY_COUNT(Shots6),
			{ TEXT("Concrete"), 1.75f, 1.1f, 1.35f, 1.4f, 0.3f, TEXT("rubble sign crate") } },
	};
	static constexpr int32 Count = UE_ARRAY_COUNT(All);

	/** Shown after the last act and from the title screen. A line that starts with # is a heading. */
	static const TCHAR* const Credits[] =
	{
		TEXT("#BLAME!"), TEXT("an adaptation"), TEXT(""),
		TEXT("#A final year project by"), TEXT("Zainab Naveed"), TEXT("Syed Qurat ul Ain"), TEXT(""),
		TEXT("Air University, Islamabad"), TEXT(""),
		TEXT("#Based on the manga BLAME! by"), TEXT("Tsutomu Nihei"), TEXT(""),
		TEXT("A non-commercial student fan work."), TEXT("Not made or approved by the rights holders."), TEXT(""),
		TEXT("#Made with"), TEXT("Unreal Engine"), TEXT("Blender"), TEXT("three.js"), TEXT("eSpeak NG"), TEXT("Photoscans from Poly Haven (polyhaven.com)"), TEXT(""),
		TEXT("Code, models, music and placeholder voices"), TEXT("made with help from Claude, an AI by Anthropic"), TEXT(""),
		TEXT("Thank you for walking."),
	};
	static constexpr int32 CreditCount = UE_ARRAY_COUNT(Credits);
}
