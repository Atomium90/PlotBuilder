#include "Controls/SettingsSubsystem.h"
#include "Controls/PlayerSettingsSave.h"
#include "AudioDevice.h"
#include "AudioDeviceHandle.h"
#include "Camera/CameraComponent.h"
#include "Debug/DebugDisplay.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Misc/App.h"
#include "Player/PlayerCharacter.h"
#include "PlotBuilder.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Widgets/SWindow.h"

const FString USettingsSubsystem::SlotName = TEXT("Settings");

namespace
{
	EWindowMode::Type SettingsWindowToEngine(SettingsRules::EWindowChoice Choice)
	{
		switch (Choice)
		{
		case SettingsRules::EWindowChoice::Fullscreen:
			return EWindowMode::Fullscreen;

		case SettingsRules::EWindowChoice::Windowed:
			return EWindowMode::Windowed;

		default:
			return EWindowMode::WindowedFullscreen;
		}
	}

	SettingsRules::EWindowChoice SettingsWindowFromEngine(EWindowMode::Type Mode)
	{
		switch (Mode)
		{
		case EWindowMode::Fullscreen:
			return SettingsRules::EWindowChoice::Fullscreen;

		case EWindowMode::Windowed:
			return SettingsRules::EWindowChoice::Windowed;

		default:
			return SettingsRules::EWindowChoice::Borderless;
		}
	}

	const TCHAR* SettingsWindowText(SettingsRules::EWindowChoice Choice)
	{
		switch (Choice)
		{
		case SettingsRules::EWindowChoice::Fullscreen:
			return TEXT("fullscreen");

		case SettingsRules::EWindowChoice::Windowed:
			return TEXT("windowed");

		default:
			return TEXT("borderless");
		}
	}

	UGameUserSettings* SettingsEngineUserSettings()
	{
		return GEngine ? GEngine->GetGameUserSettings() : nullptr;
	}
}

const TCHAR* USettingsSubsystem::EffectsSoundClassPath()
{
	return TEXT("/Game/Audio/SC_Effects.SC_Effects");
}

void USettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
	{
		Save = Cast<UPlayerSettingsSave>(UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex));
	}

	if (!Save)
	{
		Save = Cast<UPlayerSettingsSave>(UGameplayStatics::CreateSaveGameObject(UPlayerSettingsSave::StaticClass()));
	}

	// A file written by hand or by an older version must not show a page out of range.
	Save->FieldOfView = SettingsRules::ClampFieldOfView(static_cast<float>(Save->FieldOfView));

	Audio = SettingsRules::Sanitized(SettingsRules::FAudioValues{ Save->MasterVolume, Save->EffectsVolume, Save->bMuteInBackground });

	Game.bControlsReminder = Save->bControlsReminder;

	AppliedVideo = ReadVideoFromEngine();
	EditedVideo = AppliedVideo;

	WorldHandle = FWorldDelegates::OnWorldInitializedActors.AddUObject(this, &USettingsSubsystem::HandleActorsInitialized);

	// The engine keeps none of the audio settings: they are put back at every start.
	PushAudioToEngine(GetWorld());
}

void USettingsSubsystem::Deinitialize()
{
	FWorldDelegates::OnWorldInitializedActors.Remove(WorldHandle);
	WorldHandle.Reset();

	// The game is closing while the card is open: the new display settings were never kept, so the old ones are what stays.
	if (Keep.IsPending())
	{
		if (UGameUserSettings* Engine = SettingsEngineUserSettings())
		{
			Engine->SetScreenResolution(PreviousVideo.Resolution);
			Engine->SetFullscreenMode(SettingsWindowToEngine(PreviousVideo.Window));
		}
	}

	StopKeepTicker();

	Super::Deinitialize();
}

USettingsSubsystem* USettingsSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;

	return GameInstance ? GameInstance->GetSubsystem<USettingsSubsystem>() : nullptr;
}

void USettingsSubsystem::SaveSlot() const
{
	if (!UGameplayStatics::SaveGameToSlot(Save, SlotName, UserIndex))
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("USettingsSubsystem: could not write the %s slot, the settings are kept in memory only."), *SlotName);
	}
}

// ----- Video -----

