// Fill out your copyright notice in the Description page of Project Settings.

#include "DamageZone.h"
#include "GE_BaseDamage.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/BoxComponent.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"
#include "NativeGameplayTags.h"
#include "GameFramework/Pawn.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Zone_Data_Damage, "Data.Damage");

ADamageZone::ADamageZone()
{
	PrimaryActorTick.bCanEverTick = false;

	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(200.f, 200.f, 100.f));
	Box->SetCollisionProfileName(TEXT("Trigger"));
	Box->ShapeColor = FColor::Red;

	FireFX = CreateDefaultSubobject<UNiagaraComponent>(TEXT("FireFX"));
	FireFX->SetupAttachment(Box);
	FireFX->SetRelativeLocation(FVector(0.f, 0.f, -100.f));

	static ConstructorHelpers::FObjectFinder<UNiagaraSystem> FireSystem(TEXT("/Game/Vefects/Free_Fire/Shared/Particles/NS_Fire_Floor_01.NS_Fire_Floor_01"));
	if (FireSystem.Succeeded())
	{
		FireFX->SetAsset(FireSystem.Object);
	}
}

void ADamageZone::BeginPlay()
{
	Super::BeginPlay();

	if (HasAuthority())
	{
		Box->OnComponentBeginOverlap.AddDynamic(this, &ADamageZone::OnZoneBeginOverlap);
		GetWorldTimerManager().SetTimer(DamageTimer, this, &ADamageZone::DamageTick, DamageInterval, true);
	}
}

void ADamageZone::OnZoneBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	ApplyDamageTo(OtherActor);
}

void ADamageZone::DamageTick()
{
	TArray<AActor*> Overlapping;
	Box->GetOverlappingActors(Overlapping, APawn::StaticClass());
	for (AActor* Actor : Overlapping)
	{
		ApplyDamageTo(Actor);
	}
}

void ADamageZone::ApplyDamageTo(AActor* Target)
{
	if (!Cast<APawn>(Target))
	{
		return;
	}

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
	if (!TargetASC)
	{
		return;
	}

	FGameplayEffectContextHandle Context = TargetASC->MakeEffectContext();
	Context.AddSourceObject(this);

	FGameplayEffectSpecHandle Spec = TargetASC->MakeOutgoingSpec(UGE_BaseDamage::StaticClass(), 1.f, Context);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(TAG_Zone_Data_Damage, DamagePerTick);
		TargetASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	}
}
