#include "Survivor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ASurvivor::ASurvivor()
{
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> Sphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	// Placeholder: someone sitting under a heavy cloth.
	struct FPart { const TCHAR* PartName; UStaticMesh* Shape; FVector At; FVector Size; };
	const FPart List[] =
	{
		{ TEXT("Cloth"), Cone.Object, FVector(0.f, 0.f, 50.f), FVector(85.f, 95.f, 100.f) },
		{ TEXT("Head"), Sphere.Object, FVector(8.f, 0.f, 88.f), FVector(22.f, 20.f, 26.f) },
		{ TEXT("Knees"), Sphere.Object, FVector(28.f, 0.f, 26.f), FVector(48.f, 56.f, 48.f) },
	};
	for (const FPart& Item : List)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Item.PartName);
		Part->SetupAttachment(RootComponent);
		Part->SetStaticMesh(Item.Shape);
		Part->SetRelativeLocation(Item.At);
		Part->SetRelativeScale3D(Item.Size / 100.f);
		Part->SetCollisionProfileName(TEXT("NoCollision"));
		Parts.Add(Part);
	}
}

void ASurvivor::BeginPlay()
{
	Super::BeginPlay();
	for (UStaticMeshComponent* Part : Parts)
	{
		if (UMaterialInstanceDynamic* Skin = Part->CreateDynamicMaterialInstance(0))
		{
			Skin->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.07f, 0.072f, 0.075f));
		}
	}
}
