#include "Models/CollapseAnimation.h"

#include "Animation/AnimNodeBase.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimationPoseData.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "Components/SkeletalMeshComponent.h"

namespace
{
	using FShares = TArray<float, TInlineAllocator<160>>;
	using FTurns = TArray<FQuat, TInlineAllocator<160>>;

	bool Usable(const UAnimSequence* Sequence)
	{
		return Sequence && !Sequence->HasAnyFlags(RF_BeginDestroyed) && Sequence->GetSkeleton() && !Sequence->IsValidAdditive() && Sequence->GetPlayLength() > 0.f;
	}

	/** How far it travels over the floor between two moments of it, in units. */
	float FarBetween(const UAnimSequence* Steps, float From, float To)
	{
		return To > From ? static_cast<float>(Steps->ExtractRootMotionFromRange(From, To, FAnimExtractContext(static_cast<double>(From), true)).GetTranslation().Size2D()) : 0.f;
	}

	float Soft(float Share)
	{
		const float X = FMath::Clamp(Share, 0.f, 1.f);
		return X * X * (3.f - 2.f * X);
	}

	FCompactPoseBoneIndex FindBone(const FBoneContainer& Bones, const FName& Name)
	{
		const int32 Index = Bones.GetPoseBoneIndexForBoneName(Name);
		return Index == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Index));
	}

	/** False if there is nothing to show. */
	bool Sample(const FCollapsePart& Part, FPoseContext& Into)
	{
		if (!Usable(Part.What))
		{
			return false;
		}
		// Root motion is asked for only so that it is taken out again: people walk on the spot, and the game moves them.
		const FAnimExtractContext Moment(static_cast<double>(FMath::Clamp(Part.Time, 0.f, Part.What->GetPlayLength())), Part.What->bEnableRootMotion, FDeltaTimeRecord(), Part.bLoop);
		FAnimationPoseData Data(Into);
		Part.What->GetAnimationPose(Data, Moment);
		Into.Pose.NormalizeRotations();
		return true;
	}

	/** Which way every bone is turned, counted from the feet of the whole body and not from the bone before it. */
	void TurnsOf(const FCompactPose& Pose, FTurns& Turns)
	{
		Turns.SetNum(Pose.GetNumBones());
		for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
		{
			const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone);
			const FQuat Own = Pose[Bone].GetRotation();
			Turns[Bone.GetInt()] = Parent.GetInt() >= 0 && Parent < Bone ? Turns[Parent.GetInt()] * Own : Own;
		}
	}

	/** Puts one pose over another. Without the legs, the back bends from one to the other over a few bones, and the arms and
	    head end up facing the way that the second pose has them, whatever the hips are doing. */
	void LayOver(FCompactPose& Under, const FCompactPose& Over, float Weight, float Legs)
	{
		if (Legs >= 0.999f)
		{
			for (const FCompactPoseBoneIndex Bone : Under.ForEachBoneIndex())
			{
				Under[Bone].BlendWith(Over[Bone], Weight);
			}
			return;
		}
		static const FName Back[] = {FName(TEXT("spine_01")), FName(TEXT("spine_02")), FName(TEXT("spine_03"))};
		const FBoneContainer& Bones = Under.GetBoneContainer();
		int32 Edge[3];
		for (int32 I = 0; I < 3; ++I)
		{
			Edge[I] = FindBone(Bones, Back[I]).GetInt();
		}
		FTurns UnderTurns, OverTurns, NewTurns;
		TurnsOf(Under, UnderTurns);
		TurnsOf(Over, OverTurns);
		NewTurns.SetNum(Under.GetNumBones());
		FShares Share;
		Share.SetNumZeroed(Under.GetNumBones());
		for (const FCompactPoseBoneIndex Bone : Under.ForEachBoneIndex())
		{
			const int32 I = Bone.GetInt();
			const FCompactPoseBoneIndex Parent = Under.GetParentBoneIndex(Bone);
			const bool bParent = Parent.GetInt() >= 0 && Parent < Bone;
			const int32 Step = I == Edge[0] ? 1 : I == Edge[1] ? 2 : I == Edge[2] ? 3 : 0;
			Share[I] = Step > 0 ? static_cast<float>(Step) / 3.f : bParent ? Share[Parent.GetInt()] : 0.f;
			const float Much = FMath::Max(Share[I], Legs);
			FTransform New = Under[Bone];
			New.BlendWith(Over[Bone], Much);
			if (Step > 0 && bParent)
			{
				const FQuat Turned = FQuat::Slerp(UnderTurns[I], OverTurns[I], Much);
				New.SetRotation((NewTurns[Parent.GetInt()].Inverse() * Turned).GetNormalized());
			}
			NewTurns[I] = bParent ? NewTurns[Parent.GetInt()] * New.GetRotation() : New.GetRotation();
			Under[Bone].BlendWith(New, Weight);
		}
	}

	/** Moves an arm out of the way of what it holds. Still is what it does when it does not join in. */
	void MoveArm(FCompactPose& Pose, const FCompactPose* Still, const FCollapseArm& Arm, bool bLeft)
	{
		static const FName Names[2][3] = {{FName(TEXT("upperarm_l")), FName(TEXT("lowerarm_l")), FName(TEXT("hand_l"))},
			{FName(TEXT("upperarm_r")), FName(TEXT("lowerarm_r")), FName(TEXT("hand_r"))}};
		const FBoneContainer& Bones = Pose.GetBoneContainer();
		const FCompactPoseBoneIndex Upper = FindBone(Bones, Names[bLeft ? 0 : 1][0]);
		const FCompactPoseBoneIndex Lower = FindBone(Bones, Names[bLeft ? 0 : 1][1]);
		const FCompactPoseBoneIndex Hand = FindBone(Bones, Names[bLeft ? 0 : 1][2]);
		if (!Pose.IsValidIndex(Upper) || !Pose.IsValidIndex(Lower) || !Pose.IsValidIndex(Hand))
		{
			return;
		}
		if (Still && Arm.Still > 0.001f)
		{
			FShares Mine;
			Mine.SetNumZeroed(Pose.GetNumBones());
			for (const FCompactPoseBoneIndex Bone : Pose.ForEachBoneIndex())
			{
				const FCompactPoseBoneIndex Parent = Pose.GetParentBoneIndex(Bone);
				const bool bMine = Bone == Upper || (Parent.GetInt() >= 0 && Parent < Bone && Mine[Parent.GetInt()] > 0.f);
				if (bMine)
				{
					Mine[Bone.GetInt()] = 1.f;
					Pose[Bone].BlendWith((*Still)[Bone], FMath::Min(1.f, Arm.Still));
				}
			}
		}
		if (FMath::Abs(Arm.Out) + FMath::Abs(Arm.Lift) > 0.01f)
		{
			FQuat Above = FQuat::Identity;
			for (FCompactPoseBoneIndex Bone = Pose.GetParentBoneIndex(Upper); Pose.IsValidIndex(Bone); Bone = Pose.GetParentBoneIndex(Bone))
			{
				Above = Pose[Bone].GetRotation() * Above;
			}
			// The body faces +Y, and its left is +X.
			const FQuat Turn = FQuat(FVector::YAxisVector, FMath::DegreesToRadians(bLeft ? -Arm.Out : Arm.Out)) * FQuat(FVector::XAxisVector, FMath::DegreesToRadians(Arm.Lift));
			Pose[Upper].SetRotation((Above.Inverse() * Turn * Above * Pose[Upper].GetRotation()).GetNormalized());
		}
		if (Arm.Elbow > 0.01f)
		{
			const FVector One = Pose[Lower].GetTranslation().GetSafeNormal();
			const FVector Two = Pose[Lower].GetRotation().RotateVector(Pose[Hand].GetTranslation()).GetSafeNormal();
			const float Bent = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(static_cast<float>(One | Two), -1.f, 1.f)));
			if (Bent < Arm.Elbow)
			{
				Pose[Lower].SetRotation((Pose[Lower].GetRotation() * FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(Arm.Elbow - Bent))).GetNormalized());
			}
		}
	}
}

