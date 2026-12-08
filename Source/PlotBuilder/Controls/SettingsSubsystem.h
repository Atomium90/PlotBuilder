#pragma once

#include "CoreMinimal.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Controls/SettingsRules.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "SettingsSubsystem.generated.h"

class UCameraComponent;
class UPlayerSettingsSave;
class USoundClass;
class USoundMix;

DECLARE_MULTICAST_DELEGATE(FOnSettingsChanged);

/**
 *  The Video and Audio settings of the game: reads them, edits them, applies them, writes them. The rules (ranges, the resolution
 *  list, the countdown, the counts) are SettingsRules; this class is the engine side of them, and the Settings screen only draws
 *  what it says.
 *
 *  It lives on the game instance, so the settings follow the player from map to map and the audio and the field of view are put
 *  back on every new world.
 *
 *  Video is edited then applied: SetEditedVideo changes nothing in the game, ApplyVideo does. A change of resolution or window mode
 *  opens the "Keep these display settings?" countdown and is undone when it runs out (or on Revert); the other changes apply at
 *  once. Audio applies as it is edited. Where each setting lives:
 *    - resolution, window mode, V-Sync, frame cap: the engine's GameUserSettings (its own file), set here and written on Keep;
 *    - field of view, volumes, sound in the background: UPlayerSettingsSave (the "Settings" slot), set on the camera, the audio device
 *      and the engine at every start and every new world, because the engine keeps none of them.
 */
UCLASS()
class USettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Save slot of the settings that are not keys (shared with the mouse settings of UControlsSubsystem). */
	static const FString SlotName;

	/** Content path of the sound class the effects play in. The project's sounds are set to it; without the asset, the effects volume does nothing. */
	static const TCHAR* EffectsSoundClassPath();

	/** On-screen message key of ShowOnScreen. */
	static constexpr int32 MessageKey = 7810;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** The subsystem of WorldContext's game instance, or nullptr. */
	static USettingsSubsystem* Get(const UObject* WorldContext);

	/** The one live copy of the "Settings" slot (never null once initialised). UControlsSubsystem reads the mouse from it. */
	UPlayerSettingsSave* GetSave() const { return Save; }

	/** Writes the slot. */
	void SaveSlot() const;

	// ----- Video -----

	/** What the game uses now (the last applied, kept values). */
	const SettingsRules::FVideoValues& GetAppliedVideo() const { return AppliedVideo; }

	/** What the page shows: the applied values with the changes not applied yet. */
	const SettingsRules::FVideoValues& GetEditedVideo() const { return EditedVideo; }

	/** What Reset puts back: the engine defaults of the project (the desktop resolution, borderless, no V-Sync, no cap, field of view 90). */
	SettingsRules::FVideoValues GetDefaultVideo() const;

	/** Changes the page's values, made valid, and applies nothing. Fires OnChanged. */
	void SetEditedVideo(const SettingsRules::FVideoValues& Values);

	/** The edited values go back to the defaults, not applied (the footer then counts them). */
	void ResetEditedVideo();

	/** Drops the edits: the page shows the applied values again. */
	void DiscardEditedVideo();

	/** "N changed": settings that differ from the defaults. */
	int32 CountVideoChanged() const;

	/** "N changes not applied": edited values that differ from the applied ones. */
	int32 CountVideoNotApplied() const;

	/**
	 *  Applies the edited values. A new resolution or window mode opens the countdown (the whole batch is undone if it runs out);
	 *  without one, everything applies and is written at once. Does nothing if a countdown is already open or nothing was edited.
	 */
	void ApplyVideo();

	/**
	 *  Puts the applied values in line with the window the game really has (mode and size of its viewport), which the stored
	 *  settings can disagree with: the game may start in a window while the file says borderless, and an exclusive fullscreen
	 *  that the screen cannot do at the asked size ends at the screen's own. Does nothing in the editor, while a card is open,
	 *  or when there is no game window yet. The page calls it when it opens.
	 */
	void SyncWithDisplay();

	/** The resolutions the dropdown shows for the current window mode, largest first (the engine's list, plus the current one). Borderless has the screen's own resolution alone. */
	TArray<FIntPoint> GetResolutionList() const;

	// ----- The "Keep these display settings?" card -----

	const SettingsRules::FKeepCountdown& GetKeepCountdown() const { return Keep; }

	/** What the game had before the change the card waits on, which Revert puts back. */
	const SettingsRules::FVideoValues& GetPreviousVideo() const { return PreviousVideo; }

	/** "Keep changes": the new display settings stay and are written. False when no card is open. */
	bool KeepDisplay();

	/** "Revert" (or Escape): the old display settings come back. False when no card is open. */
	bool RevertDisplay();

	/** Fired when the card opens or closes and every second while it counts down, so the text is set on an event and never in a Tick. */
	FOnSettingsChanged OnKeepChanged;

	// ----- Audio (applied as it is edited) -----

	const SettingsRules::FAudioValues& GetAudio() const { return Audio; }

	SettingsRules::FAudioValues GetDefaultAudio() const { return SettingsRules::FAudioValues(); }

	/** Applies the values at once. bSave false while a slider is dragged: the page saves once with SaveAudio when it lets go. */
	void SetAudio(const SettingsRules::FAudioValues& Values, bool bSave = true);

	/** Writes the audio values to the slot. */
	void SaveAudio() const;

	/** "N changed" for the Audio page. */
	int32 CountAudioChanged() const;

	/** The audio values go back to the defaults (applied and saved). */
	void ResetAudio();

	// ----- Game -----

	const SettingsRules::FGameValues& GetGame() const { return Game; }

	SettingsRules::FGameValues GetDefaultGame() const { return SettingsRules::FGameValues(); }

	/** Applies and writes the values at once (the controls card reads them when a map starts). */
	void SetGame(const SettingsRules::FGameValues& Values);

	/** "N changed" for the Game page. */
	int32 CountGameChanged() const;

	/** The values go back to the defaults (saved). Nothing of the progress is touched. */
	void ResetGame();

	// ----- Field of view -----

	/** Puts the applied field of view on a camera. The player calls it when it is created; ApplyVideo calls it on the player that exists. */
	void ApplyFieldOfView(UCameraComponent* Camera) const;

	// ----- Debug -----

	/** The values, the countdown and where each setting lives. For the log and the on-screen readout. */
	FString Describe() const;

	/** Prints Describe() on screen for Seconds (pb.Settings). */
	void ShowOnScreen(float Seconds) const;

	/** Fired once after every change of the values (edit, apply, reset, revert). */
	FOnSettingsChanged OnChanged;

