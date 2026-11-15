#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "PlayerSettingsSave.generated.h"

/**
 *  What the player sets in the Settings screen that is not a key: the mouse. UControlsSubsystem holds the one live copy and writes it
 *  to the "Settings" slot. It is apart from the progress save on purpose: a new game (pb.ResetProgress) must not change how the
 *  player likes their mouse. The keys have their own file, written by Enhanced Input.
 */
UCLASS()
class UPlayerSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:

	/** Mouse sensitivity slider, 0 to 1 (ControlsRules::LookScale turns it into a factor). 0.5 is the feel the game had before the setting existed. */
	UPROPERTY(SaveGame)
	float MouseSensitivity = 0.5f;

	/** Moving the mouse up looks down. */
	UPROPERTY(SaveGame)
	bool bInvertLook = false;
};