// ---- On the game thread -----------------------------------------------------------

FAnimInstanceProxy* UCollapseAnimation::CreateAnimInstanceProxy()
{
	return new FCollapseAnimationProxy(this);
}

bool UCollapseAnimation::Begin(const TArray<UAnimSequenceBase*>& Sequences, const FCollapseBlends& Set)
{
	bReady = false;
	Blends = Set;
	Kept.Reset();
	if (Sequences.Num() != static_cast<int32>(UE_ARRAY_COUNT(Loops)))
	{
		return false;
	}
	for (int32 I = 0; I < Sequences.Num(); ++I)
	{
		UAnimSequence* Sequence = Cast<UAnimSequence>(Sequences[I]);
		if (!Usable(Sequence))
		{
			return false;
		}
		Loops[I] = Sequence;
		Kept.Add(Sequence);
	}
	for (int32 I = 0; I < 8; ++I)
	{
		const bool bRun = I >= 4;
		Measure(Gaits[I], Loops[I + 1], bRun ? Blends.RunSpeed : Blends.WalkSpeed, bRun ? 0.6f : 1.1f);
	}
	bReady = true;
	NativeUpdateAnimation(0.f);
	return true;
}

void UCollapseAnimation::Measure(FGait& Gait, const UAnimSequence* Steps, float Natural, float Usual) const
{
	Gait = FGait();
	Gait.Long = FMath::Max(0.05f, Steps->GetPlayLength());
	// The animations say when each foot comes down: L and R, by turns.
	const FName Left(TEXT("L"));
	TArray<float> Others;
	for (const FAnimSyncMarker& Mark : Steps->AuthoredSyncMarkers)
	{
		(Mark.MarkerName == Left ? Gait.First : Others).Add(FMath::Clamp(Mark.Time, 0.f, Gait.Long));
	}
	Gait.First.Sort();
	if (Gait.First.Num() == 0)
	{
		const int32 Count = FMath::Max(1, FMath::RoundToInt(Gait.Long / Usual));
		for (int32 I = 0; I < Count; ++I)
		{
			Gait.First.Add(Gait.Long * static_cast<float>(I) / static_cast<float>(Count));
		}
	}
	const float All = FarBetween(Steps, 0.f, Gait.Long);
	for (int32 I = 0; I < Gait.First.Num(); ++I)
	{
		const float From = Gait.First[I];
		const float To = I + 1 < Gait.First.Num() ? Gait.First[I + 1] : Gait.First[0] + Gait.Long;
		float Middle = (From + To) * 0.5f;
		for (const float Other : Others)
		{
			for (const float At : {Other, Other + Gait.Long})
			{
				// Only if it is somewhere sensible between the two.
				Middle = At > FMath::Lerp(From, To, 0.2f) && At < FMath::Lerp(From, To, 0.8f) ? At : Middle;
			}
		}
		Gait.Second.Add(Middle);
		// One that stays where it is does not know how fast it goes.
		const float Far = All / Gait.Long > 30.f ? FarBetween(Steps, From, FMath::Min(To, Gait.Long)) + FarBetween(Steps, 0.f, To - Gait.Long) : Natural * Blends.Tall * (To - From);
		Gait.Far.Add(FMath::Max(1.f, Far));
	}
}

