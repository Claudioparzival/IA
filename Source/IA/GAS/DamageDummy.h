// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AbilitySystemInterface.h"
#include "GameplayCueInterface.h"
#include "DamageDummy.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class UAbilitySystemComponent;
class UBasicAttributeSet;
struct FOnAttributeChangeData;

/**
 *  Cubo de prueba con su propio ASC + UBasicAttributeSet (Armor = 50).
 *  Muestra su Health y si tiene escudo con un TextRender encima.
 */
UCLASS()
class IA_API ADamageDummy : public AActor, public IAbilitySystemInterface, public IGameplayCueInterface
{
	GENERATED_BODY()

public:

	ADamageDummy();

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override { return AbilitySystemComponent; }

	/** IGameplayCueInterface: enruta los Cues al Cue nativo (GASCues) */
	virtual void HandleGameplayCue(AActor* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters) override;

	/** Agrega o quita el loose tag State.Buff.Shield */
	UFUNCTION(BlueprintCallable, Category="Dummy")
	void ToggleShield();

protected:

	virtual void BeginPlay() override;

	void OnHealthChanged(const FOnAttributeChangeData& Data);

	void UpdateText();

	UPROPERTY(VisibleAnywhere, Category="Components")
	UStaticMeshComponent* Mesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UTextRenderComponent* HealthText;

	UPROPERTY(VisibleAnywhere, Category="Abilities")
	UAbilitySystemComponent* AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, Category="Abilities")
	UBasicAttributeSet* BasicAttributeSet;
};
