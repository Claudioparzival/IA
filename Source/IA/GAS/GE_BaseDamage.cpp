// Fill out your copyright notice in the Description page of Project Settings.

#include "GE_BaseDamage.h"
#include "ExecCalc_Damage.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_GE_GameplayCue_Damage_Hit, "GameplayCue.Damage.Hit");

UGE_BaseDamage::UGE_BaseDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FGameplayEffectExecutionDefinition ExecutionDef;
	ExecutionDef.CalculationClass = UExecCalc_Damage::StaticClass();
	Executions.Add(ExecutionDef);

	// GameplayCue de impacto: se ejecuta en el objetivo al aplicar el efecto
	GameplayCues.Add(FGameplayEffectCue(TAG_GE_GameplayCue_Damage_Hit, 0.f, 0.f));
}