SettingsRules::FVideoValues USettingsSubsystem::ReadVideoFromEngine() const
{
	SettingsRules::FVideoValues Values;

	if (const UGameUserSettings* Engine = SettingsEngineUserSettings())
	{
		Values.Resolution = Engine->GetScreenResolution();

		if (Values.Resolution.X <= 0 || Values.Resolution.Y <= 0)
		{
			Values.Resolution = Engine->GetDesktopResolution();
		}

		Values.Window = SettingsWindowFromEngine(Engine->GetFullscreenMode());
		Values.bVSync = Engine->IsVSyncEnabled();
		Values.FrameCap = FMath::RoundToInt(Engine->GetFrameRateLimit());
	}

	Values.FieldOfView = Save->FieldOfView;

	SettingsRules::FVideoValues Result = SettingsRules::Sanitized(Values);
	NormalizeDisplay(Result);
	return Result;
}

bool USettingsSubsystem::ReadDisplay(FIntPoint& OutSize, SettingsRules::EWindowChoice& OutWindow) const
{
	// In the editor the play window lives inside the editor: its size is the editor's, not a setting.
	if (GIsEditor || !GEngine || !GEngine->GameViewport)
	{
		return false;
	}

	const TSharedPtr<SWindow> Window = GEngine->GameViewport->GetWindow();
	FVector2D Size = FVector2D::ZeroVector;
	GEngine->GameViewport->GetViewportSize(Size);

	if (!Window.IsValid() || Size.X < 1.0 || Size.Y < 1.0)
	{
		return false;
	}

	OutSize = FIntPoint(FMath::RoundToInt(Size.X), FMath::RoundToInt(Size.Y));
	OutWindow = SettingsWindowFromEngine(Window->GetWindowMode());
	return true;
}

void USettingsSubsystem::NormalizeDisplay(SettingsRules::FVideoValues& Values) const
{
	const UGameUserSettings* Engine = SettingsEngineUserSettings();

	if (!Engine)
	{
		return;
	}

	if (Values.Window == SettingsRules::EWindowChoice::Borderless)
	{
		Values.Resolution = Engine->GetDesktopResolution();
	}
	else if (Values.Window == SettingsRules::EWindowChoice::Fullscreen)
	{
		// An exclusive fullscreen can only be a mode the screen has: any other size ends at the screen's own, so it is not offered.
		TArray<FIntPoint> Supported;

		if (UKismetSystemLibrary::GetSupportedFullscreenResolutions(Supported) && !Supported.IsEmpty() && !Supported.Contains(Values.Resolution))
		{
			const FIntPoint Desktop = Engine->GetDesktopResolution();
			Values.Resolution = Supported.Contains(Desktop) ? Desktop : SettingsRules::BuildResolutionList(Supported, FIntPoint(0, 0))[0];
		}
	}
}

void USettingsSubsystem::SyncWithDisplay()
{
	FIntPoint Size;
	SettingsRules::EWindowChoice Window;

	if (Keep.IsPending() || !ReadDisplay(Size, Window))
	{
		return;
	}

	SettingsRules::FVideoValues Real = AppliedVideo;
	Real.Window = Window;
	Real.Resolution = Size;
	NormalizeDisplay(Real);

	if (Real == AppliedVideo)
	{
		return;
	}

	UE_LOG(LogPlotBuilder, Log, TEXT("USettingsSubsystem: the game window is %s, %s; the settings said %s, %s. The settings follow the window."),
		*SettingsRules::ResolutionLabel(Real.Resolution), SettingsWindowText(Real.Window),
		*SettingsRules::ResolutionLabel(AppliedVideo.Resolution), SettingsWindowText(AppliedVideo.Window));

	// Edits the player has not applied yet stay: only an untouched page follows the window.
	const bool bHadEdits = EditedVideo != AppliedVideo;

	AppliedVideo = Real;

	if (!bHadEdits)
	{
		EditedVideo = Real;
	}

	OnChanged.Broadcast();
}

SettingsRules::FVideoValues USettingsSubsystem::GetDefaultVideo() const
{
	SettingsRules::FVideoValues Values;

	if (const UGameUserSettings* Engine = SettingsEngineUserSettings())
	{
		Values.Resolution = Engine->GetDesktopResolution();
	}

	return Values;
}

void USettingsSubsystem::SetEditedVideo(const SettingsRules::FVideoValues& Values)
{
	// The card is open: the page is behind it, and what the card waits on must not change.
	if (Keep.IsPending())
	{
		return;
	}

	EditedVideo = SettingsRules::Sanitized(Values);
	NormalizeDisplay(EditedVideo);
	OnChanged.Broadcast();
}

void USettingsSubsystem::ResetEditedVideo()
{
	SetEditedVideo(GetDefaultVideo());
}

void USettingsSubsystem::DiscardEditedVideo()
{
	SetEditedVideo(AppliedVideo);
}

int32 USettingsSubsystem::CountVideoChanged() const
{
	return SettingsRules::CountDifferences(EditedVideo, GetDefaultVideo());
}

