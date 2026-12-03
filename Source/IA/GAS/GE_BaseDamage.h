// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "GE_BaseDamage.generated.h"

/**
 *  GE instantaneo de dano: sin Modifiers, una sola Execution con UExecCalc_Damage.
 *  El dano base se pasa por SetByCaller (Data.Damage).
 */
UCLASS()
class IA_API UGE_BaseDamage : public UGameplayEffect
{
	GENERATED_BODY()

public:

	UGE_BaseDamage();
};
