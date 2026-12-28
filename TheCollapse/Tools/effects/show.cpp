// Films spells without Unreal: the game's own rules cast them, the game's own Effects.cpp says what there is to draw, and this draws it from
// where the game's camera is. The light and the colours are close to Unreal's, not the same. Tools/effects/film.py builds and runs it.
//   show <spell or a scene> <pictures.bin> <out.raw> <wide> <high> <frames a second> <seconds>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <string>
#include <vector>

#define private public
#include "Gameplay/Simulation.h"
#undef private
#include "Effects/Effects.h"

using namespace collapse;
using V = Vec3;

struct Picture { int Size = 0; std::vector<std::vector<float>> Mips; };
static std::map<std::string, Picture> Pictures;
struct Model { std::vector<V> P, N; std::vector<std::array<float, 6>> L; std::vector<int> F; };
static std::map<std::string, Model> Models;

static int W, H;
static std::vector<float> Colour, Depth;
static V Eye, Fwd, Rgt, Upw;
static float Lens;

static bool Project(const V& P, float& X, float& Y, float& Z)
{
	const V D = P - Eye;
	Z = D.Dot(Fwd);
	if (Z < 0.5f) return false;
	X = W * 0.5f + D.Dot(Rgt) / Z * Lens;
	Y = H * 0.5f - D.Dot(Upw) / Z * Lens;
	return true;
}

static const Model& Load(const std::string& Name)
{
	auto Found = Models.find(Name);
	if (Found != Models.end()) return Found->second;
	Model& M = Models[Name];
	std::ifstream In(std::string(CONTENT) + "/Models/" + Name + ".mesh", std::ios::binary);
	std::string B((std::istreambuf_iterator<char>(In)), {});
	if (B.size() < 12) { std::cerr << "no " << Name << "\n"; return M; }
	uint32_t C[2]; std::memcpy(C, B.data() + 4, 8);
	const auto Lin = [](unsigned char c) { return std::pow(c / 255.f, 2.2f); };
	for (uint32_t I = 0; I < C[0]; ++I)
	{
		const char* R = B.data() + 12 + I * 24; float P[3]; std::memcpy(P, R, 12);
		const signed char* N = reinterpret_cast<const signed char*>(R + 12); const unsigned char* K = reinterpret_cast<const unsigned char*>(R + 16);
		M.P.push_back({P[0] / 100, P[1] / 100, P[2] / 100}); M.N.push_back(V{float(N[0]), float(N[1]), float(N[2])}.Unit());
		M.L.push_back({Lin(K[0]), Lin(K[1]), Lin(K[2]), K[3] / 255.f, K[4] / 255.f, K[5] / 255.f});
	}
	const uint16_t* F = reinterpret_cast<const uint16_t*>(B.data() + 12 + C[0] * 24);
	for (uint32_t I = 0; I < C[1] * 3; ++I) M.F.push_back(F[I]);
	return M;
}

struct Light { V At; Effects::Tint C; float Strong, Reach; };
static std::vector<Light> Lights;

static void Shade(const V& P, const V& N, const float* Paint, float Glow, float Rough, float* Out, float Dim)
{
	float L[3] = {0.030f, 0.032f, 0.045f};
	const V E = (Eye - P).Unit();
	float S[3] = {0, 0, 0};
	for (const Light& O : Lights)
	{
		const V D = O.At - P; const float R2 = D.Dot(D);
		if (R2 > O.Reach * O.Reach) continue;
		const float Edge = 1.f - R2 / (O.Reach * O.Reach);
		const V U = D.Unit();
		const float Lit = std::max(0.f, N.Dot(U) * 0.85f + 0.15f) * O.Strong * Edge * Edge / (R2 + 0.5f) * 0.9f;
		const float Gloss = std::pow(std::max(0.f, N.Dot((U + E).Unit())), 40.f) * (1.f - Rough) * O.Strong * Edge * Edge / (R2 + 0.5f) * 1.5f;
		const float C[3] = {O.C.R, O.C.G, O.C.B};
		for (int K = 0; K < 3; ++K) L[K] += Lit * C[K], S[K] += Gloss * C[K];
	}
	for (int K = 0; K < 3; ++K) Out[K] = (Paint[K] * L[K] * Dim + S[K] * Dim + Paint[K] * Glow * 3.f);
}

