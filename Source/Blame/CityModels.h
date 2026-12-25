// Made by Tools/export_web.py from the BODIES list in Tools/Blender/make_models.py. Edit that, not this file.
#pragma once
#include "CoreMinimal.h"

namespace CityModels
{
	enum class EJoint : uint8 { Pelvis, Spine, Head, Coat, Upperarm, Forearm, Thigh, Shin };

	/** Surface: c cloth, s skin, m metal, d dark. */
	struct FWorn { const TCHAR* Body; EJoint Joint; const TCHAR* Mesh; TCHAR Surface; };

	static const FWorn Worn[] =
	{
		{ TEXT("wanderer"), EJoint::Upperarm, TEXT("upperarm"), TEXT('c') },
		{ TEXT("wanderer"), EJoint::Forearm, TEXT("forearm"), TEXT('c') },
		{ TEXT("wanderer"), EJoint::Forearm, TEXT("hand"), TEXT('s') },
		{ TEXT("wanderer"), EJoint::Thigh, TEXT("thigh"), TEXT('c') },
		{ TEXT("wanderer"), EJoint::Shin, TEXT("shin"), TEXT('c') },
		{ TEXT("wanderer"), EJoint::Pelvis, TEXT("pelvis"), TEXT('c') },
		{ TEXT("wanderer"), EJoint::Pelvis, TEXT("belt"), TEXT('m') },
		{ TEXT("wanderer"), EJoint::Spine, TEXT("torso"), TEXT('c') },
		{ TEXT("wanderer"), EJoint::Spine, TEXT("pack"), TEXT('m') },
		{ TEXT("wanderer"), EJoint::Head, TEXT("face"), TEXT('s') },
		{ TEXT("wanderer"), EJoint::Head, TEXT("hood"), TEXT('c') },
		{ TEXT("wanderer"), EJoint::Head, TEXT("scarf"), TEXT('c') },
		{ TEXT("wanderer"), EJoint::Coat, TEXT("coat_long"), TEXT('c') },
		{ TEXT("survivor"), EJoint::Upperarm, TEXT("upperarm"), TEXT('c') },
		{ TEXT("survivor"), EJoint::Forearm, TEXT("forearm"), TEXT('c') },
		{ TEXT("survivor"), EJoint::Forearm, TEXT("hand"), TEXT('s') },
		{ TEXT("survivor"), EJoint::Thigh, TEXT("thigh"), TEXT('c') },
		{ TEXT("survivor"), EJoint::Shin, TEXT("shin"), TEXT('c') },
		{ TEXT("survivor"), EJoint::Pelvis, TEXT("pelvis"), TEXT('c') },
		{ TEXT("survivor"), EJoint::Spine, TEXT("torso_shawl"), TEXT('c') },
		{ TEXT("survivor"), EJoint::Head, TEXT("face"), TEXT('s') },
		{ TEXT("survivor"), EJoint::Head, TEXT("hood"), TEXT('c') },
		{ TEXT("survivor"), EJoint::Coat, TEXT("coat_short"), TEXT('c') },
		{ TEXT("scientist"), EJoint::Upperarm, TEXT("upperarm"), TEXT('c') },
		{ TEXT("scientist"), EJoint::Forearm, TEXT("forearm"), TEXT('c') },
		{ TEXT("scientist"), EJoint::Forearm, TEXT("hand"), TEXT('s') },
		{ TEXT("scientist"), EJoint::Thigh, TEXT("thigh"), TEXT('c') },
		{ TEXT("scientist"), EJoint::Shin, TEXT("shin"), TEXT('c') },
		{ TEXT("scientist"), EJoint::Pelvis, TEXT("pelvis"), TEXT('c') },
		{ TEXT("scientist"), EJoint::Pelvis, TEXT("belt"), TEXT('m') },
		{ TEXT("scientist"), EJoint::Spine, TEXT("torso"), TEXT('c') },
		{ TEXT("scientist"), EJoint::Head, TEXT("face"), TEXT('s') },
		{ TEXT("scientist"), EJoint::Head, TEXT("hair_tied"), TEXT('d') },
		{ TEXT("scientist"), EJoint::Coat, TEXT("coat_long"), TEXT('c') },
		{ TEXT("child"), EJoint::Upperarm, TEXT("upperarm"), TEXT('c') },
		{ TEXT("child"), EJoint::Forearm, TEXT("forearm"), TEXT('c') },
		{ TEXT("child"), EJoint::Forearm, TEXT("hand"), TEXT('s') },
		{ TEXT("child"), EJoint::Thigh, TEXT("thigh"), TEXT('c') },
		{ TEXT("child"), EJoint::Shin, TEXT("shin"), TEXT('c') },
		{ TEXT("child"), EJoint::Pelvis, TEXT("pelvis"), TEXT('c') },
		{ TEXT("child"), EJoint::Spine, TEXT("torso_poncho"), TEXT('c') },
		{ TEXT("child"), EJoint::Head, TEXT("face"), TEXT('s') },
		{ TEXT("child"), EJoint::Head, TEXT("hair_short"), TEXT('d') },
		{ TEXT("guardian"), EJoint::Upperarm, TEXT("upperarm_thin"), TEXT('d') },
		{ TEXT("guardian"), EJoint::Forearm, TEXT("forearm_plate"), TEXT('m') },
		{ TEXT("guardian"), EJoint::Forearm, TEXT("hand_long"), TEXT('d') },
		{ TEXT("guardian"), EJoint::Thigh, TEXT("thigh_plate"), TEXT('m') },
		{ TEXT("guardian"), EJoint::Shin, TEXT("shin_plate"), TEXT('m') },
		{ TEXT("guardian"), EJoint::Pelvis, TEXT("pelvis_thin"), TEXT('d') },
		{ TEXT("guardian"), EJoint::Spine, TEXT("torso_thin"), TEXT('d') },
		{ TEXT("guardian"), EJoint::Spine, TEXT("plates"), TEXT('m') },
		{ TEXT("guardian"), EJoint::Head, TEXT("mask_calm"), TEXT('m') },
		{ TEXT("guardian"), EJoint::Head, TEXT("mask_slit"), TEXT('d') },
		{ TEXT("guardian"), EJoint::Coat, TEXT("coat_short"), TEXT('c') },
		{ TEXT("hunter"), EJoint::Upperarm, TEXT("upperarm_thin"), TEXT('d') },
		{ TEXT("hunter"), EJoint::Forearm, TEXT("forearm_plate"), TEXT('m') },
		{ TEXT("hunter"), EJoint::Forearm, TEXT("hand_long"), TEXT('d') },
		{ TEXT("hunter"), EJoint::Thigh, TEXT("thigh_plate"), TEXT('m') },
		{ TEXT("hunter"), EJoint::Shin, TEXT("shin_plate"), TEXT('m') },
		{ TEXT("hunter"), EJoint::Pelvis, TEXT("pelvis_thin"), TEXT('d') },
		{ TEXT("hunter"), EJoint::Spine, TEXT("torso_thin"), TEXT('d') },
		{ TEXT("hunter"), EJoint::Spine, TEXT("plates_spined"), TEXT('m') },
		{ TEXT("hunter"), EJoint::Head, TEXT("mask_long"), TEXT('m') },
	};
}
