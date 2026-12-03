// Fill out your copyright notice in the Description page of Project Settings.

#include "GA_Sprint.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "NativeGameplayTags.h"
#include "Engine/Engine.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Ability_Action_Sprint, "Ability.Action.Sprint");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_State_Movement_Sprinting, "State.Movement.Sprinting");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Sprint_State_Dead, "State.Dead");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Sprint_State_Debuff_Stunned, "State.Debuff.Stunned");

UGA_Sprint::UGA_Sprint()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// En 5.5+ AbilityTags esta deprecado: se usa SetAssetTags en el constructor
	FGameplayTagContainer AssetTagsToSet;
	AssetTagsToSet.AddTag(TAG_Ability_Action_Sprint);
	SetAssetTags(AssetTagsToSet);

	ActivationOwnedTags.AddTag(TAG_State_Movement_Sprinting);

	// No se puede correr muerto ni aturdido
	ActivationBlockedTags.AddTag(TAG_Sprint_State_Dead);
	ActivationBlockedTags.AddTag(TAG_Sprint_State_Debuff_Stunned);
}

bool UGA_Sprint::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Character || !Character->GetCharacterMovement())
	{
		return false;
	}

	// No se puede empezar a correr en el aire
	return !Character->GetCharacterMovement()->IsFalling();
}

void UGA_Sprint::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (ACharacter* Character = Cast<ACharacter>(ActorInfo->AvatarActor.Get()))
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;

		if (GEngine && ActorInfo->IsLocallyControlled())
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Green,
				FString::Printf(TEXT("GA_Sprint ACTIVADA  ->  MaxWalkSpeed = %.0f"), Character->GetCharacterMovement()->MaxWalkSpeed));
		}
	}
}

void UGA_Sprint::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (ACharacter* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr)
	{
		Character->GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;

		if (GEngine && ActorInfo->IsLocallyControlled())
		{
			GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Yellow,
				FString::Printf(TEXT("GA_Sprint TERMINADA ->  MaxWalkSpeed = %.0f"), Character->GetCharacterMovement()->MaxWalkSpeed));
		}
	}

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
