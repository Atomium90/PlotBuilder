#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Progress/MilestoneRules.h"
#include "ProgressSubsystem.generated.h"

class UProgressSave;
struct FHomeSnapshot;

DECLARE_MULTICAST_DELEGATE(FOnProgressChanged);

/**
 *  The player's progress for the whole session: money, owned tools, parcel. It lives on the game instance, so it
 *  survives every change of map (hub, mission, home), and it is written to the "Progress" save slot at every
 *  change, so it survives closing the game too. Changes are rare (a payment, a purchase), which is why there is
 *  no deferred save.
 *
 *  The player's hotbar keeps a per-map copy of the money (UHotbarComponent::Money, read when the pawn starts and
 *  written back through OnMoneyChanged), so the existing money UI and pb.Money keep working unchanged.
 */
UCLASS()
class UProgressSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:

	/** Save slot written by this subsystem. */
	static const FString SlotName;

	/** On-screen message key of ShowOnScreen (7600 and up are reserved for the progress and hub readouts). */
	static constexpr int32 MessageKey = 7600;

	/** On-screen message key of the pb.Reputation readout, in the same 7600 block. */
	static constexpr int32 ReputationMessageKey = 7601;

	/** On-screen message key of the pb.Initiation readout, in the same 7600 block. */
	static constexpr int32 InitiationMessageKey = 7602;

	/** On-screen message key of the pb.Milestones readout, in the same 7600 block. */
	static constexpr int32 MilestonesMessageKey = 7603;

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	/** The subsystem of the game instance that owns WorldContext, or nullptr (no world, or a world without a game instance). */
	static UProgressSubsystem* Get(const UObject* WorldContext);

	/** Whether a game is saved: false on a new install, until the first change is written. The title screen offers Continue on it. */
	bool HasSave() const;

	int32 GetMoney() const;

	/** Sets the money (never below 0) and saves. Does nothing when the amount does not change. */
	void SetMoney(int32 NewAmount);

	void AddMoney(int32 Delta);

	bool OwnsTool(FName ToolId) const;

	/** Adds the tool to the owned ones and saves. Does nothing if it is already owned. */
	void GrantTool(FName ToolId);

	/** Explosive charges in stock. */
	int32 GetCharges() const;

	/** Adds (or, negative, removes) charges, never below 0, and saves. */
	void AddCharges(int32 Delta);

	/** Takes one charge. False, nothing taken, when there is none. */
	bool TryConsumeCharge();

	bool IsParcelOwned() const;

	void SetParcelOwned(bool bOwned);

	/** The reputation (GDD §11.3). The tier is not stored: UReputationRules::TierOf reads it from this number. */
	float GetReputation() const;

	/** Sets the reputation (never below 0) and saves. Does nothing when the value does not change. Whoever applies a mission's grade works the new value out with UReputationRules::Apply. */
	void SetReputation(float NewValue);

	/** Whether the initiation contract has been settled (GDD §11.3). False on a new game and on a save written before the flag existed. */
	bool IsInitiationDone() const;

	/** Sets the flag and saves. Does nothing when it does not change. pb.Initiation sets it by hand; the mission's settlement sets it when the initiation contract is paid. */
	void SetInitiationDone(bool bDone);

	/** The ids of the milestones the save has kept (GDD §11.5). The tier milestones are not among them: MilestoneRules::Build reads those from the tier. */
	const TSet<FName>& GetMilestones() const;

	/**
	 *  Keeps a milestone and saves. True when it was new, false when it was already kept or is one of the two read from the tier (nothing
	 *  is kept for those). GrantTool and SetParcelOwned call it themselves; the mission's settlement and the home call it for the others.
	 */
	bool GrantMilestone(MilestoneRules::EMilestone Milestone);

	/** Forgets every kept milestone and saves (pb.Milestones 0). */
	void ClearMilestones();

	/** The home as it was left (FHomeSnapshot::bValid is false until a first one is stored). */
	const FHomeSnapshot& GetHome() const;

	/** Replaces the home snapshot and saves. */
	void SetHome(FHomeSnapshot&& NewHome);

	/** Forgets the home (the next visit starts on an empty plot) and saves. */
	void ClearHome();

	/** Back to a new game (UProgressSave::ResetToDefaults), saved. */
	void Reset();

	/** Takes the tools back to the hands and the sledgehammer and empties the charge stock (UProgressSave::ResetTools), saved. Money, parcel and home stay. */
	void ResetTools();

	/** One line with everything the save holds, for the log and the on-screen readout. */
	FString Describe() const;

	/** Prints Describe() on screen for Seconds (pb.ShowProgress). */
	void ShowOnScreen(float Seconds) const;

	/** Fired after every change, once the slot is written. */
	FOnProgressChanged OnProgressChanged;

	/**
	 *  Fired by whatever is about to open another level on purpose (ATravelPoint), while the current world is still
	 *  intact. A level that has something to keep (AHomeDirector) listens and writes it to the save here. The one
	 *  that travels does not know who listens, and the listener does not know who travels.
	 */
	FSimpleMulticastDelegate OnBeforeLevelChange;

private:

	/** Writes the slot, then tells the listeners. */
	void Persist();

	static constexpr int32 UserIndex = 0;

	UPROPERTY()
	TObjectPtr<UProgressSave> Progress;
};
