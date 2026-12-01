#include "RLWeaponData.h"

#define LOCTEXT_NAMESPACE "RiftlineWeapons"

namespace RLWeapons
{
	static TArray<FRLWeaponStats> BuildTable()
	{
		TArray<FRLWeaponStats> Table;

		// 0: Fusil automatico de uso general.
		{
			FRLWeaponStats W;
			W.DisplayName = LOCTEXT("Kestrel", "KESTREL AR");
			W.Damage = 16.f;
			W.HeadshotMultiplier = 1.75f;
			W.RoundsPerMinute = 630.f;
			W.bAutomatic = true;
			W.MagazineSize = 24;
			W.StartingReserve = 144;
			W.ReloadTime = 2.1f;
			W.RecoilPattern.Init(FVector2D(0.0, 0.45), 6);
			for (int32 Shot = 0; Shot < 8; ++Shot)
			{
				W.RecoilPattern.Emplace(0.18, 0.35);
			}
			W.RecoilPattern.Emplace(-0.22, 0.30);
			W.RecoilRecoverySpeed = 12.f;
			W.AdsFov = 68.f;
			W.AccentColor = FLinearColor(0.95f, 0.45f, 0.1f);
			W.MeshPath = TEXT("/Game/Models/SM_KestrelAR/SM_KestrelAR.SM_KestrelAR");
			W.MeshScale = FVector(0.22f);
			W.MeshOffset = FVector(0.f, 0.f, -5.6f); // pivote en la base: centrar en altura
			W.MuzzleOffset = FVector(11.f, 0.f, 2.f);
			Table.Add(W);
		}

		// 1: Escopeta de accion de bombeo.
		{
			FRLWeaponStats W;
			W.DisplayName = LOCTEXT("Anvil", "ANVIL SG");
			W.Damage = 10.f;
			W.HeadshotMultiplier = 1.5f;
			W.RoundsPerMinute = 70.f;
			W.Pellets = 9;
			W.bAutomatic = false;
			W.MagazineSize = 5;
			W.StartingReserve = 30;
			W.ReloadTime = 2.6f;
			W.Range = 2200.f;
			W.PelletSpreadDeg = 3.f;
			W.RecoilPattern.Emplace(0.3, 3.0);
			W.RecoilRecoverySpeed = 20.f;
			W.AdsFov = 80.f;
			W.AccentColor = FLinearColor(0.15f, 0.75f, 0.85f);
			W.MeshPath = TEXT("/Game/Models/SM_AnvilSG/SM_AnvilSG.SM_AnvilSG");
			W.MeshScale = FVector(0.24f);
			W.MeshOffset = FVector(0.f, 0.f, -3.7f);
			W.MuzzleOffset = FVector(12.f, 0.f, 1.f);
			Table.Add(W);
		}

		// 2: Subfusil de alta cadencia.
		{
			FRLWeaponStats W;
			W.DisplayName = LOCTEXT("Wasp", "WASP SMG");
			W.Damage = 12.f;
			W.HeadshotMultiplier = 1.5f;
			W.RoundsPerMinute = 900.f;
			W.bAutomatic = true;
			W.MagazineSize = 28;
			W.StartingReserve = 168;
			W.ReloadTime = 1.7f;
			W.Range = 4500.f;
			W.RecoilPattern.Reserve(W.MagazineSize);
			for (int32 Shot = 0; Shot < W.MagazineSize; ++Shot)
			{
				W.RecoilPattern.Emplace(Shot % 2 == 0 ? 0.15 : -0.15, 0.30);
			}
			W.RecoilRecoverySpeed = 14.f;
			W.AdsFov = 74.f;
			W.AccentColor = FLinearColor(0.55f, 0.9f, 0.2f);
			W.MeshPath = TEXT("/Game/Models/SM_WaspSMG/SM_WaspSMG.SM_WaspSMG");
			W.MeshScale = FVector(0.19f);
			W.MeshOffset = FVector(0.f, 0.f, -5.f);
			W.MuzzleOffset = FVector(9.5f, 0.f, 1.5f);
			Table.Add(W);
		}

		// 3: Pistola semiautomatica.
		{
			FRLWeaponStats W;
			W.DisplayName = LOCTEXT("Volt", "VOLT P9");
			W.Damage = 21.f;
			W.HeadshotMultiplier = 2.f;
			W.RoundsPerMinute = 400.f;
			W.bAutomatic = false;
			W.MagazineSize = 12;
			W.StartingReserve = 72;
			W.ReloadTime = 1.4f;
			W.Range = 6000.f;
			W.RecoilPattern.Emplace(0.05, 1.1);
			W.RecoilRecoverySpeed = 18.f;
			W.AdsRecoilMultiplier = 0.8f;
			W.AdsFov = 78.f;
			W.AccentColor = FLinearColor(0.9f, 0.15f, 0.6f);
			W.MeshPath = TEXT("/Game/Models/SM_VoltPistol/SM_VoltPistol.SM_VoltPistol");
			W.MeshScale = FVector(0.16f);
			W.MeshOffset = FVector(0.f, 0.f, -5.9f);
			W.MuzzleOffset = FVector(8.f, 0.f, 3.5f);
			Table.Add(W);
		}

		return Table;
	}

	const TArray<FRLWeaponStats>& GetTable()
	{
		static const TArray<FRLWeaponStats> Table = BuildTable();
		return Table;
	}

	const FRLWeaponStats& Get(int32 Index)
	{
		const TArray<FRLWeaponStats>& Table = GetTable();
		return Table[FMath::Clamp(Index, 0, Table.Num() - 1)];
	}
}

#undef LOCTEXT_NAMESPACE
