#include "Title/TitleDirector.h"
#include "Blueprint/WidgetBlueprintLibrary.h"
#include "Buildables/BuildablePiece.h"
#include "Camera/CameraComponent.h"
#include "Controls/TitleRules.h"
#include "Environment/MissionGround.h"
#include "Flow/GameFlowSubsystem.h"
#include "GameFramework/PlayerController.h"
#include "Generation/HouseGenerator.h"
#include "Kismet/GameplayStatics.h"
#include "PlotBuilder.h"
#include "TimerManager.h"
#include "UI/TitleScreenWidget.h"

ATitleDirector::ATitleDirector()
{
	PrimaryActorTick.bCanEverTick = true;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	RootComponent = Camera;
}

ATitleDirector* ATitleDirector::Find(const UObject* WorldContext)
{
	return Cast<ATitleDirector>(UGameplayStatics::GetActorOfClass(WorldContext, ATitleDirector::StaticClass()));
}

void ATitleDirector::BeginPlay()
{
	Super::BeginPlay();

	CurrentAngle = StartAngle;

	UGameFlowSubsystem* Flow = UGameFlowSubsystem::Get(this);
	BuildScene(TitleRules::SeedForVisit(HouseSeeds, Flow ? Flow->TakeTitleVisit() : 0));

	GetWorldTimerManager().SetTimerForNextTick(this, &ATitleDirector::ShowScreen);
}

void ATitleDirector::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	CurrentAngle = FMath::Fmod(CurrentAngle + OrbitSpeed * DeltaSeconds, 360.f);
	PlaceCamera();
}

void ATitleDirector::BuildScene(int32 Seed)
{
	// The ground first: the house and its furniture need something to stand on while they are placed.
	if (AMissionGround* Terrain = Ground ? Ground.Get() : AMissionGround::Find(this))
	{
		Terrain->Generate(Seed);
	}

	AHouseGenerator* House = Generator ? Generator.Get() : Cast<AHouseGenerator>(UGameplayStatics::GetActorOfClass(this, AHouseGenerator::StaticClass()));

	if (!House)
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("ATitleDirector: no AHouseGenerator in the level, the title has no house."));
		HouseCentre = GetActorLocation();
		return;
	}

	// The generator's result line is for the one building a level, not for the one looking at the title.
	House->bShowDebug = false;

	if (!House->GenerateValid(Seed))
	{
		UE_LOG(LogPlotBuilder, Error, TEXT("ATitleDirector: no house could be built from seed %d, not even the fallback."), Seed);
	}

	FBox Bounds(ForceInit);

	for (const TWeakObjectPtr<ABuildablePiece>& Piece : House->GetPieces())
	{
		if (Piece.IsValid())
		{
			Bounds += Piece->GetComponentsBoundingBox();
		}
	}

	HouseCentre = Bounds.IsValid ? Bounds.GetCenter() : House->GetActorLocation();

	UE_LOG(LogPlotBuilder, Log, TEXT("ATitleDirector: title house from seed %d (built from %d), %d pieces."), Seed, House->GetEffectiveSeed(), House->GetPieceCount());

	PlaceCamera();
}

void ATitleDirector::PlaceCamera()
{
	const FVector Outward = FRotator(0.f, CurrentAngle, 0.f).Vector();
	const FVector Location = HouseCentre + Outward * OrbitRadius + FVector(0.f, 0.f, OrbitHeight);

	// Aiming beside the house, to the camera's left, is what slides it to the right of the picture.
	const FRotator AtHouse = (HouseCentre - Location).Rotation();
	const FVector Left = -FRotationMatrix(AtHouse).GetScaledAxis(EAxis::Y);
	const FRotator Aim = (HouseCentre + Left * AimLeftOffset - Location).Rotation();

	SetActorLocationAndRotation(Location, Aim);
}

void ATitleDirector::ShowScreen()
{
	APlayerController* Controller = UGameplayStatics::GetPlayerController(this, 0);

	if (!Controller)
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("ATitleDirector: no player controller, no title screen."));
		return;
	}

	Controller->SetViewTarget(this);

	if (!ScreenClass)
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("ATitleDirector: ScreenClass is not set, the title has its picture and no menu."));
		return;
	}

	Screen = CreateWidget<UTitleScreenWidget>(Controller, ScreenClass);

	if (!Screen)
	{
		return;
	}

	Screen->AddToViewport();

	UWidgetBlueprintLibrary::SetInputMode_UIOnlyEx(Controller, Screen, EMouseLockMode::DoNotLock);
	Controller->bShowMouseCursor = true;

	Screen->FocusFirstEntry();
}
