// Fill out your copyright notice in the Description page of Project Settings.

#include "ExecCalc_Damage.h"
#include "BasicAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "NativeGameplayTags.h"
#include "Engine/Engine.h"
#include "IA.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Data_Damage, "Data.Damage");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_State_Buff_Shield, "State.Buff.Shield");

struct FDamageStatics
{
	DECLARE_ATTRIBUTE_CAPTUREDEF(Armor);
	DECLARE_ATTRIBUTE_CAPTUREDEF(Health);

	FDamageStatics()
	{
		DEFINE_ATTRIBUTE_CAPTUREDEF(UBasicAttributeSet, Armor, Target, false);
		DEFINE_ATTRIBUTE_CAPTUREDEF(UBasicAttributeSet, Health, Target, false);
	}
};

static const FDamageStatics& DamageStatics()
{
	static FDamageStatics DStatics;
	return DStatics;
}

UExecCalc_Damage::UExecCalc_Damage()
{
	RelevantAttributesToCapture.Add(DamageStatics().ArmorDef);
	RelevantAttributesToCapture.Add(DamageStatics().HealthDef);
}

void UExecCalc_Damage::Execute_Implementation(const FGameplayEffectCustomExecutionParameters& ExecutionParams,
	FGameplayEffectCustomExecutionOutput& OutExecutionOutput) const
{
	// 1. ASCs y Spec
	UAbilitySystemComponent* TargetASC = ExecutionParams.GetTargetAbilitySystemComponent();
	UAbilitySystemComponent* SourceASC = ExecutionParams.GetSourceAbilitySystemComponent();
	const FGameplayEffectSpec& Spec = ExecutionParams.GetOwningSpec();

	// 2. Tags capturados
	const FGameplayTagContainer* SourceTags = Spec.CapturedSourceTags.GetAggregatedTags();
	const FGameplayTagContainer* TargetTags = Spec.CapturedTargetTags.GetAggregatedTags();

	// 3. Capturar Armor (y Health para mostrar el resultado)
	FAggregatorEvaluateParameters EvaluationParameters;
	EvaluationParameters.SourceTags = SourceTags;
	EvaluationParameters.TargetTags = TargetTags;

	float Armor = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().ArmorDef, EvaluationParameters, Armor);
	Armor = FMath::Max(Armor, 0.f);

	float CurrentHealth = 0.f;
	ExecutionParams.AttemptCalculateCapturedAttributeMagnitude(DamageStatics().HealthDef, EvaluationParameters, CurrentHealth);

	// 4. Dano base por SetByCaller
	const float BaseDamage = Spec.GetSetByCallerMagnitude(TAG_Data_Damage, false, 0.f);

	// 5. Mitigacion por armadura
	const float ArmorMitigation = 100.f / (100.f + Armor);
	float FinalDamage = BaseDamage * ArmorMitigation;

	// 6. Escudo: reduce 50% extra
	const bool bHasShield = TargetTags && TargetTags->HasTag(TAG_State_Buff_Shield);
	if (bHasShield)
	{
		FinalDamage *= 0.5f;
	}

	// 7. Aplicar el dano como modificador negativo a Health
	if (FinalDamage > 0.f)
	{
		OutExecutionOutput.AddOutputModifier(FGameplayModifierEvaluatedData(DamageStatics().HealthProperty, EGameplayModOp::Additive, -FinalDamage));
	}

	const float ResultingHealth = FMath::Max(CurrentHealth - FMath::Max(FinalDamage, 0.f), 0.f);
	const FString Msg = FString::Printf(
		TEXT("ExecCalc_Damage [%s -> %s]  BaseDamage=%.1f  Armor=%.1f  Mitigation=%.3f  Shield=%s  FinalDamage=%.1f  Health %.1f -> %.1f"),
		SourceASC ? *GetNameSafe(SourceASC->GetAvatarActor()) : TEXT("?"),
		TargetASC ? *GetNameSafe(TargetASC->GetAvatarActor()) : TEXT("?"),
		BaseDamage, Armor, ArmorMitigation, bHasShield ? TEXT("SI") : TEXT("NO"), FinalDamage, CurrentHealth, ResultingHealth);

	UE_LOG(LogIA, Log, TEXT("%s"), *Msg);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 6.f, bHasShield ? FColor::Cyan : FColor::Orange, Msg);
	}
}