static float Tex(const Picture& T, float U, float Vv, int C, int Mip = 0)
{
	const int S = T.Size >> Mip; const std::vector<float>& A = T.Mips[Mip];
	float X = U * S - 0.5f, Y = Vv * S - 0.5f; const int I = int(std::floor(X)), J = int(std::floor(Y)); X -= I; Y -= J;
	const auto At = [&](int a, int b) { a = ((a % S) + S) % S; b = ((b % S) + S) % S; return A[(size_t(b) * S + a) * 4 + C]; };
	return (At(I, J) * (1 - X) + At(I + 1, J) * X) * (1 - Y) + (At(I, J + 1) * (1 - X) + At(I + 1, J + 1) * X) * Y;
}

/** Where: X, Y and Z of the model go to these, and it is put At. */
static void DrawModel(const std::string& Name, const V& At, const V& Ax, const V& Ay, const V& Az, const char* Cover = nullptr, float Dim = 1.f, const float* Tint3 = nullptr)
{
	const Model& M = Load(Name);
	const Picture* T = Cover ? &Pictures[Cover] : nullptr;
	std::vector<std::array<float, 3>> S(M.P.size()); std::vector<V> Q(M.P.size()), Nn(M.P.size()); std::vector<char> Ok(M.P.size());
	for (size_t I = 0; I < M.P.size(); ++I)
	{
		Q[I] = At + Ax * M.P[I].X + Ay * M.P[I].Y + Az * M.P[I].Z;
		Nn[I] = (Ax.Unit() * M.N[I].X + Ay.Unit() * M.N[I].Y + Az.Unit() * M.N[I].Z).Unit();
		Ok[I] = Project(Q[I], S[I][0], S[I][1], S[I][2]);
	}
	for (size_t F = 0; F < M.F.size(); F += 3)
	{
		const int a = M.F[F], b = M.F[F + 1], c = M.F[F + 2];
		if (!Ok[a] || !Ok[b] || !Ok[c]) continue;
		const auto &A = S[a], &B = S[b], &C = S[c];
		const float Area = (B[0] - A[0]) * (C[1] - A[1]) - (B[1] - A[1]) * (C[0] - A[0]);
		if (std::fabs(Area) < 1e-4f) continue;
		const int X0 = std::max(0, int(std::min({A[0], B[0], C[0]}))), X1 = std::min(W - 1, int(std::max({A[0], B[0], C[0]})) + 1);
		const int Y0 = std::max(0, int(std::min({A[1], B[1], C[1]}))), Y1 = std::min(H - 1, int(std::max({A[1], B[1], C[1]})) + 1);
		for (int Y = Y0; Y <= Y1; ++Y) for (int X = X0; X <= X1; ++X)
		{
			const float px = X + 0.5f, py = Y + 0.5f;
			const float w1 = ((px - A[0]) * (C[1] - A[1]) - (py - A[1]) * (C[0] - A[0])) / Area, w2 = ((B[0] - A[0]) * (py - A[1]) - (B[1] - A[1]) * (px - A[0])) / Area, w0 = 1 - w1 - w2;
			if (w0 < 0 || w1 < 0 || w2 < 0) continue;
			const float Z = 1.f / (w0 / A[2] + w1 / B[2] + w2 / C[2]);
			float& D = Depth[size_t(Y) * W + X];
			if (Z >= D) continue;
			D = Z;
			const float k0 = w0 * Z / A[2], k1 = w1 * Z / B[2], k2 = w2 * Z / C[2];
			const V P = Q[a] * k0 + Q[b] * k1 + Q[c] * k2, N = (Nn[a] * k0 + Nn[b] * k1 + Nn[c] * k2).Unit();
			float Paint[3], Glow = M.L[a][3] * k0 + M.L[b][3] * k1 + M.L[c][3] * k2, Rough = M.L[a][5] * k0 + M.L[b][5] * k1 + M.L[c][5] * k2;
			for (int K = 0; K < 3; ++K) Paint[K] = (M.L[a][K] * k0 + M.L[b][K] * k1 + M.L[c][K] * k2) * (Tint3 ? Tint3[K] : 1.f);
			if (T)
			{
				const bool Flat = std::fabs(N.Z) > 0.6f; const float U = (Flat ? P.X : P.X + P.Y * 0.7f) / 3.f, Vv = (Flat ? P.Y : P.Z) / 3.f;
				for (int K = 0; K < 3; ++K) Paint[K] *= Tex(*T, U, Vv, K) * 1.6f;
				Glow = 0; Rough = 0.95f;
			}
			Shade(P, N, Paint, Glow, Rough, &Colour[(size_t(Y) * W + X) * 3], Dim);
		}
	}
}

