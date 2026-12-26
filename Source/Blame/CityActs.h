// The twelve acts: people, dialogue, cutscenes and looks. The layouts are in CityMaps.h, which Tools/grow_city.py makes.
// In a map, one character = one 4 m x 4 m tile. Every line must be 61 characters. The player walks DOWN the map (+X).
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
//  w sentry: stands still and sweeps its gaze. If it sees the player it calls every unit nearby
//  g charge cell: one shot for the GBE            i record: old writing on a post. Records are in map order
//  v vent: breathes fire on a rhythm. Its roar covers the player's steps
//  e Listener: blind. Hunts by sound alone
//  k switch: throw it by hand. A door (d) opens when every switch above it on the map has been thrown
//
// An act can also have a hazard that comes and goes over the whole of it. See EHazard.
//
// All dialogue is original. Act names and order come from the team's concept document.
// The document says the order must still be checked against the manga volumes.
// Acts 7 to 12 are an original continuation, not from the manga. Docs/Design/acts-7-12.md explains them.
#pragma once
#include "CoreMinimal.h"
#include "CityMaps.h"

enum class EPartner : uint8 { None, Scientist, Guardian, Child, Keeper };

/** Something the City does to everyone in it, over and over: a calm, a warning, then the hazard itself. */
enum class EHazard : uint8
{
	None,
	Wind,    // pushes sideways. A wall upwind or sneaking stops most of it
	Tide,    // slow and loud to walk in, but someone sneaking is nearly under it
	Dark     // the lamps go out. Enemies see less and hear more
};

