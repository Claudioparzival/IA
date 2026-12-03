// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "GA_Sprint.generated.h"

/**
 *  Habilidad de correr: sube MaxWalkSpeed a 1000 mientras esta activa
 *  y la regresa a 600 al terminar.
 *  AssetTags: Ability.Action.Sprint | ActivationOwnedTags: State.Movement.Sprinting
 */
UCLASS()
class IA_API UGA_Sprint : public UGameplayAbility
{
	GENERATED_BODY()

public:

	UGA_Sprint();

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;

	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

protected:

	UPROPERTY(EditDefaultsOnly, Category="Sprint")
	float SprintSpeed = 1000.f;

	UPROPERTY(EditDefaultsOnly, Category="Sprint")
	float WalkSpeed = 600.f;
};
