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
			W.HipSpread = 2.2f;
			W.AdsSpread = 0.3f;
			W.RecoilPitch = 0.42f;
			W.RecoilYaw = 0.16f;
			W.AdsFov = 68.f;
			W.AccentColor = FLinearColor(0.95f, 0.45f, 0.1f);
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
			W.HipSpread = 5.5f;
			W.AdsSpread = 4.f;
			W.MovingSpreadBonus = 0.5f;
			W.AirSpreadBonus = 1.f;
			W.BloomPerShot = 0.f;
			W.RecoilPitch = 3.2f;
			W.RecoilYaw = 0.6f;
			W.AdsFov = 80.f;
			W.AccentColor = FLinearColor(0.15f, 0.75f, 0.85f);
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
			W.HipSpread = 2.f;
			W.AdsSpread = 0.6f;
			W.MovingSpreadBonus = 0.6f;
			W.BloomPerShot = 0.15f;
			W.RecoilPitch = 0.3f;
			W.RecoilYaw = 0.25f;
			W.AdsFov = 74.f;
			W.AccentColor = FLinearColor(0.55f, 0.9f, 0.2f);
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
