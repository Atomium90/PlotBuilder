#include "ProgressSubsystem.h"
#include "Debug/DebugDisplay.h"
#include "ProgressSave.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "PlotBuilder.h"

const FString UProgressSubsystem::SlotName = TEXT("Progress");

void UProgressSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
	{
		Progress = Cast<UProgressSave>(UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex));
	}

	if (Progress)
	{
		UE_LOG(LogPlotBuilder, Log, TEXT("UProgressSubsystem: loaded the %s slot. %s"), *SlotName, *Describe());
		return;
	}

	// No slot, or one that could not be read: a new game. It is written on the first change.
	Progress = Cast<UProgressSave>(UGameplayStatics::CreateSaveGameObject(UProgressSave::StaticClass()));
	Progress->ResetToDefaults();

	UE_LOG(LogPlotBuilder, Log, TEXT("UProgressSubsystem: no usable %s slot, starting a new game. %s"), *SlotName, *Describe());
}

UProgressSubsystem* UProgressSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;

	return GameInstance ? GameInstance->GetSubsystem<UProgressSubsystem>() : nullptr;
}

bool UProgressSubsystem::HasSave() const
{
	return UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex);
}

int32 UProgressSubsystem::GetMoney() const
{
	return Progress->Money;
}

void UProgressSubsystem::SetMoney(int32 NewAmount)
{
	NewAmount = FMath::Max(NewAmount, 0);

	if (NewAmount == Progress->Money)
	{
		return;
	}

	Progress->Money = NewAmount;
	Persist();
}

void UProgressSubsystem::AddMoney(int32 Delta)
{
	SetMoney(Progress->Money + Delta);
}

bool UProgressSubsystem::OwnsTool(FName ToolId) const
{
	return Progress->OwnedTools.Contains(ToolId);
}

void UProgressSubsystem::GrantTool(FName ToolId)
{
	if (OwnsTool(ToolId))
	{
		return;
	}

	Progress->OwnedTools.Add(ToolId);
	Progress->Milestones.Add(MilestoneRules::IdOf(MilestoneRules::EMilestone::FirstTool));
	Persist();
}

int32 UProgressSubsystem::GetCharges() const
{
	return Progress->Charges;
}

void UProgressSubsystem::AddCharges(int32 Delta)
{
	const int32 NewStock = FMath::Max(Progress->Charges + Delta, 0);

	if (NewStock == Progress->Charges)
	{
		return;
	}

	Progress->Charges = NewStock;
	Persist();
}

bool UProgressSubsystem::TryConsumeCharge()
{
	if (Progress->Charges <= 0)
	{
		return false;
	}

	AddCharges(-1);
	return true;
}

bool UProgressSubsystem::IsParcelOwned() const
{
	return Progress->bParcelOwned;
}

void UProgressSubsystem::SetParcelOwned(bool bOwned)
{
	if (bOwned == Progress->bParcelOwned)
	{
		return;
	}

	Progress->bParcelOwned = bOwned;

	if (bOwned)
	{
		Progress->Milestones.Add(MilestoneRules::IdOf(MilestoneRules::EMilestone::ParcelBought));
	}

	Persist();
}

const TSet<FName>& UProgressSubsystem::GetMilestones() const
{
	return Progress->Milestones;
}

bool UProgressSubsystem::GrantMilestone(MilestoneRules::EMilestone Milestone)
{
	if (Milestone == MilestoneRules::EMilestone::Count || MilestoneRules::IsFromTier(Milestone))
	{
		return false;
	}

	bool bAlreadyKept = false;
	Progress->Milestones.Add(MilestoneRules::IdOf(Milestone), &bAlreadyKept);

	if (bAlreadyKept)
	{
		return false;
	}

	UE_LOG(LogPlotBuilder, Log, TEXT("UProgressSubsystem: milestone reached: %s."), *MilestoneRules::IdOf(Milestone).ToString());

	Persist();
	return true;
}

void UProgressSubsystem::ClearMilestones()
{
	if (Progress->Milestones.IsEmpty())
	{
		return;
	}

	Progress->Milestones.Reset();
	Persist();
}

float UProgressSubsystem::GetReputation() const
{
	return Progress->Reputation;
}

void UProgressSubsystem::SetReputation(float NewValue)
{
	NewValue = FMath::Max(NewValue, 0.f);

	if (FMath::IsNearlyEqual(NewValue, Progress->Reputation))
	{
		return;
	}

	Progress->Reputation = NewValue;
	Persist();
}

bool UProgressSubsystem::IsInitiationDone() const
{
	return Progress->bInitiationDone;
}

void UProgressSubsystem::SetInitiationDone(bool bDone)
{
	if (bDone == Progress->bInitiationDone)
	{
		return;
	}

	Progress->bInitiationDone = bDone;
	Persist();
}

const FHomeSnapshot& UProgressSubsystem::GetHome() const
{
	return Progress->Home;
}

void UProgressSubsystem::SetHome(FHomeSnapshot&& NewHome)
{
	Progress->Home = MoveTemp(NewHome);
	Persist();
}

void UProgressSubsystem::ClearHome()
{
	Progress->Home = FHomeSnapshot();
	Persist();
}

void UProgressSubsystem::Reset()
{
	Progress->ResetToDefaults();
	Persist();
}

void UProgressSubsystem::ResetTools()
{
	Progress->ResetTools();
	Persist();
}

FString UProgressSubsystem::Describe() const
{
	TArray<FString> Tools;

	for (const FName& Tool : Progress->OwnedTools)
	{
		Tools.Add(Tool.ToString());
	}

	Tools.Sort();

	const FHomeSnapshot& Home = Progress->Home;
	const FString HomeText = Home.bValid
		? FString::Printf(TEXT("%d pieces, %d props, %d slots"), Home.Pieces.Num(), Home.Props.Num(), Home.Slots.Num())
		: FString(TEXT("none"));

	return FString::Printf(TEXT("Progress: money %d | reputation %.1f | initiation %s | tools %s | charges %d | parcel %s | home %s | slot %s"),
		Progress->Money, Progress->Reputation, Progress->bInitiationDone ? TEXT("done") : TEXT("to do"), *FString::Join(Tools, TEXT(", ")), Progress->Charges, Progress->bParcelOwned ? TEXT("owned") : TEXT("not owned"), *HomeText, *SlotName);
}

void UProgressSubsystem::ShowOnScreen(float Seconds) const
{
	const FString Text = Describe();

	UE_LOG(LogPlotBuilder, Log, TEXT("%s"), *Text);

	if (GEngine)
	{
		PBDebug::Message(MessageKey, Seconds, FColor::Cyan, Text);
	}
}

void UProgressSubsystem::Persist()
{
	if (!UGameplayStatics::SaveGameToSlot(Progress, SlotName, UserIndex))
	{
		UE_LOG(LogPlotBuilder, Warning, TEXT("UProgressSubsystem: could not write the %s slot, the progress is kept in memory only."), *SlotName);
	}

	OnProgressChanged.Broadcast();
}
