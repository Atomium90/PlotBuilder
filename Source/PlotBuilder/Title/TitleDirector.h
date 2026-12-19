#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TitleDirector.generated.h"

class AHouseGenerator;
class AMissionGround;
class UCameraComponent;
class UTitleScreenWidget;

/**
 *  The director of the title screen's level (Lvl_Title, GDD §14): it builds a house from one of its seeds on the mission ground,
 *  turns a camera slowly around it and puts the title screen over the picture. The level has no player pawn (its game mode
 *  gives none): the view looks through this actor, and there is no belt, no building and nothing to break.
 *
 *  The house is built by the same generator and the same ground as a mission, so the title costs no content of its own.
 *  Each visit shows the next house of HouseSeeds. pb.TitleSeed rebuilds them from another seed, to pick the ones to keep.
 */
UCLASS()
class ATitleDirector : public AActor
{
	GENERATED_BODY()

public:

	ATitleDirector();

	virtual void Tick(float DeltaSeconds) override;

	/** The generator of the level. Empty = the first one found. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title")
	TObjectPtr<AHouseGenerator> Generator;

	/** The ground of the level. Empty = the first one found; a level without one just has no ground built. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title")
	TObjectPtr<AMissionGround> Ground;

	/** The houses of the title, one seed each, picked by hand: each visit shows the next one. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title")
	TArray<int32> HouseSeeds = { 1 };

	/** The screen put over the picture (WBP_TitleScreen). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title")
	TSubclassOf<UTitleScreenWidget> ScreenClass;

	/** How far from the middle of the house the camera turns, in cm, measured on the ground. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Camera", meta = (ClampMin = "100"))
	float OrbitRadius = 2200.f;

	/** Height of the camera above the middle of the house, in cm. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Camera")
	float OrbitHeight = 800.f;

	/** Degrees per second: 3.5 makes a full turn in a little over a minute and a half. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Camera")
	float OrbitSpeed = 3.5f;

	/** Where the turn starts, in degrees. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Camera")
	float StartAngle = 35.f;

	/** The camera aims this far to the left of the house, in cm, which puts the house to the right of the picture, clear of the menu. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Title|Camera")
	float AimLeftOffset = 500.f;

	/** Builds (or rebuilds) the ground and the house from Seed, and turns the camera around the new house. */
	void BuildScene(int32 Seed);

	/** The title director of this world, or nullptr: the level is not the title. */
	static ATitleDirector* Find(const UObject* WorldContext);

protected:

	virtual void BeginPlay() override;

private:

	/** Gives the view to this actor, puts the screen up and the mouse on it. A tick after BeginPlay, when the player controller is ready. */
	void ShowScreen();

	/** Puts the camera at CurrentAngle on its circle. */
	void PlaceCamera();

	UPROPERTY(VisibleAnywhere, Category = "Components")
	TObjectPtr<UCameraComponent> Camera;

	UPROPERTY(Transient)
	TObjectPtr<UTitleScreenWidget> Screen;

	/** The middle of the house, what the camera turns around. */
	FVector HouseCentre = FVector::ZeroVector;

	float CurrentAngle = 0.f;
};
