// The whole playable layer as text. Edit this to redesign the level.
// One character = one 4 m x 4 m tile. The player walks DOWN the map (+X).
//
//  (space) abyss        @ outer wall (GBE cannot break)   # wall (GBE breaks it)
//  . floor              L floor + lamp                    c low cover: crouch behind it
//  a wall group A  \    The City shifts: when one group   T stepping here starts the shift
//  b wall group B  /    is shut, the other is open
//  S start              H rest point in human pocket      h pocket floor (units cannot enter)
//  N human (scan them)  E the edge (level end)            P units arrive here after a GBE shot
//  1-2, 3-4, 5-6, 7-8   patrol end points of each unit
#pragma once
#include "CoreMinimal.h"

namespace CityMap
{
	static const TCHAR* const Lines[] =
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
		TEXT("@@@@@@hNh.H.hhh@@@@@@"),
		TEXT("@@@@@@hhhhLhhNh@@@@@@"),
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
	static constexpr int32 Height = UE_ARRAY_COUNT(Lines);
	static constexpr int32 Width = 21;
}
