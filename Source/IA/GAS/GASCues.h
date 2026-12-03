// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayCueNotify_Static.h"
#include "GASCues.generated.h"

/**
 *  GameplayCue de impacto (GameplayCue.Damage.Hit).
 *  Lo dispara GE_BaseDamage en el objetivo: chispazo de fuego en el punto de impacto.
 */
UCLASS()
class IA_API UGC_DamageHit : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	UGC_DamageHit();

	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

	UPROPERTY(EditDefaultsOnly, Category="Cue")
	TSoftObjectPtr<class UNiagaraSystem> HitFX;
};

/**
 *  GameplayCue de muerte (GameplayCue.Character.Death).
 *  Lo ejecuta el personaje al llegar a 0 de Health: humo/fuego grande.
 */
UCLASS()
class IA_API UGC_Death : public UGameplayCueNotify_Static
{
	GENERATED_BODY()

public:
	UGC_Death();

	virtual bool OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const override;

	UPROPERTY(EditDefaultsOnly, Category="Cue")
	TSoftObjectPtr<class UNiagaraSystem> DeathFX;
};

/**
 *  El GameplayCueManager solo descubre Cues que son assets Blueprint.
 *  Para no depender del editor, los actores (IGameplayCueInterface) enrutan aqui
 *  el tag recibido hacia el Cue nativo correspondiente.
 */
namespace GASCues
{
	IA_API void Route(AActor* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters);
}
