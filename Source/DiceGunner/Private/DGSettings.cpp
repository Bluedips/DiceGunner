#include "DGSettings.h"

const FDGWeaponUpgrade* UDGSettings::FindWeaponUpgrade(EDGWeaponNode Node) const
{
    return WeaponUpgrades.FindByPredicate([Node](const FDGWeaponUpgrade& Item) { return Item.Node == Node; });
}

const FDGWeaponFamily& UDGSettings::GetWeaponFamily(EDGWeaponFamily Family) const
{
    switch (Family)
    {
    case EDGWeaponFamily::Sniper: return Sniper;
    case EDGWeaponFamily::Shotgun: return Shotgun;
    case EDGWeaponFamily::AR: return AR;
    default: return Starter;
    }
}

UDGSettings::UDGSettings()
{
    Boss.Health = 380.f;
    Boss.Speed = 140.f;
    Boss.LighthouseDamage = 18.f;
    Boss.AttackInterval = 2.f;
    Boss.XP = 45;
    Boss.Salvage = 30;
    Boss.Size = 3.35f;
}
