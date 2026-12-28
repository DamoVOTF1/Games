// Draws the floor: blocks, ore, clutter, gates, lava, loot, shots, warnings, sparks, smoke and all the lights.
#pragma once

#include "CoreMinimal.h"
#include "Effects/Effects.h"
#include "GameFramework/Actor.h"
#include "Gameplay/Simulation.h"
#include "CollapseWorldModel.generated.h"

class ACollapseCharacterModel;
class UDirectionalLightComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UPointLightComponent;
class UStaticMesh;
class UStaticMeshComponent;

UCLASS()
class ACollapseWorldModel : public AActor
{
	GENERATED_BODY()

public:
	ACollapseWorldModel();

	/** Throws away the old floor and draws the new one. */
	void ShowFloor(const collapse::Tuning& Tune, const collapse::Simulation& Sim);
	/** Catches up with one frame of the simulation. HighlightCell is the block under the cursor, or -1. */
	void Follow(const collapse::Tuning& Tune, const collapse::Simulation& Sim, const std::vector<int>& ChangedCells,
		const std::vector<collapse::Event>& Events, int32 HighlightCell, float DeltaSeconds);
	void Clear();
	/** Reads the few numbers players can change in the options. */
	void Restyle(const collapse::Tuning& Tune);
	/** Stands a copy of the hero somewhere out of the way, dressed the same, and lights it. Returns where, for the camera.
	    Turned is how far round the player has turned them, in degrees. */
	FVector ShowPortrait(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float Turned, float DeltaSeconds);
	/** Puts the torch somewhere other than over the player, for the start screen. */
	void MoveTorch(const FVector& To) { TorchSpot = To; }

private:
	static constexpr int32 Blocks = 4;
	static constexpr int32 Obsidians = 3;
	static constexpr int32 Pavings = 3;
	static constexpr int32 Relics = 3; // sorts of thing each boss leaves about
	static constexpr int32 Rooms = 4;  // boss rooms on a floor that can have their own, and as many of the walled ones
	static constexpr int32 Bricks = 3; // of each of the three kinds of wall
	static constexpr int32 PlainLumps = 4; // of dirt, and as many of sand
	static constexpr int32 Lumps = PlainLumps + 3; // the last three have something in them that somebody lost
	static constexpr int32 PropKinds = 6;
	static constexpr int32 Pairs = 2;

	/** Each look is one model with one material, drawn many times over. */
	enum ELook
	{
		Block,
		Gold = Block + Blocks,
		Gem = Gold + Blocks,
		Floor = Gem + Blocks,
		Prop = Floor + Pavings,
		Timber = Prop + PropKinds,
		GlowProp = Timber + Pairs,
		Bedrock = GlowProp + Pairs,
		Dirt = Bedrock + Obsidians,
		Sand = Dirt + Lumps,
		SoilFloor = Sand + Lumps, // where dirt was, then where sand was
		Relic = SoilFloor + 2,
		Brick = Relic + Relics * Rooms * 2,
		FrontDoor = Brick + Bricks * 3, // one for each kind of wall
		Doorway = FrontDoor + 3,        // and once it is open
		Porch = Doorway + 3,            // what is outside it
		Unseen = Porch + 3,
		Stakes, Lava, ExitArch,
		// From here on the copies are placed again every frame.
		FirstMoving,
		Arrow = FirstMoving, Returning, Ticket, Snowball, ThrownBird, MoleHill, Orb, Fire, EnemyShot, Highlight, Chip, GoldChip, GemChip, Boulder,
		FxSolid, // in the order of collapse::Lump
		LastFxSolid = FxSolid + collapse::Effects::Lumps - 1,
		// Pictures that shine. Each copy has its own colour.
		FirstHaze,
		Soft = FirstHaze, Smoke, Portal, Ring, Cobweb,
		Fx, // what spells are made of, in the order of collapse::Art
		LastFx = Fx + collapse::Effects::Arts - 1,
		LookCount
	};

	struct FPiece
	{
		int32 Look;
		int32 Instance;
	};

	/** A bit of flying rubble. */
	struct FRubble
	{
		FVector Pos;
		FVector Vel;
		FRotator Turn;
		float Life;
		float Size;
		int32 Look;
	};