static void DrawSheet(const Effects::Sheet& O, int Y0, int Y1)
{
	const Picture& T = Pictures[std::string("Fx_") + Effects::NameOf(O.What)];
	const int N = Effects::Across(O.What);
	const V Rr = O.Right * (O.Wide * 0.5f), Uu = O.Up * (O.High * 0.5f);
	const V Nrm = O.Right.Cross(O.Up);
	const bool Flat = std::fabs(Nrm.Z) > 0.99f;
	const V C[4] = {O.Middle - Rr + Uu, O.Middle + Rr + Uu, O.Middle + Rr - Uu, O.Middle - Rr - Uu};
	float X[4], Y[4], Z[4];
	for (int I = 0; I < 4; ++I) if (!Project(C[I], X[I], Y[I], Z[I])) return;
	const int a = std::max(0, int(std::min({X[0], X[1], X[2], X[3]}))), b = std::min(W - 1, int(std::max({X[0], X[1], X[2], X[3]})) + 1);
	const int c = std::max(Y0, int(std::min({Y[0], Y[1], Y[2], Y[3]}))), d = std::min(Y1 - 1, int(std::max({Y[0], Y[1], Y[2], Y[3]})) + 1);
	const float Cell = float(T.Size) / N, Shown = std::max(1.f, std::max(std::hypot(X[1] - X[0], Y[1] - Y[0]), std::hypot(X[3] - X[0], Y[3] - Y[0])));
	int Mip = std::max(0, std::min(int(T.Mips.size()) - 1, int(std::floor(std::log2(std::max(1.f, Cell / Shown)) + 0.3f))));
	const float Pd = O.Middle.Dot(Nrm);
	for (int y = c; y <= d; ++y) for (int x = a; x <= b; ++x)
	{
		const V Ray = (Fwd + Rgt * ((x + 0.5f - W * 0.5f) / Lens) - Upw * ((y + 0.5f - H * 0.5f) / Lens));
		const float Dn = Ray.Dot(Nrm); if (std::fabs(Dn) < 1e-5f) continue;
		const float t = (Pd - Eye.Dot(Nrm)) / Dn; if (t <= 0) continue;
		const V P = Eye + Ray * t - O.Middle;
		const float U = P.Dot(O.Right) / O.Wide + 0.5f, Vv = 0.5f - P.Dot(O.Up) / O.High;
		if (U < 0 || U > 1 || Vv < 0 || Vv > 1) continue;
		const float D = Depth[size_t(y) * W + x];
		float Soft = Flat ? (t < D + 0.03f ? 1.f : 0.f) : std::max(0.f, std::min(1.f, (D - t) / 0.30f));
		if (Soft <= 0) continue;
		const float Uu2 = (O.Frame % N + U) / N, Vv2 = (O.Frame / N + Vv) / N;
		const float A = Tex(T, Uu2, Vv2, 3, Mip) * O.Solid * Soft;
		const float S[3] = {O.Shine.R, O.Shine.G, O.Shine.B};
		float* Q = &Colour[(size_t(y) * W + x) * 3];
		for (int K = 0; K < 3; ++K) Q[K] = Q[K] * (1.f - A) + Tex(T, Uu2, Vv2, K, Mip) * S[K] * Soft;
	}
}

