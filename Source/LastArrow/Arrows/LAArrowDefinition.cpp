#include "Arrows/LAArrowDefinition.h"

void ULAArrowDefinition::ApplyTo(FLAArrowPayload& Payload, const TArray<FLAStatModifier>& RunModifiers) const
{
	TArray<FLAStatModifier> All = Modifiers;
	All.Append(RunModifiers);

	Payload.bHasDefinition = true;
	Payload.ProjectileKind = uint8(ProjectileKind);
	Payload.HitKnockback = HitKnockback;
	Payload.Color = Color;
	Payload.FxKind = ImpactFx;
	Payload.DirectDamageFactor = DirectDamageFactor;
	Payload.BurnDps = FMath::Max(Payload.BurnDps, BurnDps);
	Payload.BurnDuration = FMath::Max(Payload.BurnDuration, BurnDuration);
	Payload.SlowFactor = SlowFactor;
	Payload.SlowDuration = SlowDuration;
	Payload.ExplosionRadius = ExplosionRadius;
	Payload.ExplosionDamage = ExplosionDamage;
	if (Element != ELAElement::None)
	{
		Payload.Element = Element;
	}
	Payload.PierceLeft += PierceCount;
	Payload.PierceDamageFalloff = PierceDamageFalloff;
	Payload.RicochetsLeft += RicochetCount;
	if (RicochetCount > 0)
	{
		Payload.RicochetRadius = RicochetRadius;
		Payload.RicochetDamageFalloff = RicochetDamageFalloff;
	}
	Payload.SplitCount += SplitCount;
	Payload.SplitGenerations = FMath::Max(Payload.SplitGenerations, SplitCount > 0 ? SplitGenerations : 0);
	Payload.SplitDamageFactor = SplitDamageFactor;
	Payload.SplitConeDeg = SplitConeDeg;
	Payload.ChainJumps += ChainJumps;
	Payload.ChainDamage = FMath::Max(Payload.ChainDamage, ChainDamage);
	Payload.ChainRadius = ChainRange;
	Payload.StunChance = FMath::Max(Payload.StunChance, StunChance);
	Payload.StunDuration = StunDuration;
	Payload.BleedDps = FMath::Max(Payload.BleedDps, BleedDps);
	Payload.BleedDuration = FMath::Max(Payload.BleedDuration, BleedDuration);
	Payload.bBleedSpreads = Payload.bBleedSpreads || bBleedSpreads;
	Payload.FreezeChance = FMath::Max(Payload.FreezeChance, FreezeChance);
	Payload.FreezeDuration = FreezeDuration;
	Payload.ExplosionKnockback = ExplosionKnockback;
	Payload.ExplosionBurnDps = ExplosionBurnDps;
	Payload.MagnetRadius = MagnetRadius;
	Payload.MagnetStrength = MagnetStrength;

	ResolveModifiers(Payload, All);
}

void ULAArrowDefinition::ResolveModifiers(FLAArrowPayload& Payload, const TArray<FLAStatModifier>& All)
{
	using namespace LAStats;
	Payload.Damage = Resolve(Payload.Damage, All, ELAStat::Damage);
	Payload.BurnDps = Resolve(Payload.BurnDps, All, ELAStat::DotDamage);
	Payload.BleedDps = Resolve(Payload.BleedDps, All, ELAStat::DotDamage);
	Payload.BurnDuration = Resolve(Payload.BurnDuration, All, ELAStat::StatusDuration);
	Payload.BleedDuration = Resolve(Payload.BleedDuration, All, ELAStat::StatusDuration);
	Payload.SlowDuration = Payload.SlowDuration > 0.f ? Resolve(Payload.SlowDuration, All, ELAStat::StatusDuration) : 0.f;
	Payload.FreezeDuration = Resolve(Payload.FreezeDuration, All, ELAStat::StatusDuration);
	Payload.ExplosionRadius = Payload.ExplosionRadius > 0.f ? Resolve(Payload.ExplosionRadius, All, ELAStat::ExplosionRadius) : 0.f;
	Payload.ExplosionDamage = Payload.ExplosionDamage > 0.f ? Resolve(Payload.ExplosionDamage, All, ELAStat::ExplosionDamage) : 0.f;
	Payload.PierceLeft = ResolveCount(float(Payload.PierceLeft), All, ELAStat::PierceCount);
	Payload.RicochetsLeft = ResolveCount(float(Payload.RicochetsLeft), All, ELAStat::RicochetCount);
	Payload.RicochetDamageFalloff = FMath::Clamp(Resolve(Payload.RicochetDamageFalloff, All, ELAStat::RicochetDamage), 0.f, 2.f);
	Payload.SplitCount = ResolveCount(float(Payload.SplitCount), All, ELAStat::SplitCount);
	if (Payload.SplitCount > 0 && Payload.SplitGenerations <= 0)
	{
		Payload.SplitGenerations = 1;
	}
	Payload.ChainJumps = ResolveCount(float(Payload.ChainJumps), All, ELAStat::ChainJumps);
	Payload.ChainRadius = Resolve(Payload.ChainRadius, All, ELAStat::ChainRange);
	Payload.CritChance = FMath::Clamp(Resolve(Payload.CritChance, All, ELAStat::CritChance), 0.f, 1.f);
	Payload.CritMultiplier = Resolve(Payload.CritMultiplier, All, ELAStat::CritMultiplier);
	Payload.RangeMultiplier = Resolve(Payload.RangeMultiplier, All, ELAStat::Range);

	// Bedingte Schadens-Modifikatoren erst beim Treffer, wenn der Status des Ziels bekannt ist
	Payload.ConditionalDamage.Reset();
	for (const FLAStatModifier& Mod : All)
	{
		if (Mod.Stat == ELAStat::Damage && Mod.RequiredStatus != 0)
		{
			Payload.ConditionalDamage.Add(Mod);
		}
	}
}