int32 USettingsSubsystem::CountVideoNotApplied() const
{
	return SettingsRules::CountDifferences(EditedVideo, AppliedVideo);
}

TArray<FIntPoint> USettingsSubsystem::GetResolutionList() const
{
	TArray<FIntPoint> FromEngine;

	// Borderless fills the screen at its own resolution: there is nothing to choose.
	if (EditedVideo.Window == SettingsRules::EWindowChoice::Borderless)
	{
		return SettingsRules::BuildResolutionList(FromEngine, EditedVideo.Resolution);
	}

	// A device that does not answer leaves the list empty: BuildResolutionList then still offers the current resolution.
	if (EditedVideo.Window == SettingsRules::EWindowChoice::Windowed)
	{
		UKismetSystemLibrary::GetConvenientWindowedResolutions(FromEngine);
	}
	else
	{
		UKismetSystemLibrary::GetSupportedFullscreenResolutions(FromEngine);
	}

	return SettingsRules::BuildResolutionList(FromEngine, EditedVideo.Resolution);
}

void USettingsSubsystem::PushVideoToEngine(const SettingsRules::FVideoValues& Values, bool bDisplay)
{
	// In the editor the play window lives inside the editor: changing its resolution there resizes the editor itself. The card and the values still work, the picture does not change; tests of the real change are done with -game or a packaged build.
	if (bDisplay && GIsEditor)
	{
		UE_LOG(LogPlotBuilder, Log, TEXT("USettingsSubsystem: the resolution and the window mode are not applied in the editor (use -game)."));
		bDisplay = false;
	}

	if (UGameUserSettings* Engine = SettingsEngineUserSettings())
	{
		if (bDisplay)
		{
			Engine->SetScreenResolution(Values.Resolution);
			Engine->SetFullscreenMode(SettingsWindowToEngine(Values.Window));
		}

		Engine->SetVSyncEnabled(Values.bVSync);
		Engine->SetFrameRateLimit(static_cast<float>(Values.FrameCap));

		if (bDisplay)
		{
			// Not ApplySettings: that one writes the file at once, and a resolution nobody confirmed must not be written.
			Engine->ApplyResolutionSettings(false);
		}
	}

	// Stored above, applied here (the engine's own apply also redoes the graphics quality and the HDR, which this page does not touch).
	if (IConsoleVariable* VSync = IConsoleManager::Get().FindConsoleVariable(TEXT("r.VSync")))
	{
		VSync->Set(Values.bVSync ? 1 : 0, ECVF_SetByGameSetting);
	}

	if (GEngine)
	{
		GEngine->SetMaxFPS(static_cast<float>(Values.FrameCap));
	}

	Save->FieldOfView = Values.FieldOfView;

	if (const UWorld* World = GetWorld())
	{
		for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
		{
			if (const APlayerController* Controller = It->Get())
			{
				if (const APlayerCharacter* Player = Cast<APlayerCharacter>(Controller->GetPawn()))
				{
					ApplyFieldOfView(Player->GetFirstPersonCameraComponent());
				}
			}
		}
	}
}

void USettingsSubsystem::WriteVideo()
{
	if (UGameUserSettings* Engine = SettingsEngineUserSettings())
	{
		Engine->ConfirmVideoMode();
		Engine->SaveSettings();
	}

	SaveSlot();
}

void USettingsSubsystem::ApplyVideo()
{
	if (Keep.IsPending())
	{
		return;
	}

	EditedVideo = SettingsRules::Sanitized(EditedVideo);
	NormalizeDisplay(EditedVideo);

	if (EditedVideo == AppliedVideo)
	{
		return;
	}

	const bool bDisplayChanged = EditedVideo.Resolution != AppliedVideo.Resolution || EditedVideo.Window != AppliedVideo.Window;

	if (bDisplayChanged)
	{
		// The whole batch waits for the answer: the old values are kept to put back, and nothing is written yet.
		PreviousVideo = AppliedVideo;
		PushVideoToEngine(EditedVideo, true);

		Keep.Start();
		LastSecondsShown = Keep.SecondsShown();
		StartKeepTicker();
		OnKeepChanged.Broadcast();
	}
	else
	{
		PushVideoToEngine(EditedVideo, false);
		AppliedVideo = EditedVideo;
		WriteVideo();
	}

	OnChanged.Broadcast();
}