private:

	static constexpr int32 UserIndex = 0;

	/** The real mode and size of the game window. False in the editor and before the window exists. */
	bool ReadDisplay(FIntPoint& OutSize, SettingsRules::EWindowChoice& OutWindow) const;

	/** Borderless always uses the resolution of the screen: the resolution of such values is that one. */
	void NormalizeDisplay(SettingsRules::FVideoValues& Values) const;

	/** What the engine says now: resolution, window mode, V-Sync and frame cap from GameUserSettings, the field of view from the slot. */
	SettingsRules::FVideoValues ReadVideoFromEngine() const;

	/** Puts the values on the engine (stores them in GameUserSettings, sets the console variable and the frame cap) and on the player's camera. bDisplay also applies the resolution and the window mode. */
	void PushVideoToEngine(const SettingsRules::FVideoValues& Values, bool bDisplay);

	/** Puts the audio values on the audio device, the effects class (in that world) and the focus rule. */
	void PushAudioToEngine(UWorld* World);

	/** The effects sound class, loaded once. Null when the asset does not exist (warned once). */
	USoundClass* GetEffectsClass();

	/** A new world has its actors: the audio is put back on its device. */
	void HandleActorsInitialized(const UWorld::FActorsInitializedParams& Params);

	bool HandleKeepTick(float DeltaTime);

	void StartKeepTicker();
	void StopKeepTicker();

	/** Writes the engine's file, and the slot. */
	void WriteVideo();

	UPROPERTY()
	TObjectPtr<UPlayerSettingsSave> Save;

	SettingsRules::FVideoValues AppliedVideo;
	SettingsRules::FVideoValues EditedVideo;

	/** What the game had before the change the card is waiting on. */
	SettingsRules::FVideoValues PreviousVideo;

	SettingsRules::FAudioValues Audio;
	SettingsRules::FGameValues Game;
	SettingsRules::FKeepCountdown Keep;

	/** The whole second last announced to OnKeepChanged. */
	int32 LastSecondsShown = 0;

	FTSTicker::FDelegateHandle KeepTickerHandle;
	FDelegateHandle WorldHandle;

	/** The mix that carries the effects volume, made in code (it has no asset), and the world it was pushed in. */
	UPROPERTY(Transient)
	TObjectPtr<USoundMix> EffectsMix;

	TWeakObjectPtr<UWorld> MixWorld;

	UPROPERTY(Transient)
	TObjectPtr<USoundClass> EffectsClass;

	bool bWarnedNoEffectsClass = false;
};