float UCollapseAnimation::TimeAt(const FGait& Gait, float Phase)
{
	const int32 Count = FMath::Min(Gait.First.Num(), Gait.Second.Num());
	if (Count < 1)
	{
		return 0.f;
	}
	const float Whole = FMath::FloorToFloat(Phase);
	const float Part = Phase - Whole;
	const int32 I = FMath::Clamp(static_cast<int32>(Whole) % Count, 0, Count - 1);
	const float Next = I + 1 < Count ? Gait.First[I + 1] : Gait.First[0] + Gait.Long;
	const float Time = Part < 0.5f ? FMath::Lerp(Gait.First[I], Gait.Second[I], Part * 2.f) : FMath::Lerp(Gait.Second[I], Next, Part * 2.f - 1.f);
	return Time >= Gait.Long ? Time - Gait.Long : Time;
}

void UCollapseAnimation::Move(float Speed, float Along, float Across, bool bWalk)
{
	WantedSpeed = FMath::Max(0.f, Speed);
	if (WantedSpeed <= 0.f || FMath::Abs(Along) + FMath::Abs(Across) < 0.01f)
	{
		return; // stops the way it was going
	}
	bWantsWalk = bWalk;
	// The two nearest directions, each by how near it is.
	const float Aside = FMath::Atan2(FMath::Abs(Across), FMath::Abs(Along)) / UE_HALF_PI;
	WantedSides[0] = Along >= 0.f ? 1.f - Aside : 0.f;
	WantedSides[1] = Along >= 0.f ? 0.f : 1.f - Aside;
	WantedSides[2] = Across >= 0.f ? 0.f : Aside;
	WantedSides[3] = Across >= 0.f ? Aside : 0.f;
}