int main(int Count, char** Args)
{
	(void)Count;
	const std::string What = Args[1];
	{
		std::ifstream In(Args[2], std::ios::binary);
		int Many; In.read(reinterpret_cast<char*>(&Many), 4);
		for (int I = 0; I < Many; ++I)
		{
			char Name[64]; In.read(Name, 64); int S; In.read(reinterpret_cast<char*>(&S), 4);
			Picture& P = Pictures[Name]; P.Size = S; P.Mips.emplace_back(size_t(S) * S * 4);
			In.read(reinterpret_cast<char*>(P.Mips[0].data()), std::streamsize(P.Mips[0].size() * 4));
			while (S > 8)
			{
				const std::vector<float>& Big = P.Mips.back(); std::vector<float> Small(size_t(S / 2) * (S / 2) * 4);
				for (int y = 0; y < S / 2; ++y) for (int x = 0; x < S / 2; ++x) for (int k = 0; k < 4; ++k)
					Small[(size_t(y) * (S / 2) + x) * 4 + k] = 0.25f * (Big[(size_t(2 * y) * S + 2 * x) * 4 + k] + Big[(size_t(2 * y) * S + 2 * x + 1) * 4 + k] + Big[(size_t(2 * y + 1) * S + 2 * x) * 4 + k] + Big[(size_t(2 * y + 1) * S + 2 * x + 1) * 4 + k]);
				P.Mips.push_back(std::move(Small)); S /= 2;
			}
		}
	}
	W = std::atoi(Args[4]); H = std::atoi(Args[5]);
	const int Rate = std::atoi(Args[6]); const float Long = float(std::atof(Args[7]));
	Tuning T;
	for (std::string Area : [] { auto A = Tuning::RuleAreas(); A.push_back("Models"); A.push_back("Camera"); return A; }())
	{
		std::ifstream In(std::string(CONTENT) + "/Tuning/" + Area + ".ini"); std::string B((std::istreambuf_iterator<char>(In)), {});
		T.Load(Area, B);
	}
	Simulation S(T);
	S.StartRun(7, 0);
	S.Units.resize(1);
	Unit& Hero = S.Units[0];
	// A clearing in the rock.
	const Vec Middle = S.Map.CenterOf(S.Map.IndexAt({S.Map.CenterOf(int(S.Map.Cells.size()) / 2 + S.Map.Columns / 2)}));
	for (int I = 0; I < S.Map.Count(); ++I)
	{
		Cell& C = S.Map.Cells[I]; const Vec Off = S.Map.CenterOf(I) - Middle;
		C.Seen = true; C.Arena = C.Chamber = -1; C.SeenBy = 255;
		C.Kind = Off.Length() < 5.4f + 0.7f * std::sin(I * 1.7f) ? Tile::Floor : (I % 23 == 0 ? Tile::Gold : I % 31 == 0 ? Tile::Gem : Tile::Rock);
		C.Health = 3.f;
	}
	S.Map.Arenas.clear(); S.Map.Chambers.clear(); S.Map.Posts.clear();
	Hero.Pos = Middle + Vec{-1.7f, -1.7f};
	Hero.Health = Hero.MaxHealth = 500.f; Hero.Facing = Vec{1.f, 1.f}.Unit();
	HeroSheet& Sheet = S.Sheets[0];
	Sheet.Points[2] = 12; S.RefreshHero(Hero);
	const Vec Where[5] = {{1.1f, 1.1f}, {2.1f, 0.4f}, {0.3f, 2.2f}, {2.6f, 2.0f}, {1.6f, 3.1f}};
	const auto Beast = [&](Vec At) { Unit U = S.MakeHostile(UnitKind::Enemy, S.Cast.FindEnemy("Grub"), At); U.Health = U.MaxHealth = 60.f; U.Awake = true; U.StunFor = 99.f; S.Units.push_back(U); };
	for (const Vec& P : Where) Beast(Middle + P * 0.8f);
	int Spell = -1;
	for (int I = 0; I < int(S.Rules.Spells.size()); ++I) if (S.Rules.Spells[I].Id == What) Spell = I;
	Effects Fx; Fx.Setup(T, S.Rules);
	const float Tilt = T.Number("Camera", "View", "Tilt") * 3.14159265f / 180, Turn = T.Number("Camera", "View", "Turn") * 3.14159265f / 180;
	Fwd = {std::cos(Tilt) * std::cos(Turn), std::cos(Tilt) * std::sin(Turn), -std::sin(Tilt)}; Rgt = {-std::sin(Turn), std::cos(Turn), 0}; Upw = {std::sin(Tilt) * std::cos(Turn), std::sin(Tilt) * std::sin(Turn), std::cos(Tilt)};
	const float Far = 17.f; Lens = W * 0.5f / std::tan(T.Number("Camera", "View", "FieldOfView") * 0.5f * 3.14159265f / 180);
	FILE* Out = std::fopen(Args[3], "wb");
	const int Steps = 60 / Rate;
	std::vector<Event> Heard;
	for (int F = 0; F < int(Long * Rate); ++F)
	{
		for (int I = 0; I < Steps; ++I)
		{
			const int Tick = F * Steps + I;
			PlayerInput In;
			In.Aim = Middle + Vec{0.9f, 0.9f};
			S.TimeLeft = 100.f; S.SayingFor = 0; Sheet.Mana = Sheet.MaxMana = 999.f; Hero.Health = std::max(Hero.Health, 250.f);
			if (Tick == 12)
			{
				if (Spell >= 0)
				{
					const SpellKind K = S.Rules.Spells[Spell].Kind;
					if (K == SpellKind::Blink || K == SpellKind::Hop) In.Aim = Middle + Vec{1.9f, -0.6f};
					S.Conjure(S.Units[0], Spell, In.Aim);
				}
				if (What == "Staff") { Shot B; B.Id = 900; B.Pos = B.From = S.Units[0].Pos; B.Vel = S.Units[0].Facing * 6.f; B.Damage = 1; B.Life = 2; B.FromHero = B.Magic = true; S.Shots.push_back(B); }
				if (What == "Burning") for (Unit& U : S.Units) U.BurnFor = 5.f;
				if (What == "Frozen") for (Unit& U : S.Units) U.ChillFor = U.FrozenFor = 5.f;
				if (What == "Coals") for (int K = 0; K < 3; ++K) { Patch P; P.Pos = Middle + Vec{K * 1.6f - 1.f, 1.f - K * 0.8f}; P.Radius = 0.9f; P.Wait = 0.7f; P.Life = 4.f; S.Patches.push_back(P); }
			}
			const SpellKind K = Spell >= 0 ? S.Rules.Spells[Spell].Kind : SpellKind::Bolt;
			if (K == SpellKind::Haste || K == SpellKind::Slow || K == SpellKind::Light || K == SpellKind::Safe || K == SpellKind::Shield) { const float A = Tick * 0.035f; In.Move = Vec{std::cos(A), std::sin(A)}; }
			if (K == SpellKind::Arrows && Tick > 20 && Tick % 34 == 0)
			{
				Shot B; B.Id = 900 + Tick; B.Pos = B.From = S.Units[0].Pos; B.Vel = S.Units[0].Facing * 6.f; B.Damage = 1; B.Life = 2; B.FromHero = true; B.Coated = Spell; S.Shots.push_back(B);
			}
			S.Step(1.f / 60.f, In);
			for (const Event& E : S.TakeEvents()) Heard.push_back(E);
			S.Units[0].Facing = Vec{1.f, 1.f}.Unit();
		}
		Fx.Follow(S, Heard, 1.f / Rate); Heard.clear();
		Eye = V{Middle.X + 0.1f, Middle.Y + 0.1f, 0.4f} - Fwd * Far;
		Lights.clear();
		const Unit& Me = S.Units[0];
		Lights.push_back({{Me.Pos.X, Me.Pos.Y, 1.8f}, {1.f, 0.60f, 0.32f}, 6.5f, 7.5f});
		for (const auto& L : Fx.Lamps) Lights.push_back({L.At, L.Shine, L.Strength * 2.2f, L.Reach});
		Colour.assign(size_t(W) * H * 3, 0.f); Depth.assign(size_t(W) * H, 1e9f);
		const float Stone[3] = {0.55f, 0.53f, 0.6f};
		for (int I = 0; I < S.Map.Count(); ++I)
		{
			const Vec P = S.Map.CenterOf(I); if ((P - Middle).Length() > 9.5f) continue;
			const bool Solid = S.Map.Cells[I].Kind != Tile::Floor;
			const float A = float(I % 6) * 3.14159265f / 3;
			const V Ax{std::cos(A), std::sin(A), 0}, Ay{-std::sin(A), std::cos(A), 0};
			DrawModel((Solid ? "Block_Stone_" : "Floor_Stone_") + std::to_string(I % 3), {P.X, P.Y, 0}, Ax, Ay, {0, 0, 1}, Solid ? "StoneRock" : "StoneFloor", 1.f, Stone);
		}
		const auto Stand = [&](const Unit& U, const char* Name, std::initializer_list<const char*> Parts, float Grown)
		{
			const V Ax{U.Facing.X, U.Facing.Y, 0}, Ay{-U.Facing.Y, U.Facing.X, 0};
			for (const char* Part : Parts) DrawModel(std::string(Name) + Part, {U.Pos.X, U.Pos.Y, 0}, Ax * Grown, Ay * Grown, {0, 0, Grown}, nullptr, 1.8f);
		};
		if (Me.Alive)
		{
			const V Ax{-Me.Facing.Y, Me.Facing.X, 0}, Ay{-Me.Facing.X, -Me.Facing.Y, 0};
			for (const char* Bone : {"head", "pelvis", "spine_03", "spine_05", "thigh_l", "thigh_r", "calf_l", "calf_r", "foot_l", "foot_r", "clavicle_l", "clavicle_r", "upperarm_l", "upperarm_r", "lowerarm_l", "lowerarm_r"})
			{
				const std::string Name = std::string("Male_Mage_") + Bone;
				if (std::ifstream(std::string(CONTENT) + "/Models/" + Name + ".mesh")) DrawModel(Name, {Me.Pos.X, Me.Pos.Y, 0}, Ax * 0.62f, Ay * 0.62f, {0, 0, 0.62f}, nullptr, 1.8f);
			}
		}
		for (size_t I = 1; I < S.Units.size(); ++I) if (S.Units[I].Alive) Stand(S.Units[I], "Wolf_", {"Body"}, 0.8f);
		for (const Shot& B : S.Shots) if (B.Coated >= 0) DrawModel("Shot_Arrow", {B.Pos.X, B.Pos.Y, 0.5f}, V{B.Vel.X, B.Vel.Y, 0}.Unit(), V{-B.Vel.Y, B.Vel.X, 0}.Unit(), {0, 0, 1}, nullptr, 2.f);
		for (const Effects::Body& B : Fx.Bodies)
		{
			const V X = B.Ahead.Unit(), Z0 = (B.Up - X * B.Up.Dot(X)).Unit();
			const bool Stands = B.What == Lump::Crystals0 || B.What == Lump::Crystals1;
			const V Z = Stands ? B.Up.Unit() : Z0, Xx = Stands ? (B.Ahead - Z * B.Ahead.Dot(Z)).Unit() : X;
			DrawModel(std::string("Fx_") + Effects::NameOf(B.What), B.At, Xx * B.Size.X, Z.Cross(Xx) * B.Size.Y, Z * B.Size.Z);
		}
		#pragma omp parallel for schedule(dynamic)
		for (int Band = 0; Band < 16; ++Band) for (const Effects::Sheet& O : Fx.Sheets) DrawSheet(O, H * Band / 16, H * (Band + 1) / 16);
		std::fwrite(Colour.data(), 4, Colour.size(), Out);
		if (F % Rate == 0) std::fprintf(stderr, "%s %d: %zu pictures, %zu solid, %zu lights\n", What.c_str(), F, Fx.Sheets.size(), Fx.Bodies.size(), Fx.Lamps.size());
	}
	std::fclose(Out);
	return 0;
}