bool USettingsSubsystem::KeepDisplay()
{
	if (!Keep.Confirm())
	{
		return false;
	}

	StopKeepTicker();
	AppliedVideo = EditedVideo;

	// What is kept is what the window really became: an exclusive fullscreen the screen cannot do at the asked size ends at its own.
	FIntPoint Size;
	SettingsRules::EWindowChoice Window;

	if (ReadDisplay(Size, Window))
	{
		AppliedVideo.Window = Window;
		AppliedVideo.Resolution = Size;
		NormalizeDisplay(AppliedVideo);
		EditedVideo = AppliedVideo;

		if (UGameUserSettings* Engine = SettingsEngineUserSettings())
		{
			Engine->SetScreenResolution(AppliedVideo.Resolution);
			Engine->SetFullscreenMode(SettingsWindowToEngine(AppliedVideo.Window));
		}
	}

	WriteVideo();

	OnKeepChanged.Broadcast();
	OnChanged.Broadcast();
	return true;
}

bool USettingsSubsystem::RevertDisplay()
{
	if (!Keep.Cancel())
	{
		return false;
	}

	StopKeepTicker();
	PushVideoToEngine(PreviousVideo, true);
	EditedVideo = PreviousVideo;

	OnKeepChanged.Broadcast();
	OnChanged.Broadcast();
	return true;
}

void USettingsSubsystem::StartKeepTicker()
{
	StopKeepTicker();

	// The core ticker runs on real time and while the game is paused, which the pause menu does.
	KeepTickerHandle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateUObject(this, &USettingsSubsystem::HandleKeepTick), 0.f);
}

void USettingsSubsystem::StopKeepTicker()
{
	if (KeepTickerHandle.IsValid())
	{
		FTSTicker::GetCoreTicker().RemoveTicker(KeepTickerHandle);
		KeepTickerHandle.Reset();
	}
}

bool USettingsSubsystem::HandleKeepTick(float DeltaTime)
{
	Keep.Tick(DeltaTime);

	if (Keep.State == SettingsRules::FKeepCountdown::EState::Reverted)
	{
		// The time ran out. Returning false ends this ticker, so the handle is just forgotten.
		KeepTickerHandle.Reset();
		PushVideoToEngine(PreviousVideo, true);
		EditedVideo = PreviousVideo;

		OnKeepChanged.Broadcast();
		OnChanged.Broadcast();
		return false;
	}

	if (Keep.SecondsShown() != LastSecondsShown)
	{
		LastSecondsShown = Keep.SecondsShown();
		OnKeepChanged.Broadcast();
	}

	return Keep.IsPending();
}

// ----- Audio -----

void USettingsSubsystem::SetAudio(const SettingsRules::FAudioValues& Values, bool bSave)
{
	Audio = SettingsRules::Sanitized(Values);

	Save->MasterVolume = Audio.Master;
	Save->EffectsVolume = Audio.Effects;
	Save->bMuteInBackground = Audio.bMuteInBackground;

	PushAudioToEngine(GetWorld());

	if (bSave)
	{
		SaveSlot();
	}

	OnChanged.Broadcast();
}

void USettingsSubsystem::SaveAudio() const
{
	SaveSlot();
}

int32 USettingsSubsystem::CountAudioChanged() const
{
	return SettingsRules::CountDifferences(Audio, GetDefaultAudio());
}

void USettingsSubsystem::ResetAudio()
{
	SetAudio(GetDefaultAudio(), true);
}

USoundClass* USettingsSubsystem::GetEffectsClass()
{
	if (!EffectsClass)
	{
		EffectsClass = LoadObject<USoundClass>(nullptr, EffectsSoundClassPath(), nullptr, LOAD_NoWarn);

		if (!EffectsClass && !bWarnedNoEffectsClass)
		{
			bWarnedNoEffectsClass = true;
			UE_LOG(LogPlotBuilder, Warning, TEXT("USettingsSubsystem: no sound class at %s, the effects volume has no effect."), EffectsSoundClassPath());
		}
	}

	return EffectsClass;
}

void USettingsSubsystem::PushAudioToEngine(UWorld* World)
{
	if (GEngine)
	{
		FAudioDeviceHandle Device = GEngine->GetMainAudioDevice();

		if (Device.IsValid())
		{
			Device->SetTransientPrimaryVolume(SettingsRules::PercentToVolume(Audio.Master));
		}
	}

	// The engine mutes an unfocused window with a multiplier of 0 (its default); 1 keeps the sound. Only in memory, so it is set at every start.
	FApp::SetUnfocusedVolumeMultiplier(Audio.bMuteInBackground ? 0.f : 1.f);

	USoundClass* Class = GetEffectsClass();

	if (World && Class)
	{
		if (!EffectsMix)
		{
			EffectsMix = NewObject<USoundMix>(this);
		}

		// A mix has to be active before a class can be overridden in it; once per world.
		if (MixWorld.Get() != World)
		{
			UGameplayStatics::PushSoundMixModifier(World, EffectsMix);
			MixWorld = World;
		}

		UGameplayStatics::SetSoundMixClassOverride(World, EffectsMix, Class, SettingsRules::PercentToVolume(Audio.Effects), 1.f, 0.f, true);
	}
}