	/** A spark, a puff of smoke or a speck of dust. */
	struct FPuff
	{
		FVector Pos;
		FVector Vel;
		FLinearColor Colour;
		float Life;
		float Span;      // how long it lasts in all
		float Size;
		float Grow;      // units a second
		float Fall;      // how hard it is pulled down; negative rises
		int32 Look;
		bool bLit;       // only shows in the torchlight
		bool bFlat = false; // lies on the ground instead of facing the camera
	};

	/** Something that gives off light. The nearest few get a real light each. */
	struct FLamp
	{
		FVector Pos;
		FLinearColor Colour;
		float Strength;
		float Reach;
	};

	void MakeLooks(const collapse::Tuning& Tune);
	void DressLooks(const collapse::Tuning& Tune, const collapse::Simulation& Sim);
	void AddLook(int32 Look, bool bShadow);
	void Shape(int32 Look, const FString& Model);
	/** Gives a look one of the textures, with a shade over it. */
	void TextureLook(const collapse::Tuning& Tune, int32 Look, const char* Theme, const char* Shade, const char* TextureKey);
	void PaintLook(const collapse::Tuning& Tune, int32 Look, const FLinearColor& Colour, float Glow = 0.f);
	void SculptLook(const collapse::Tuning& Tune, int32 Look, float Glow, const FLinearColor& Tint = FLinearColor::White);
	void HazeLook(const collapse::Tuning& Tune, int32 Look, const TCHAR* Picture, float Spin);

	void AddPiece(int32 Cell, int32 Look, const FTransform& Where);
	void DrawCell(const collapse::FloorMap& Map, int32 Cell);
	void DrawClutter(const collapse::FloorMap& Map, int32 Cell, const FVector& At);
	void RemoveCell(int32 Cell);

	void Burst(collapse::Vec At, float Up, int32 Look, int32 Count, float Force = 1.f);
	void Puff(const FVector& At, const FVector& Vel, const FLinearColor& Colour, float Span, float Size, float Grow, float Fall, int32 Look, bool bLit = false);
	void Sparks(collapse::Vec At, float Up, const FLinearColor& Colour, int32 Count, float Force = 1.f);
	void Dust(collapse::Vec At, int32 Count, float Size);
	void DrawHaze(int32 Look, const FVector& At, const FQuat& Turn, float Size, const FLinearColor& Colour);

	/** A light that is gone again in a moment. */
	void Flash(const FVector& At, const FLinearColor& Colour, float Strength, float Reach, float Span);
	/** A ring that spreads over the ground. */
	void Shockwave(const FVector& At, const FLinearColor& Colour, float Radius, float Span);
	/** The streak a weapon leaves, which grows with the skill behind it. */
	/** Everything that Effects.cpp has thought of for this frame. */
	void ShowSpells(const collapse::Simulation& Sim, const std::vector<collapse::Event>& Events, float DeltaSeconds);
	void FxLook(const collapse::Tuning& Tune, collapse::Art Which);
	void ShowSwing(const collapse::Simulation& Sim);
	void ShowUltimate(const collapse::Simulation& Sim, int32 Skill);
	void ShowEvents(const collapse::Simulation& Sim, const std::vector<collapse::Event>& Events);
	void FollowTorch(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds);
	void FollowUnits(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds);
	static bool IsBlessed(const collapse::Simulation& Sim, const collapse::Unit& Hero);
	void FollowFurniture(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds);
	/** Somebody leaves in a burst of light instead of falling down. */
	void SeeOff(int32 Unit);
	/** One item in the air at At, turning, in the light of its tier. */
	void ShowItem(const collapse::Tuning& Tune, const collapse::Simulation& Sim, int32 Id, int32 Item, const FVector& At, float Up, float Light);
	void FollowLoot(const collapse::Tuning& Tune, const collapse::Simulation& Sim);
	/** Clothes and weapon, going by what is worn and held. */
	void DressHero(ACollapseCharacterModel& Body, const collapse::Tuning& Tune, const collapse::Simulation& Sim, const collapse::Unit& Unit);
	/** Bits of the roof coming down, and in the end the whole of it. */
	void FollowRoof(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds);
	/** Works out where every block of the roof will land. */
	void BringDown(const collapse::Simulation& Sim);
	/** Brings the gate of a boss's cave up out of the ground, with everybody looking. */
	void RaiseGate(const collapse::Tuning& Tune, const collapse::Simulation& Sim);
	/** Works out where things lie about a boss's room, or a walled one. They are there to be seen from the start. */
	void FurnishRoom(const collapse::Tuning& Tune, const collapse::Simulation& Sim, int32 Room, bool bWalled);
	void FollowShots(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds);
	void FollowAir(const collapse::Simulation& Sim, float DeltaSeconds);
	void PlaceLamps(const collapse::Simulation& Sim);

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Looks;