void UCollapseAnimation::Act(UAnimSequenceBase* What, float Rate, float Seconds, bool bWhole)
{
	UAnimSequence* Sequence = Cast<UAnimSequence>(What);
	if (!bReady || !Usable(Sequence))
	{
		return;
	}
	Kept.AddUnique(Sequence);
	if (Acts.Num() > 3)
	{
		Acts.RemoveAt(0);
	}
	FAct New;
	New.What = Sequence;
	New.Rate = Rate;
	New.Left = Seconds;
	New.bWhole = bWhole;
	New.bHolds = Seconds < 0.f;
	Acts.Add(New);
}

void UCollapseAnimation::Undo(float Seconds)
{
	if (Acts.Num() > 0)
	{
		FAct& Last = Acts.Last();
		Last.Rate = -Last.Time / FMath::Max(0.05f, Seconds);
		Last.Left = Seconds;
		Last.bHolds = false;
	}
}

void UCollapseAnimation::Rest()
{
	for (FAct& Each : Acts)
	{
		Each.bHolds = false;
		Each.bLeaving = true;
	}
}

void UCollapseAnimation::SetArm(bool bLeft, const FCollapseArm& Arm)
{
	Wanted[bLeft ? 0 : 1] = Arm;
}

void UCollapseAnimation::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!bReady)
	{
		return;
	}
	const float Delta = FMath::Clamp(DeltaSeconds, 0.f, 0.25f);

	// ---- Standing and walking
	const bool bMoves = WantedSpeed > 0.f;
	const bool bFresh = Moving <= 0.f && bMoves;
	const float Turned = bFresh ? 1.f : 1.f - FMath::Exp(-3.f * Delta / FMath::Max(0.01f, Blends.Turn));
	for (int32 I = 0; I < 4; ++I)
	{
		Sides[I] = FMath::Lerp(Sides[I], WantedSides[I], Turned);
	}
	Running = bFresh ? (bWantsWalk ? 0.f : 1.f) : FMath::FInterpConstantTo(Running, bWantsWalk ? 0.f : 1.f, Delta, 1.f / FMath::Max(0.01f, Blends.Gait));
	Moving = FMath::FInterpConstantTo(Moving, bMoves ? 1.f : 0.f, Delta, 1.f / FMath::Max(0.01f, Blends.Start));
	StandingFor = FMath::Fmod(StandingFor + Delta, FMath::Max(0.05f, Loops[0]->GetPlayLength()));

	const float Goes = Soft(Moving);
	const float Runs = Soft(Running);
	float Shares[8];
	float Far = 0.f;
	float Long = 0.f;
	for (int32 I = 0; I < 8; ++I)
	{
		const FGait& Gait = Gaits[I];
		Shares[I] = Sides[I % 4] * (I < 4 ? 1.f - Runs : Runs);
		const int32 Count = FMath::Max(1, Gait.Far.Num());
		const int32 Which = FMath::Clamp(static_cast<int32>(Strides) % Count, 0, Count - 1);
		Far += Shares[I] * (Gait.Far.IsValidIndex(Which) ? Gait.Far[Which] : 100.f);
		Long += Shares[I] * Gait.Long / static_cast<float>(Count);
	}
	// All of them are at the same point of the same step, and go by as fast as the ground does.
	const float Usual = 1.f / FMath::Max(0.05f, Long);
	const float Quick = FMath::Clamp(WantedSpeed * Blends.Tall / FMath::Max(1.f, Far), bMoves ? Blends.Slowest * Usual : 0.f, Blends.Fastest * Usual);
	Strides = FMath::Fmod(Strides + (Moving > 0.f ? Quick * Delta : 0.f), 840.f); // comes out even for any number of strides up to eight

	Mix.Standing.What = Loops[0];
	Mix.Standing.Time = StandingFor;
	Mix.Standing.Weight = 1.f - Goes;
	Mix.Loops.Reset();
	if (Mix.Standing.Weight > 0.001f)
	{
		Mix.Loops.Add(Mix.Standing);
	}
	for (int32 I = 0; I < 8; ++I)
	{
		if (Shares[I] * Goes > 0.001f)
		{
			FCollapsePart Part;
			Part.What = Loops[I + 1];
			Part.Time = TimeAt(Gaits[I], Strides);
			Part.Weight = Shares[I] * Goes;
			Mix.Loops.Add(Part);
		}
	}

	// ---- Everything else
	for (int32 I = 0; I < Acts.Num(); ++I)
	{
		FAct& Each = Acts[I];
		Each.Time = FMath::Clamp(Each.Time + Each.Rate * Delta, 0.f, Each.What->GetPlayLength());
		Each.Left -= Delta;
		if (I + 1 < Acts.Num())
		{
			// Something has come after it. It waits underneath until that is all there, and then goes.
			Each.bLeaving = Each.bLeaving || Acts[I + 1].Weight >= 1.f || Acts[I + 1].bLeaving;
		}
		else
		{
			Each.bLeaving = Each.bLeaving || (!Each.bHolds && Each.Left <= 0.f);
		}
		Each.Weight = FMath::Clamp(Each.Weight + (Each.bLeaving ? -Delta / FMath::Max(0.01f, Blends.Out) : Delta / FMath::Max(0.01f, Blends.In)), 0.f, 1.f);
	}
	Acts.RemoveAll([](const FAct& Each) { return Each.bLeaving && Each.Weight <= 0.f; });
	Mix.Acts.Reset();
	for (const FAct& Each : Acts)
	{
		FCollapsePart Part;
		Part.What = Each.What;
		Part.Time = Each.Time;
		Part.Weight = Soft(Each.Weight);
		Part.Legs = Each.bWhole ? 1.f : 1.f - Goes;
		Part.bLoop = false;
		Mix.Acts.Add(Part);
	}

	// ---- Arms
	const float Eased = 1.f - FMath::Exp(-3.f * Delta / FMath::Max(0.01f, Blends.Start));
	for (int32 I = 0; I < 2; ++I)
	{
		FCollapseArm& Arm = Mix.Arms[I];
		Arm.Out = FMath::Lerp(Arm.Out, Wanted[I].Out, Eased);
		Arm.Elbow = FMath::Lerp(Arm.Elbow, Wanted[I].Elbow, Eased);
		Arm.Lift = FMath::Lerp(Arm.Lift, Wanted[I].Lift, Eased);
		Arm.Still = FMath::Lerp(Arm.Still, Wanted[I].Still, Eased);
	}
}

