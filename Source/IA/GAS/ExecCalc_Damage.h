// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffectExecutionCalculation.h"
#include "ExecCalc_Damage.generated.h"

/**
 *  Calcula el dano final tomando en cuenta la armadura del objetivo:
 *  FinalDamage = BaseDamage * 100 / (100 + Armor)   (x0.5 si el objetivo tiene State.Buff.Shield)
 *  BaseDamage llega por SetByCaller con el tag Data.Damage.
 */
UCLASS()
class IA_API UExecCalc_Damage : public UGameplayEffectExecutionCalculation
{
	GENERATED_BODY()

public:

	UExecCalc_Damage();

	virtual void Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
		FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const override;
};
