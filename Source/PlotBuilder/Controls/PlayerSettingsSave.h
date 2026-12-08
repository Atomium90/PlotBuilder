#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "PlayerSettingsSave.generated.h"

/**
 *  What the player sets in the Settings screen that is not a key and that the engine does not keep itself: the mouse, the field of
 *  view, the volumes, the sound in the background and the controls reminder. USettingsSubsystem holds the one live copy and writes it to the "Settings" slot
 *  (UControlsSubsystem reads the mouse from the same object, so two writers never overwrite each other). The resolution, the window
 *  mode, V-Sync and the frame cap live in the engine's own GameUserSettings file. The slot is apart from the progress save on
 *  purpose: a new game (pb.ResetProgress) must not change how the player likes their mouse. The keys have their own file, written
 *  by Enhanced Input.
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

	/** Horizontal field of view of the player's camera, in degrees (SettingsRules::FieldOfViewMin to FieldOfViewMax). */
	UPROPERTY(SaveGame)
	int32 FieldOfView = 90;

	/** Master volume, in percent. */
	UPROPERTY(SaveGame)
	int32 MasterVolume = 100;

	/** Volume of the effects (impacts, collapses, tools), in percent. */
	UPROPERTY(SaveGame)
	int32 EffectsVolume = 100;

	/** The game goes silent when its window loses focus. On by default, like the engine. */
	UPROPERTY(SaveGame)
	bool bMuteInBackground = true;

	/** The controls card is open when a map starts. */
	UPROPERTY(SaveGame)
	bool bControlsReminder = true;
};
