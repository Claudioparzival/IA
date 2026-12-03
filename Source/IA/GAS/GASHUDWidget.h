// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "GameplayTagContainer.h"
#include "GASHUDWidget.generated.h"

class UAbilitySystemComponent;
class UProgressBar;
class UTextBlock;
struct FOnAttributeChangeData;

/**
 *  HUD responsivo construido 100% en C++ (sin Widget Blueprint).
 *  Usa anclas relativas al tamano de pantalla, asi que se adapta a cualquier resolucion.
 *  Muestra: barra de vida, Armor, estado (corriendo / aturdido) y aviso de muerte con cuenta regresiva.
 */
UCLASS()
class IA_API UGASHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Conecta el HUD a los atributos y tags de un ASC */
	void BindToASC(UAbilitySystemComponent* InASC);

	/** Muestra el aviso de muerte con cuenta regresiva */
	void ShowDeath(float RespawnDelay);

protected:

	virtual void NativeOnInitialized() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;
	virtual void NativeDestruct() override;

	void OnAttributeChanged(const FOnAttributeChangeData& Data);
	void OnStateTagChanged(const FGameplayTag Tag, int32 NewCount);
	void Refresh();

	UTextBlock* MakeText(const FString& Text, int32 FontSize, const FLinearColor& Color);

	TWeakObjectPtr<UAbilitySystemComponent> ASC;

	UPROPERTY() UProgressBar* HealthBar;
	UPROPERTY() UTextBlock* HealthText;
	UPROPERTY() UTextBlock* StateText;
	UPROPERTY() UTextBlock* DeathText;

	double RespawnAtTime = -1.0;
};