void USettingsSubsystem::HandleActorsInitialized(const UWorld::FActorsInitializedParams& Params)
{
	UWorld* World = Params.World;

	if (World && World->IsGameWorld() && World->GetGameInstance() == GetGameInstance())
	{
		PushAudioToEngine(World);
	}
}

// ----- Game -----

void USettingsSubsystem::SetGame(const SettingsRules::FGameValues& Values)
{
	Game = Values;
	Save->bControlsReminder = Game.bControlsReminder;

	SaveSlot();
	OnChanged.Broadcast();
}

int32 USettingsSubsystem::CountGameChanged() const
{
	return SettingsRules::CountDifferences(Game, GetDefaultGame());
}

void USettingsSubsystem::ResetGame()
{
	SetGame(GetDefaultGame());
}

// ----- Field of view -----

void USettingsSubsystem::ApplyFieldOfView(UCameraComponent* Camera) const
{
	if (Camera)
	{
		Camera->SetFieldOfView(static_cast<float>(Save->FieldOfView));
	}
}

// ----- Debug -----

FString USettingsSubsystem::Describe() const
{
	const SettingsRules::FVideoValues& Now = AppliedVideo;
	const SettingsRules::FVideoValues& Edit = EditedVideo;

	FString Text = FString::Printf(TEXT("Settings: video %s, %s, V-Sync %s, cap %s, field of view %d | %d changed, %d not applied"),
		*SettingsRules::ResolutionLabel(Now.Resolution), SettingsWindowText(Now.Window), Now.bVSync ? TEXT("on") : TEXT("off"),
		*SettingsRules::FrameCapLabel(Now.FrameCap), Now.FieldOfView, CountVideoChanged(), CountVideoNotApplied());

	if (CountVideoNotApplied() > 0)
	{
		Text += FString::Printf(TEXT("\n  edited: %s, %s, V-Sync %s, cap %s, field of view %d"),
			*SettingsRules::ResolutionLabel(Edit.Resolution), SettingsWindowText(Edit.Window), Edit.bVSync ? TEXT("on") : TEXT("off"),
			*SettingsRules::FrameCapLabel(Edit.FrameCap), Edit.FieldOfView);
	}

	if (Keep.IsPending())
	{
		Text += FString::Printf(TEXT("\n  keep these display settings? %d s left (previous: %s, %s)"),
			Keep.SecondsShown(), *SettingsRules::ResolutionLabel(PreviousVideo.Resolution), SettingsWindowText(PreviousVideo.Window));
	}

	Text += FString::Printf(TEXT("\nAudio: master %d%%, effects %d%%, mute in background %s | %d changed | effects class %s"),
		Audio.Master, Audio.Effects, Audio.bMuteInBackground ? TEXT("on") : TEXT("off"), CountAudioChanged(),
		EffectsClass ? TEXT("found") : TEXT("missing or not loaded yet"));

	Text += FString::Printf(TEXT("\nGame: controls reminder at start %s | %d changed"), Game.bControlsReminder ? TEXT("on") : TEXT("off"), CountGameChanged());

	FIntPoint WindowSize;
	SettingsRules::EWindowChoice WindowMode;

	if (ReadDisplay(WindowSize, WindowMode))
	{
		Text += FString::Printf(TEXT("\nGame window now: %s, %s"), *SettingsRules::ResolutionLabel(WindowSize), SettingsWindowText(WindowMode));
	}

	if (const UGameUserSettings* Engine = SettingsEngineUserSettings())
	{
		Text += FString::Printf(TEXT("\nEngine now: %d x %d, mode %d, V-Sync %s, cap %.0f, desktop %d x %d"),
			Engine->GetScreenResolution().X, Engine->GetScreenResolution().Y, static_cast<int32>(Engine->GetFullscreenMode()),
			Engine->IsVSyncEnabled() ? TEXT("on") : TEXT("off"), Engine->GetFrameRateLimit(),
			Engine->GetDesktopResolution().X, Engine->GetDesktopResolution().Y);
	}

	return Text;
}

void USettingsSubsystem::ShowOnScreen(float Seconds) const
{
	PBDebug::Message(MessageKey, Seconds, FColor::Cyan, Describe());
}
