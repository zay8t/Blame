// The controls a player can change. Defaults match Config/DefaultInput.ini.
#pragma once
#include "CoreMinimal.h"
#include "InputCoreTypes.h"

namespace CityKeys
{
	struct FControl
	{
		const TCHAR* Label;
		const TCHAR* Mapping;   // name in DefaultInput.ini
		float AxisScale;        // 0 for a button
		FKey Default;
	};

	enum EId : int32 { Forward, Back, Left, Right, Run, Sneak, Jump, Fire, Scan, Rest, Map, Pause, Throw, Ash, Count };

	inline const TArray<FControl>& All()
	{
		static const TArray<FControl> Controls =
		{
			{ TEXT("Forward"), TEXT("MoveForward"), 1.f, EKeys::W },
			{ TEXT("Back"), TEXT("MoveForward"), -1.f, EKeys::S },
			{ TEXT("Left"), TEXT("MoveRight"), -1.f, EKeys::A },
			{ TEXT("Right"), TEXT("MoveRight"), 1.f, EKeys::D },
			{ TEXT("Run (loud)"), TEXT("Sprint"), 0.f, EKeys::LeftShift },
			{ TEXT("Sneak (quiet)"), TEXT("Sneak"), 0.f, EKeys::C },
			{ TEXT("Jump"), TEXT("Jump"), 0.f, EKeys::SpaceBar },
			{ TEXT("Charge the emitter"), TEXT("Fire"), 0.f, EKeys::LeftMouseButton },
			{ TEXT("Scan a human"), TEXT("Scan"), 0.f, EKeys::Q },
			{ TEXT("Rest and save"), TEXT("Rest"), 0.f, EKeys::E },
			{ TEXT("Map"), TEXT("ShowMap"), 0.f, EKeys::Tab },
			{ TEXT("Pause"), TEXT("PauseGame"), 0.f, EKeys::P },
			// New controls go last, because saved keys are kept in this order.
			{ TEXT("Throw a bolt"), TEXT("Throw"), 0.f, EKeys::G },
			{ TEXT("Throw an ash flask"), TEXT("Ash"), 0.f, EKeys::H },
		};
		return Controls;
	}
}