namespace CityActs
{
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
		const TCHAR* const* Records; // in map order
		int32 RecordCount;
		EPartner Partner;
		bool bPartnerFromStart;     // false: the partner waits at C
		bool bPartnerDiesAtReveal;  // when the hunter appears
		bool bScanToFinish;         // scan the last human instead of walking to E
		const TCHAR* PartnerLine;   // said when the partner joins
		const FShot* Shots;
		int32 ShotCount;
		FLook Look;
		EHazard Hazard = EHazard::None;
	};

	static const FShot Shots1[] =
	{
		{ EScene::Intro, TEXT("The City has been building itself for longer than anyone has counted."), 6.5f, TEXT('S'), { 2800.f, -3000.f, 1500.f }, { 3000.f, -2300.f, 1100.f }, TEXT('S'), { 4200.f, 0.f, 0.f }, { 4300.f, 0.f, 100.f } },
		{ EScene::Intro, TEXT("Somewhere in it, a human still carries the gene that could make it stop."), 6.5f, TEXT('L'), { 3300.f, -60.f, 40.f }, { 3300.f, -160.f, 70.f }, TEXT('S'), { 3900.f, 1500.f, 900.f }, { 3900.f, 1500.f, 500.f } },
		{ EScene::Intro, TEXT("Walk."), 3.0f, TEXT('S'), { 560.f, 90.f, 120.f }, { 400.f, 60.f, 150.f }, TEXT('S'), { 0.f, 0.f, 135.f }, { 0.f, 0.f, 145.f } },
	};

	static const FPerson People1[] =
	{
		{ TEXT("You crossed the bridge? Nobody crosses the bridge."), TEXT("GENE: ABSENT") },
		{ TEXT("When dust falls, the walls are about to move."), TEXT("GENE: ABSENT") },
		{ TEXT("Beyond this room it opens out. Keep a wall beside you."), TEXT("GENE: ABSENT") },
		{ TEXT("We count the doors, so that we notice when there is a new one."), TEXT("GENE: ABSENT") },
		{ TEXT("I counted the lamps once. They had grown by morning."), TEXT("GENE: ABSENT") },
		{ TEXT("I stopped walking here. It looked like an end."), TEXT("GENE: TRACE. SOURCE FURTHER UP.") },
	};
	static const TCHAR* const Records1[] =
	{
		TEXT("Floor plan, revision nine million. Previous plans are no longer accurate."),
		TEXT("If you can read this wall, it was built before you were born."),
		TEXT("The span was meant to have rails. The rails were built somewhere else."),
		TEXT("Tenants are asked to leave the street clear. There are no tenants."),
		TEXT("Depth of shaft: not returned. We dropped the lamp nine days ago."),
	};

	static const FShot Shots2[] =
	{
		{ EScene::Intro, TEXT("The Capitol. Nobody has worked here in an age."), 5.0f, TEXT('S'), { 840.f, -1500.f, 560.f }, { 840.f, -1200.f, 300.f }, TEXT('S'), { 900.f, 1500.f, 60.f }, { 1000.f, 1500.f, 90.f } },
		{ EScene::Intro, TEXT("Something is asleep in the side rooms."), 4.5f, TEXT('s'), { -330.f, 300.f, 230.f }, { -260.f, 240.f, 150.f }, TEXT('s'), { 0.f, 0.f, 40.f }, { 0.f, 0.f, 50.f } },
	};

	static const FPerson People2[] =
	{
		{ TEXT("Something sleeps in the side rooms. Step softly."), TEXT("GENE: ABSENT") },
		{ TEXT("The shelves go on for days. My mother was born in the third row."), TEXT("GENE: ABSENT") },
		{ TEXT("When a wall moves, count to forty. Then it moves back."), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records2[] =
	{
		TEXT("Index of indexes. Missing."),
		TEXT("Do not wake the staff."),
		TEXT("Wall schedule: every forty seconds. Complaints: none received."),
		TEXT("Lane four is watched. So is lane five."),
		TEXT("All records below this level have been filed downward."),
	};

	static const FShot Shots3[] =
	{
		{ EScene::Intro, TEXT("Light, a long way off. Then voices."), 5.5f, TEXT('S'), { 1300.f, -2300.f, 1000.f }, { 1700.f, -1700.f, 700.f }, TEXT('S'), { 3000.f, 100.f, 0.f }, { 3000.f, 100.f, 100.f } },
		{ EScene::Intro, TEXT("They fish current out of the old cables, and share it."), 5.5f, TEXT('n'), { -330.f, -250.f, 190.f }, { -200.f, -290.f, 120.f }, TEXT('n'), { 20.f, 60.f, 55.f }, { 20.f, 40.f, 50.f } },
	};

	static const FPerson People3[] =
	{
		{ TEXT("We fish for current here. Mind the cables."), TEXT("GENE: ABSENT") },
		{ TEXT("Our visitor has not eaten in days. She says she is fine."), TEXT("GENE: ABSENT") },
		{ TEXT("Stay as long as you like. I am staying too."), TEXT("GENE: READING REFUSED") },
		{ TEXT("We walked the long bridges to trade. Fewer came back each year."), TEXT("GENE: ABSENT") },
		{ TEXT("My daughter thinks the floor above is a story we made up."), TEXT("GENE: ABSENT") },
		{ TEXT("Listen for the hum. If it stops, stop with it."), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records3[] =
	{
		TEXT("Cable count: four hundred. Live: one."),
		TEXT("Here we shared a meal. Eleven of us."),
		TEXT("Do not fish alone."),
		TEXT("The gate opened for my brother. It has not opened since."),
		TEXT("Left turn, left turn, home."),
	};

	static const FShot Shots4[] =
	{
		{ EScene::Intro, TEXT("The village lamps went out an hour ago."), 5.0f, TEXT('S'), { 840.f, -1400.f, 460.f }, { 860.f, -1000.f, 240.f }, TEXT('S'), { 1500.f, 900.f, 90.f }, { 1600.f, 900.f, 120.f } },
		{ EScene::Reveal, TEXT("It was wearing her face."), 4.5f, TEXT('X'), { -520.f, -150.f, 80.f }, { -300.f, -80.f, 170.f }, TEXT('X'), { 0.f, 0.f, 180.f }, { 0.f, 0.f, 212.f } },
		{ EScene::Reveal, TEXT("Take my notes. Go."), 4.5f, TEXT('p'), { -260.f, -240.f, 150.f }, { -210.f, -190.f, 70.f }, TEXT('p'), { 0.f, 0.f, 30.f }, { 0.f, 0.f, 20.f } },
	};

	static const FPerson People4[] =
	{
		{ TEXT("Our visitor left before the lamps went out."), TEXT("GENE: ABSENT") },
		{ TEXT("Something came through and did not touch us. It was counting."), TEXT("GENE: ABSENT") },
		{ TEXT("Do not sleep after this door. Rest, but do not sleep."), TEXT("GENE: ABSENT") },
		{ TEXT("It passed here twice. It walks around us. It always walks around us."), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records4[] =
	{
		TEXT("Quiet hours are all hours."),
		TEXT("Shelf empty. Shelf empty. Shelf empty."),
		TEXT("I marked every corner. The marks are gone."),
		TEXT("It does not run. That is how you know it."),
		TEXT("If found, please return me to the village."),
	};

	static const FShot Shots5[] =
	{
		{ EScene::Intro, TEXT("She died. The City kept what it could use."), 5.5f, TEXT('S'), { 300.f, 420.f, 60.f }, { 270.f, 330.f, 120.f }, TEXT('S'), { 0.f, 130.f, 120.f }, { 0.f, 130.f, 150.f } },
		{ EScene::Intro, TEXT("Now she walks like one of them."), 4.5f, TEXT('S'), { 520.f, 60.f, 150.f }, { 430.f, 60.f, 160.f }, TEXT('S'), { 0.f, 65.f, 140.f }, { 0.f, 65.f, 145.f } },
	};

	static const FPerson People5[] =
	{
		{ TEXT("That thing beside you. It nodded at me."), TEXT("GENE: ABSENT") },
		{ TEXT("She stood at the door all night and faced outward."), TEXT("GENE: ABSENT") },
		{ TEXT("You bleed the right colour. Sit down a while."), TEXT("GENE: ABSENT") },
		{ TEXT("Two of them fought in the street. One had her voice."), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records5[] =
	{
		TEXT("This shaft was a tower, until it was finished upside down."),
		TEXT("Growth on column six. Growth on column seven."),
		TEXT("Unit retired. Unit restored. Unit retired."),
		TEXT("The span holds one. It has always held one."),
		TEXT("Address unknown. Street unknown. Send anyway."),
		TEXT("The gate remembers the shape of a hand."),
	};

	static const FShot Shots6[] =
	{
		{ EScene::Intro, TEXT("The child has never seen an outside."), 4.5f, TEXT('C'), { -330.f, -330.f, 130.f }, { -270.f, -250.f, 80.f }, TEXT('C'), { 0.f, 0.f, 50.f }, { 0.f, 0.f, 55.f } },
		{ EScene::Intro, TEXT("Nobody has."), 4.0f, TEXT('E'), { -2700.f, 1900.f, 1100.f }, { -2300.f, 1700.f, 900.f }, TEXT('E'), { -600.f, 0.f, 0.f }, { -300.f, 0.f, 0.f } },
		{ EScene::End, TEXT("There is nothing past this. Only air."), 6.0f, TEXT('E'), { -420.f, 260.f, 150.f }, { -900.f, 420.f, 330.f }, TEXT('E'), { 500.f, 0.f, 150.f }, { 600.f, 0.f, 200.f } },
		{ EScene::End, TEXT(""), 5.0f, TEXT('E'), { -1500.f, -900.f, 300.f }, { -3200.f, -1500.f, 1200.f }, TEXT('E'), { 0.f, 0.f, 100.f }, { 0.f, 0.f, 0.f } },
	};

	static const FPerson People6[] =
	{
		{ TEXT("The air changes past the last wall. I have felt it."), TEXT("GENE: ABSENT") },
		{ TEXT("A child. I had forgotten the size of them."), TEXT("GENE: ABSENT") },
		{ TEXT("They pass at the same time every day. We set our meals by it."), TEXT("GENE: ABSENT") },
		{ TEXT("Past the last shaft the walls are thin. You can hear nothing through them."), TEXT("GENE: ABSENT") },
		{ TEXT("Nobody has walked past here in that direction. Not once."), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records6[] =
	{
		TEXT("Nearest exit: see next sign."),
		TEXT("Construction ends here. Construction ended here. Construction ends further on."),
		TEXT("The air is moving. Write that down."),
		TEXT("The City looked into this shaft and stopped building."),
		TEXT("Last bridge. Whoever built it did not come back to say why."),
	};

	static const FShot Shots7[] =
	{
		{ EScene::Intro, TEXT("The child asked who tells the builders when to stop."), 5.5f, TEXT('S'), { -1600.f, 2600.f, 1500.f }, { -1200.f, 2200.f, 900.f }, TEXT('S'), { 900.f, 0.f, -200.f }, { 700.f, 0.f, 0.f } },
		{ EScene::Intro, TEXT("Whatever it is, it is below."), 5.0f, TEXT('E'), { -5200.f, -3000.f, 2600.f }, { -4200.f, -2600.f, 1700.f }, TEXT('E'), { 0.f, 0.f, -900.f }, { 0.f, 0.f, -300.f } },
		{ EScene::Intro, TEXT(""), 3.5f, TEXT('p'), { -420.f, -300.f, 120.f }, { -330.f, -220.f, 90.f }, TEXT('p'), { 0.f, 0.f, 60.f }, { 0.f, 0.f, 60.f } },
	};
	static const FPerson People7[] =
	{
		{ TEXT("Wait for it to breathe in. Then walk."), TEXT("GENE: ABSENT") },
		{ TEXT("Lie flat when the metal sings. I had a brother who stood."), TEXT("GENE: ABSENT") },
		{ TEXT("Tie yourself to something when the wind stops. It is only breathing in."), TEXT("GENE: ABSENT") },
		{ TEXT("We hang our washing on this side. Nobody hunts washing."), TEXT("GENE: ABSENT") },
		{ TEXT("The rope was my mother's. It has never touched the bottom."), TEXT("GENE: ABSENT") },
		{ TEXT("Leave the little one with us. There is a sky here, of a kind."), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records7[] =
	{
		TEXT("Outer face, level unknown. Secure all loose tools. Secure all loose staff."),
		TEXT("Wind load exceeds design. Design has been adjusted. Wind has not."),
		TEXT("Rope store. No rope."),
		TEXT("We painted a line to see how far the wall sways. We cannot see the line."),
		TEXT("Do not look for the ground. It has been looked for."),
		TEXT("A bird was reported here. The report was not believed."),
	};

	static const FShot Shots8[] =
	{
		{ EScene::Intro, TEXT("Everything the City sheds runs down to here."), 5.0f, TEXT('S'), { 3200.f, -3600.f, 2200.f }, { 3000.f, -2600.f, 1300.f }, TEXT('S'), { 1800.f, 0.f, 0.f }, { 1500.f, 0.f, 100.f } },
		{ EScene::Intro, TEXT("Someone still keeps a lamp."), 4.5f, TEXT('C'), { -560.f, -420.f, 170.f }, { -300.f, -260.f, 110.f }, TEXT('C'), { 0.f, 0.f, 70.f }, { 0.f, 0.f, 80.f } },
	};
	static const FPerson People8[] =
	{
		{ TEXT("Low water, you walk. High water, you hide in it."), TEXT("GENE: ABSENT") },
		{ TEXT("We move up a floor each year. The water is patient."), TEXT("GENE: ABSENT") },
		{ TEXT("There is a pump under us. We keep it company."), TEXT("GENE: ABSENT") },
		{ TEXT("I have counted the tides. They are getting closer together."), TEXT("GENE: ABSENT") },
		{ TEXT("The heat comes from under us. Where do you think the water goes?"), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records8[] =
	{
		TEXT("Sluice nine opens on the hour. There are no hours."),
		TEXT("Intake clear. Intake clear. Intake clear. Intake occupied."),
		TEXT("Swimming is not an authorised method of transit."),
		TEXT("The pumps were built to empty the lower city. The lower city was built afterwards."),
		TEXT("High mark. The scratch above it is higher. So is the next one."),
		TEXT("Water quality: grey."),
	};

	static const FShot Shots9[] =
	{
		{ EScene::Intro, TEXT("The keeper will not cross the heat. You go on alone."), 5.0f, TEXT('S'), { 2600.f, 2400.f, 1400.f }, { 2300.f, 1700.f, 800.f }, TEXT('S'), { 1300.f, 0.f, 0.f }, { 1300.f, 0.f, 80.f } },
		{ EScene::Intro, TEXT("Steam covers a footstep. It covers everything."), 5.0f, TEXT('v'), { -1500.f, 1900.f, 900.f }, { -1100.f, 1500.f, 520.f }, TEXT('v'), { 0.f, 3000.f, 60.f }, { 0.f, 2600.f, 120.f } },
	};
	static const FPerson People9[] =
	{
		{ TEXT("It roars, you run. It stops, you stop."), TEXT("GENE: ABSENT") },
		{ TEXT("They walk through the fire. It was made for them, not for us."), TEXT("GENE: ABSENT") },
		{ TEXT("We bake bread on the far wall. It never goes cold."), TEXT("GENE: ABSENT") },
		{ TEXT("My mother said the builders were small once. She held one."), TEXT("GENE: ABSENT") },
		{ TEXT("Past here the lights are not reliable. Neither is anything else."), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records9[] =
	{
		TEXT("Unit complete. Unit complete. Unit complete."),
		TEXT("Safety notice. This notice has melted."),
		TEXT("Order received: one wall. Order received: one wall. Order received: one wall."),
		TEXT("Who placed the first order? Query rejected. No first order found."),
		TEXT("Shift ends when the wall is finished."),
		TEXT("Casting nine billion and four. Slight flaw. Released."),
	};

	static const FShot Shots10[] =
	{
		{ EScene::Intro, TEXT("The keeper found another way around, and is waiting."), 5.0f, TEXT('S'), { -300.f, 900.f, 420.f }, { 200.f, 700.f, 260.f }, TEXT('S'), { 600.f, 0.f, 60.f }, { 600.f, 0.f, 80.f } },
		{ EScene::Intro, TEXT("When the lamps die, they stop looking. They start to listen."), 5.5f, TEXT('S'), { 5200.f, -2600.f, 1900.f }, { 4600.f, -2200.f, 1300.f }, TEXT('S'), { 2600.f, 0.f, 0.f }, { 2400.f, 0.f, 100.f } },
	};
	static const FPerson People10[] =
	{
		{ TEXT("Sit. It always comes back. It has always come back."), TEXT("GENE: ABSENT") },
		{ TEXT("I walk in the dark parts. I hide in the bright ones. Do the opposite."), TEXT("GENE: ABSENT") },
		{ TEXT("Keep your eyes shut a minute. The dark gets smaller."), TEXT("GENE: ABSENT") },
		{ TEXT("I drew the lamps on the wall, so I would remember where they were."), TEXT("GENE: ABSENT") },
		{ TEXT("Trains, we called them. I do not know what they were."), TEXT("GENE: ABSENT") },
		{ TEXT("Below us they pulled out everything that makes a noise."), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records10[] =
	{
		TEXT("Next departure: delayed. Next departure: delayed. Next departure: never."),
		TEXT("Lamp budget transferred to walls."),
		TEXT("Passengers are reminded that they were here."),
		TEXT("If the lights fail, stay where you are. If they return, do not be where you were."),
		TEXT("Platform length extended again. Nobody is waiting that far down."),
		TEXT("Power is drawn from below. Below has asked for it back."),
	};

	static const FShot Shots11[] =
	{
		{ EScene::Intro, TEXT("One is quieter than two. The keeper stays behind."), 5.0f, TEXT('S'), { 1700.f, -1500.f, 700.f }, { 1500.f, -900.f, 420.f }, TEXT('S'), { 800.f, 0.f, 60.f }, { 800.f, 0.f, 80.f } },
		{ EScene::Intro, TEXT("It cannot see. It does not need to."), 5.5f, TEXT('e'), { -900.f, 700.f, 120.f }, { -520.f, 380.f, 150.f }, TEXT('e'), { 0.f, 0.f, 210.f }, { 0.f, 0.f, 235.f } },
	};
	static const FPerson People11[] =
	{
		{ TEXT("Whisper."), TEXT("GENE: ABSENT") },
		{ TEXT("Take small steps. Then stop. Then small steps."), TEXT("GENE: ABSENT") },
		{ TEXT("We talk with our hands here. You can whisper, once."), TEXT("GENE: ABSENT") },
		{ TEXT("I dropped a cup here once. We were nine then."), TEXT("GENE: ABSENT") },
		{ TEXT("The switch room is under this. I have heard it think."), TEXT("GENE: ABSENT") },
	};
	static const TCHAR* const Records11[] =
	{
		TEXT("Quiet, please. Quiet, please. Quiet."),
		TEXT("Footfall per hour: one. Investigating."),
		TEXT("This hall was built so that a word said here could be heard by every builder."),
		TEXT("No word has been said here for a very long time."),
		TEXT("They were given ears so that they could take orders. Then the orders stopped."),
		TEXT("Remove your shoes. Remove your breath."),
	};

	static const FShot Shots12[] =
	{
		{ EScene::Intro, TEXT("This is the room that says build."), 5.0f, TEXT('S'), { 3600.f, -3300.f, 2400.f }, { 3400.f, -2500.f, 1500.f }, TEXT('S'), { 1800.f, 0.f, 0.f }, { 1700.f, 0.f, 100.f } },
		{ EScene::Intro, TEXT("Nobody has ever told it to stop."), 5.0f, TEXT('k'), { -420.f, 520.f, 260.f }, { -300.f, 320.f, 190.f }, TEXT('k'), { 0.f, 0.f, 110.f }, { 0.f, 0.f, 120.f } },
		{ EScene::Reveal, TEXT("The City has noticed."), 4.5f, TEXT('X'), { 1100.f, 520.f, 120.f }, { 700.f, 320.f, 150.f }, TEXT('X'), { 0.f, 0.f, 190.f }, { 0.f, 0.f, 200.f } },
		{ EScene::End, TEXT("The builders stop. For the first time, the City is quiet."), 7.0f, TEXT('E'), { -700.f, 520.f, 170.f }, { -1500.f, 900.f, 460.f }, TEXT('E'), { 900.f, 0.f, 200.f }, { 900.f, 0.f, 260.f } },
		{ EScene::End, TEXT("The keeper puts out the lantern, to see what dark is like."), 6.0f, TEXT('p'), { -420.f, -330.f, 150.f }, { -330.f, -250.f, 120.f }, TEXT('p'), { 0.f, 0.f, 110.f }, { 0.f, 0.f, 115.f } },
		{ EScene::End, TEXT(""), 5.5f, TEXT('E'), { -2600.f, -2200.f, 900.f }, { -6200.f, -4200.f, 3600.f }, TEXT('E'), { 0.f, 0.f, 0.f }, { 0.f, 0.f, -400.f } },
	};
	static const FPerson People12[] =
	{
		{ TEXT("You want it to stop? Then what would we lean on?"), TEXT("GENE: ABSENT") },
		{ TEXT("It is not cruel. It was only never answered."), TEXT("GENE: ABSENT") },
		{ TEXT("Three doors. Every switch above a door feeds it."), TEXT("GENE: ABSENT") },
		{ TEXT("They were quiet today. As if they knew who was coming."), TEXT("GENE: ABSENT") },
		{ TEXT("I threw one, when I was young. I threw it back."), TEXT("GENE: ABSENT") },
		{ TEXT("Go on. Somebody has to say it."), TEXT("GENE: PRESENT. AUTHORITY ACCEPTED.") },
	};
	static const TCHAR* const Records12[] =
	{
		TEXT("Instruction one: build. Instruction two: see instruction one."),
		TEXT("Awaiting operator. Awaiting operator. Awaiting operator."),
		TEXT("A human hand is required. Substitutes have been tried."),
		TEXT("In the event of completion, notify"),
		TEXT("The Safeguard protects the instruction. The instruction does not mention people."),
		TEXT("Stop is a valid command. It has not been received."),
		TEXT("If you are reading this, please say when."),
	};

	static const FAct All[] =
	{
		{ TEXT("The Wanderer"), TEXT("Find a human who still carries the gene."), TEXT("A trace. Somewhere above."), Map1, UE_ARRAY_COUNT(Map1), People1, UE_ARRAY_COUNT(People1), Records1, UE_ARRAY_COUNT(Records1),
			EPartner::None, false, false, true, TEXT(""), Shots1, UE_ARRAY_COUNT(Shots1),
			{ TEXT("Concrete"), 1.f, 1.f, 1.f, 1.f, 0.42f, TEXT("pipes rubble sign fan") } },
		{ TEXT("The Capitol"), TEXT("Someone here can read the trace."), TEXT("She walks behind you now."), Map2, UE_ARRAY_COUNT(Map2), People2, UE_ARRAY_COUNT(People2), Records2, UE_ARRAY_COUNT(Records2),
			EPartner::Scientist, false, false, false, TEXT("I can read it. I can open doors too. Do not run ahead of me."), Shots2, UE_ARRAY_COUNT(Shots2),
			{ TEXT("Panel"), 1.15f, 0.9f, 1.1f, 1.15f, 0.24f, TEXT("desk cabinet chair sign") } },
		{ TEXT("The Electro-Fishers"), TEXT("People live here. It has been a long time."), TEXT("The village lamps go out behind you."), Map3, UE_ARRAY_COUNT(Map3), People3, UE_ARRAY_COUNT(People3), Records3, UE_ARRAY_COUNT(Records3),
			EPartner::Scientist, true, false, false, TEXT("Voices. Real ones."), Shots3, UE_ARRAY_COUNT(Shots3),
			{ TEXT("Plate"), 0.85f, 1.1f, 0.95f, 1.f, 0.62f, TEXT("crate net pipes machine") } },
		{ TEXT("The Safeguard Revealed"), TEXT("The visitor from the village is following."), TEXT("You carry what is left of her work."), Map4, UE_ARRAY_COUNT(Map4), People4, UE_ARRAY_COUNT(People4), Records4, UE_ARRAY_COUNT(Records4),
			EPartner::Scientist, true, true, false, TEXT("I know that walk. Keep moving."), Shots4, UE_ARRAY_COUNT(Shots4),
			{ TEXT("Concrete"), 0.42f, 1.35f, 0.6f, 0.72f, 0.5f, TEXT("rubble pipes sign fan") } },
		{ TEXT("Transformation"), TEXT("She came back as one of them."), TEXT("She stops at the last door. She cannot cross it."), Map5, UE_ARRAY_COUNT(Map5), People5, UE_ARRAY_COUNT(People5), Records5, UE_ARRAY_COUNT(Records5),
			EPartner::Guardian, true, false, false, TEXT("I remember you. Mostly."), Shots5, UE_ARRAY_COUNT(Shots5),
			{ TEXT("Growth"), 0.68f, 1.15f, 0.8f, 0.9f, 0.52f, TEXT("growth growth pipes machine") } },
		{ TEXT("The Edge"), TEXT("Take the child to the edge of the City."), TEXT("The child breathes in. The City continues."), Map6, UE_ARRAY_COUNT(Map6), People6, UE_ARRAY_COUNT(People6), Records6, UE_ARRAY_COUNT(Records6),
			EPartner::Child, false, false, false, TEXT("Is it far?"), Shots6, UE_ARRAY_COUNT(Shots6),
			{ TEXT("Concrete"), 1.75f, 1.1f, 1.35f, 1.4f, 0.3f, TEXT("rubble sign crate fan") } },
		{ TEXT("Downdraft"), TEXT("There is a way down the outside. Take it before the wind does."), TEXT("The child stays where there is a sky."), Map7, UE_ARRAY_COUNT(Map7), People7, UE_ARRAY_COUNT(People7), Records7, UE_ARRAY_COUNT(Records7),
			EPartner::Child, true, false, false, TEXT("It goes down. Can we?"), Shots7, UE_ARRAY_COUNT(Shots7),
			{ TEXT("Plate"), 1.9f, 1.25f, 1.15f, 1.3f, 0.22f, TEXT("pipes sign fan rubble") }, EHazard::Wind },
		{ TEXT("The Flooded Works"), TEXT("The water comes and goes. Learn when."), TEXT("The water closes behind you. The lantern stays lit."), Map8, UE_ARRAY_COUNT(Map8), People8, UE_ARRAY_COUNT(People8), Records8, UE_ARRAY_COUNT(Records8),
			EPartner::Keeper, false, false, false, TEXT("I light the lamps. Nobody asked me to. I will walk with you."), Shots8, UE_ARRAY_COUNT(Shots8),
			{ TEXT("Panel"), 0.75f, 1.2f, 0.9f, 0.8f, 0.95f, TEXT("tank pipes tank crate machine") }, EHazard::Tide },
		{ TEXT("The Foundry"), TEXT("The builders are made here. The floor breathes."), TEXT("Behind you another one is born, and walks away to work."), Map9, UE_ARRAY_COUNT(Map9), People9, UE_ARRAY_COUNT(People9), Records9, UE_ARRAY_COUNT(Records9),
			EPartner::None, false, false, false, TEXT(""), Shots9, UE_ARRAY_COUNT(Shots9),
			{ TEXT("Plate"), 1.05f, 1.45f, 1.2f, 0.7f, 0.18f, TEXT("ingots machine ingots pipes") }, EHazard::None },
		{ TEXT("Blackout"), TEXT("The power below is failing. So are the lamps."), TEXT("One lantern, and a door that does not hum."), Map10, UE_ARRAY_COUNT(Map10), People10, UE_ARRAY_COUNT(People10), Records10, UE_ARRAY_COUNT(Records10),
			EPartner::Keeper, true, false, false, TEXT("They cannot see you either. Remember that."), Shots10, UE_ARRAY_COUNT(Shots10),
			{ TEXT("Concrete"), 0.55f, 1.2f, 1.0f, 0.8f, 0.4f, TEXT("bench bench sign rubble") }, EHazard::Dark },
		{ TEXT("The Listening Floor"), TEXT("They have no eyes here. Walk softly."), TEXT("Not one step was counted."), Map11, UE_ARRAY_COUNT(Map11), People11, UE_ARRAY_COUNT(People11), Records11, UE_ARRAY_COUNT(Records11),
			EPartner::None, false, false, false, TEXT(""), Shots11, UE_ARRAY_COUNT(Shots11),
			{ TEXT("Growth"), 0.5f, 1.3f, 0.75f, 1.05f, 0.35f, TEXT("ears growth ears cabinet") }, EHazard::None },
		{ TEXT("The Last Switch"), TEXT("Every order starts here. Throw the switches."), TEXT("Then, far off, one hammer. Then two."), Map12, UE_ARRAY_COUNT(Map12), People12, UE_ARRAY_COUNT(People12), Records12, UE_ARRAY_COUNT(Records12),
			EPartner::Keeper, true, false, false, TEXT("I never knew who I was lighting them for."), Shots12, UE_ARRAY_COUNT(Shots12),
			{ TEXT("Panel"), 1.2f, 1.0f, 1.25f, 1.25f, 0.5f, TEXT("console console machine pipes") }, EHazard::None },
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
		TEXT("#Made with"), TEXT("Unreal Engine"), TEXT("Blender"), TEXT("three.js"), TEXT("eSpeak NG"), TEXT("Photoscans from Poly Haven (polyhaven.com)"),
		TEXT("Body shapes from MakeHuman (makehumancommunity.org)"), TEXT("Motion capture from mocap.cs.cmu.edu,"), TEXT("made with funding from NSF EIA-0196217"), TEXT("BVH conversion by Bruce Hahne"), TEXT(""),
		TEXT("#Film and figures"), TEXT("The Last Lamp, an original short story"), TEXT("Its people and machines are the project's own designs"), TEXT(""),
		TEXT("Code, models, music and placeholder voices"), TEXT("made with help from Claude, an AI by Anthropic"), TEXT(""),
		TEXT("Thank you for walking."),
	};
	static constexpr int32 CreditCount = UE_ARRAY_COUNT(Credits);
}
