// Mixes the animations of a person, so that one turns into the next instead of jumping to it.
// What is playing, and how much of it, is worked out on the game thread. The proxy gets a copy, and puts the pose together on
// whichever thread Unreal likes.
#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimInstanceProxy.h"
#include "CollapseAnimation.generated.h"

class UAnimSequence;
class UAnimSequenceBase;

/** From [Animations] in Models.ini. Times are in seconds. */
struct FCollapseBlends
{
	float Start = 0.15f; // from standing to moving and back
	float Gait = 0.25f;  // from walking to running and back
	float Turn = 0.15f;  // from one direction to another
	float In = 0.1f;     // into an attack, a jump or a flinch
	float Out = 0.2f;    // and out of it again
	float Slowest = 0.35f;
	float Fastest = 1.8f;
	float WalkSpeed = 1.5f;
	float RunSpeed = 3.3f;
	float Tall = 180.f; // the body the animations were made for
};

/** What is done to one arm on top of the animation, so that there is room for what it holds. In degrees. */
struct FCollapseArm
{
	float Out = 0.f;   // from the side
	float Elbow = 0.f; // the least it is bent
	float Lift = 0.f;  // forwards
	float Still = 0.f; // 1 = does not join in with the attack
};

/** One animation, at one moment. */
struct FCollapsePart
{
	const UAnimSequence* What = nullptr;
	float Time = 0.f;
	float Weight = 0.f;
	float Legs = 1.f; // how far it has the legs as well, and not only what is above them
	bool bLoop = true;
};

/** All that the pose is made of. */
struct FCollapseMix
{
	TArray<FCollapsePart> Loops; // mixed together
	TArray<FCollapsePart> Acts;  // then these over the top, in this order
	FCollapsePart Standing;
	FCollapseArm Arms[2];        // left, right
};

UCLASS(transient, NotBlueprintable)
class UCollapseAnimation : public UAnimInstance
{
	GENERATED_BODY()

public:
	/** Standing, then walking forward, back, left and right, then running the same ways. False if it cannot be done with these. */
	bool Begin(const TArray<UAnimSequenceBase*>& Sequences, const FCollapseBlends& Set);
	/** How fast it goes, in blocks a second for somebody one block tall, and which way next to the way it faces. */
	void Move(float Speed, float Along, float Across, bool bWalk);
	/** Does something once, for that many seconds. The legs carry on by themselves if it is moving, unless it takes all of it.
	    Less than nothing = stays at the end of it. */
	void Act(UAnimSequenceBase* What, float Rate, float Seconds, bool bWhole);
	/** The last thing it did, backwards. */
	void Undo(float Seconds);
	/** Lets go of whatever it was doing. */
	void Rest();
	void SetArm(bool bLeft, const FCollapseArm& Arm);

	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

	const FCollapseMix& GetMix() const { return Mix; }

protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;

private:
	/** One way of walking: when each foot comes down, and how far each stride goes. A stride is two steps. */
	struct FGait
	{
		TArray<float> First;
		TArray<float> Second;
		TArray<float> Far;
		float Long = 1.f;
	};

	struct FAct
	{
		const UAnimSequence* What = nullptr;
		float Time = 0.f;
		float Rate = 1.f;
		float Left = 0.f;
		float Weight = 0.f;
		bool bWhole = false;
		bool bHolds = false;
		bool bLeaving = false;
	};

	void Measure(FGait& Gait, const UAnimSequence* Steps, float Natural, float Usual) const;
	static float TimeAt(const FGait& Gait, float Phase);

	/** Keeps them from being thrown away while they are in use. */
	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> Kept;

	const UAnimSequence* Loops[9] = {};
	FGait Gaits[8];
	TArray<FAct> Acts;
	FCollapseBlends Blends;
	FCollapseMix Mix;
	FCollapseArm Wanted[2];
	float Sides[4] = {1.f, 0.f, 0.f, 0.f};
	float WantedSides[4] = {1.f, 0.f, 0.f, 0.f};
	float WantedSpeed = 0.f;
	float Moving = 0.f;
	float Running = 0.f;
	float Strides = 0.f;
	float StandingFor = 0.f;
	bool bWantsWalk = true;
	bool bReady = false;
};

/** Has its own copy of everything, because the game goes on while it works. */
struct FCollapseAnimationProxy : public FAnimInstanceProxy
{
	FCollapseAnimationProxy() = default;
	explicit FCollapseAnimationProxy(UAnimInstance* Owner) : FAnimInstanceProxy(Owner) {}

	virtual void InitializeObjects(UAnimInstance* Owner) override;
	virtual void ClearObjects() override;
	virtual bool Evaluate(FPoseContext& Output) override;

private:
	FCollapseMix Mix;
};