	UPROPERTY()
	TMap<int32, TObjectPtr<ACollapseCharacterModel>> Bodies;

	/** The hero on the character screen. */
	UPROPERTY()
	TObjectPtr<ACollapseCharacterModel> Portrait;

	/** Bodies of the fallen, which remove themselves after a while. */
	UPROPERTY()
	TArray<TObjectPtr<ACollapseCharacterModel>> Corpses;

	/** What lies on the ground, by the id of the drop. */
	UPROPERTY()
	TMap<int32, TObjectPtr<UStaticMeshComponent>> LootBodies;

	/** One for each of the map's posts. Null for those there is nothing to see of. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Furnishings;
	/** One for each walled room. It comes off when somebody gets in. */
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Roofs;
	TArray<float> RoofGone; // seconds since it came off
	void ShowRoofs(const collapse::Tuning& Tune, const collapse::Simulation& Sim, float DeltaSeconds);

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Sun;

	UPROPERTY()
	TObjectPtr<UDirectionalLightComponent> Fill;

	UPROPERTY()
	TObjectPtr<UPointLightComponent> Torch;

	/** Only falls on people and monsters, from the camera's side, so they stand out from the rock. */
	UPROPERTY()
	TObjectPtr<UPointLightComponent> Limelight;

	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> LampLights;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Mist;

	/** One thing of a boss's, on the cell it is in. */
	struct FRelic
	{
		int32 Look = 0;
		FTransform Where;
		FLinearColor Light;
		bool bLit = false;
	};
	TMap<int32, FRelic> Lying;
	float Dimmed = 1.f; // how much of the torch is getting out
	int32 GateRoom = -1; // the arena whose gate is on its way up, or -1
	float GateUp = 1.f;  // and how far it has got
	TArray<TArray<FPiece>> Pieces; // what is drawn in each cell
	TMap<int32, FLamp> CellLamps;  // lamps that belong to a cell
	TArray<FLamp> Lamps;           // everything giving off light this frame
	/** A lamp that burns out. */
	struct FFlash
	{
		FLamp Lamp;
		float Life;
		float Span;
	};

	/** A block of the roof, when the time is up. */
	struct FFalling
	{
		collapse::Vec At;
		float LandsAt; // seconds after it starts
		float Tall;
		float Turn;
		bool bLanded;
	};

	TArray<FFalling> Roof;
	float RoofClock = -1.f; // seconds since it started to come down, or -1
	float RoofLasts = 1.f;
	bool bStudio = false; // whether there is a floor under the portrait yet
	TArray<FFlash> Flashes;
	collapse::Effects Spells;
	TArray<FLinearColor> SkillColours; // in the order of Skills.ini
	bool bHeldReady = false;           // the attack key has been down long enough
	TArray<FRubble> Rubble;
	TArray<FPuff> Puffs;
	FQuat FacingCamera = FQuat::Identity;
	FVector TorchAt = FVector::ZeroVector;
	collapse::Biome Theme = collapse::Biome::Stone;
	FLinearColor LavaColour = FLinearColor::Red;
	FLinearColor GlowColour = FLinearColor::White;
	FLinearColor GemColour = FLinearColor::White;
	FLinearColor ExitColour = FLinearColor::Green;
	FLinearColor MagicColour = FLinearColor::Blue;
	FLinearColor EnemyColour = FLinearColor::Red;
	FLinearColor DustColour = FLinearColor::Gray;
	FLinearColor MoteColour = FLinearColor::White;
	float MoteRise = 0.f;
	int32 MoteCount = 0;
	float ClutterShare = 0.f;
	float LampPower = 1.f;
	int32 StartCell = -1;
	float TorchReach = 650.f;
	TOptional<FVector> TorchSpot;
	int32 LampCount = 0;
	collapse::Vec MetAt; // where the boss with its card up is
	float Meeting = 0.f; // 1 while the light is on that boss instead of the player
	bool bTorchPlaced = false;
	float Flicker = 0.f;
	float Clock = 0.f;
	float Gloomy = 1.f; // what the bats leave of the torch
	float SpinsAt = 0.f; // degrees a second, for what is thrown and comes back
};
