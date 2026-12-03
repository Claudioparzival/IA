// Fill out your copyright notice in the Description page of Project Settings.

#include "GASCues.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NativeGameplayTags.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "Engine/Engine.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_GameplayCue_Damage_Hit, "GameplayCue.Damage.Hit");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_GameplayCue_Character_Death, "GameplayCue.Character.Death");

namespace
{
	/** Lanza un Niagara en Location y lo apaga despues de Lifetime segundos (los fuegos del pack son en loop) */
	void SpawnTimedFX(UWorld* World, UNiagaraSystem* System, const FVector& Location, float Scale, float Lifetime)
	{
		if (!World || !System)
		{
			return;
		}

		UNiagaraComponent* Comp = UNiagaraFunctionLibrary::SpawnSystemAtLocation(World, System, Location, FRotator::ZeroRotator, FVector(Scale), true);
		if (Comp)
		{
			FTimerHandle Handle;
			World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(Comp, [Comp]() { Comp->Deactivate(); }), Lifetime, false);
		}
	}

	FVector GetCueLocation(const AActor* Target, const FGameplayCueParameters& Parameters)
	{
		if (const FHitResult* Hit = Parameters.EffectContext.GetHitResult())
		{
			if (Hit->GetActor() == Target)
			{
				return Hit->ImpactPoint;
			}
		}
		if (!Parameters.Location.IsNearlyZero())
		{
			return Parameters.Location;
		}
		return Target ? Target->GetActorLocation() : FVector::ZeroVector;
	}
}

// ---------------------------------------------------------------------------------------------

UGC_DamageHit::UGC_DamageHit()
{
	GameplayCueTag = TAG_GameplayCue_Damage_Hit;
	HitFX = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Medium.NS_Fire_Medium")));
}

bool UGC_DamageHit::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	if (!MyTarget)
	{
		return false;
	}

	SpawnTimedFX(MyTarget->GetWorld(), HitFX.LoadSynchronous(), GetCueLocation(MyTarget, Parameters), 0.5f, 0.6f);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::Magenta, FString::Printf(TEXT("GameplayCue.Damage.Hit -> %s"), *MyTarget->GetName()));
	}
	return true;
}

// ---------------------------------------------------------------------------------------------

UGC_Death::UGC_Death()
{
	GameplayCueTag = TAG_GameplayCue_Character_Death;
	DeathFX = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Big_Smoke.NS_Fire_Big_Smoke")));
}

bool UGC_Death::OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const
{
	if (!MyTarget)
	{
		return false;
	}

	SpawnTimedFX(MyTarget->GetWorld(), DeathFX.LoadSynchronous(), MyTarget->GetActorLocation() - FVector(0.f, 0.f, 80.f), 0.6f, 2.5f);

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Red, FString::Printf(TEXT("GameplayCue.Character.Death -> %s"), *MyTarget->GetName()));
	}
	return true;
}

// ---------------------------------------------------------------------------------------------

void GASCues::Route(AActor* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters)
{
	if (GameplayCueTag.MatchesTagExact(TAG_GameplayCue_Damage_Hit))
	{
		GetMutableDefault<UGC_DamageHit>()->HandleGameplayCue(Self, EventType, Parameters);
	}
	else if (GameplayCueTag.MatchesTagExact(TAG_GameplayCue_Character_Death))
	{
		GetMutableDefault<UGC_Death>()->HandleGameplayCue(Self, EventType, Parameters);
	}
}
