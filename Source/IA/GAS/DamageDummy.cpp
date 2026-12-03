// Fill out your copyright notice in the Description page of Project Settings.

#include "DamageDummy.h"
#include "BasicAttributeSet.h"
#include "GASCues.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "NativeGameplayTags.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/Engine.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Dummy_State_Buff_Shield, "State.Buff.Shield");

ADamageDummy::ADamageDummy()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetCollisionProfileName(TEXT("BlockAll"));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeMesh.Succeeded())
	{
		Mesh->SetStaticMesh(CubeMesh.Object);
	}

	HealthText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("HealthText"));
	HealthText->SetupAttachment(Mesh);
	HealthText->SetRelativeLocation(FVector(0.f, 0.f, 90.f));
	HealthText->SetHorizontalAlignment(EHTA_Center);
	HealthText->SetWorldSize(28.f);
	HealthText->SetTextRenderColor(FColor::Green);

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	// Health 100, MaxHealth 100, Armor 50 (valores por defecto del set)
	BasicAttributeSet = CreateDefaultSubobject<UBasicAttributeSet>(TEXT("BasicAttributeSet"));
}

void ADamageDummy::BeginPlay()
{
	Super::BeginPlay();

	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetHealthAttribute())
		.AddUObject(this, &ADamageDummy::OnHealthChanged);

	UpdateText();
}

void ADamageDummy::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	UpdateText();
}

void ADamageDummy::ToggleShield()
{
	const bool bHadShield = AbilitySystemComponent->HasMatchingGameplayTag(TAG_Dummy_State_Buff_Shield);
	if (bHadShield)
	{
		AbilitySystemComponent->RemoveLooseGameplayTag(TAG_Dummy_State_Buff_Shield);
	}
	else
	{
		AbilitySystemComponent->AddLooseGameplayTag(TAG_Dummy_State_Buff_Shield);
	}

	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 3.f, FColor::Cyan,
			FString::Printf(TEXT("%s: State.Buff.Shield %s"), *GetName(), bHadShield ? TEXT("QUITADO") : TEXT("AGREGADO")));
	}

	UpdateText();
}

void ADamageDummy::UpdateText()
{
	const bool bShield = AbilitySystemComponent->HasMatchingGameplayTag(TAG_Dummy_State_Buff_Shield);

	HealthText->SetText(FText::FromString(FString::Printf(TEXT("HP %.1f / %.0f\nArmor %.0f%s"),
		BasicAttributeSet->GetHealth(), BasicAttributeSet->GetMaxHealth(), BasicAttributeSet->GetArmor(),
		bShield ? TEXT("  [ESCUDO]") : TEXT(""))));

	HealthText->SetTextRenderColor(bShield ? FColor::Cyan : (BasicAttributeSet->GetHealth() > 0.f ? FColor::Green : FColor::Red));
}

void ADamageDummy::HandleGameplayCue(AActor* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters)
{
	GASCues::Route(Self, GameplayCueTag, EventType, Parameters);
	IGameplayCueInterface::HandleGameplayCue(Self, GameplayCueTag, EventType, Parameters);
}