// ---- On any thread ----------------------------------------------------------------

void FCollapseAnimationProxy::InitializeObjects(UAnimInstance* Owner)
{
	FAnimInstanceProxy::InitializeObjects(Owner);
	// Called before every update and before every pose, always on the game thread.
	if (const UCollapseAnimation* Animation = Cast<UCollapseAnimation>(Owner))
	{
		Mix = Animation->GetMix();
	}
}

void FCollapseAnimationProxy::ClearObjects()
{
	FAnimInstanceProxy::ClearObjects();
	Mix.Loops.Reset();
	Mix.Acts.Reset();
	Mix.Standing.What = nullptr;
}

bool FCollapseAnimationProxy::Evaluate(FPoseContext& Output)
{
	float Total = 0.f;
	for (const FCollapsePart& Part : Mix.Loops)
	{
		FPoseContext Pose(Output);
		if (Part.Weight <= 0.f || !Sample(Part, Pose))
		{
			continue;
		}
		Total += Part.Weight;
		if (Total <= Part.Weight)
		{
			Output.Pose.CopyBonesFrom(Pose.Pose);
			continue;
		}
		for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
		{
			Output.Pose[Bone].BlendWith(Pose.Pose[Bone], Part.Weight / Total);
		}
	}
	if (Total <= 0.f)
	{
		Output.ResetToRefPose();
	}
	for (const FCollapsePart& Part : Mix.Acts)
	{
		FPoseContext Pose(Output);
		if (Part.Weight > 0.001f && Sample(Part, Pose))
		{
			LayOver(Output.Pose, Pose.Pose, Part.Weight, Part.Legs);
		}
	}
	const bool bStill = Mix.Arms[0].Still > 0.001f || Mix.Arms[1].Still > 0.001f;
	FPoseContext Standing(Output);
	const bool bStands = bStill && Sample(Mix.Standing, Standing);
	for (int32 I = 0; I < 2; ++I)
	{
		MoveArm(Output.Pose, bStands ? &Standing.Pose : nullptr, Mix.Arms[I], I == 0);
	}
	Output.Pose.NormalizeRotations();
	return true;
}
