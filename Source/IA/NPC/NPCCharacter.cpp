// Fill out your copyright notice in the Description page of Project Settings.

#include "NPCCharacter.h"
#include "NPCAIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Animation/AnimInstance.h"
#include "UObject/ConstructorHelpers.h"
#include "Engine/DamageEvents.h"
#include "EngineUtils.h"
#include "HAL/IConsoleManager.h"
#include "DrawDebugHelpers.h"
#include "IA.h"

namespace NPCConsole
{
	/** npc.Damage <cantidad>: daña a todos los NPC (para probar la mutación de la matriz con salud baja) */
	static void Damage(const TArray<FString>& Args, UWorld* World)
	{
		const float Amount = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 25.0f;
		for (TActorIterator<ANPCCharacter> It(World); It; ++It)
		{
			It->TakeDamage(Amount, FDamageEvent(), nullptr, nullptr);
		}
	}

	/** npc.Heal: restaura la salud de todos los NPC */
	static void Heal(const TArray<FString>& Args, UWorld* World)
	{
		for (TActorIterator<ANPCCharacter> It(World); It; ++It)
		{
			It->SetHealth(It->MaxHealth);
		}
	}

	static FAutoConsoleCommandWithWorldAndArgs DamageCommand(TEXT("npc.Damage"), TEXT("npc.Damage <cantidad> - Daña a todos los NPC (por defecto 25)"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Damage));
	static FAutoConsoleCommandWithWorldAndArgs HealCommand(TEXT("npc.Heal"), TEXT("npc.Heal - Restaura la salud de todos los NPC"), FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Heal));
}

ANPCCharacter::ANPCCharacter()
{
	GetCapsuleComponent()->InitCapsuleSize(42.0f, 96.0f);

	// el NPC lo posee nuestro AI Controller, tanto si está colocado en el nivel como si se spawnea
	AIControllerClass = ANPCAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;

	// rotar hacia la dirección del movimiento
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);
	GetCharacterMovement()->MaxWalkSpeed = PatrolSpeed;

	// malla y animación del maniquí del template
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> MeshFinder(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Quinn_Simple.SKM_Quinn_Simple"));
	if (MeshFinder.Succeeded())
	{
		GetMesh()->SetSkeletalMeshAsset(MeshFinder.Object);
	}

	static ConstructorHelpers::FClassFinder<UAnimInstance> AnimFinder(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed"));
	if (AnimFinder.Succeeded())
	{
		GetMesh()->SetAnimInstanceClass(AnimFinder.Class);
	}

	GetMesh()->SetRelativeLocationAndRotation(FVector(0.0f, 0.0f, -96.0f), FRotator(0.0f, -90.0f, 0.0f));
}

void ANPCCharacter::BeginPlay()
{
	Super::BeginPlay();

	SpawnLocation = GetActorLocation();
	SpawnRight = GetActorRightVector();
	CurrentHealth = MaxHealth;
	SetMoveSpeed(PatrolSpeed);
}

float ANPCCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const float Damage = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
	SetHealth(CurrentHealth - Damage);
	return Damage;
}

void ANPCCharacter::SetHealth(float NewHealth)
{
	CurrentHealth = FMath::Clamp(NewHealth, 0.0f, MaxHealth);
	UE_LOG(LogIA, Log, TEXT("%s: salud %.0f / %.0f (%.0f%%)"), *GetName(), CurrentHealth, MaxHealth, GetHealthRatio() * 100.0f);
}

void ANPCCharacter::GetPatrolLocations(TArray<FVector>& OutLocations) const
{
	OutLocations.Reset();

	for (const AActor* Point : PatrolPoints)
	{
		if (Point)
		{
			OutLocations.Add(Point->GetActorLocation());
		}
	}

	// sin puntos asignados: patrullar entre dos puntos a los lados del spawn
	if (OutLocations.Num() < 2)
	{
		OutLocations.Reset();
		const FVector Offset = SpawnRight * AutoPatrolDistance;
		OutLocations.Add(SpawnLocation + Offset);
		OutLocations.Add(SpawnLocation - Offset);
	}
}

void ANPCCharacter::SetMoveSpeed(float Speed)
{
	GetCharacterMovement()->MaxWalkSpeed = Speed;
}

void ANPCCharacter::SetFaceFocusMode(bool bEnable)
{
	GetCharacterMovement()->bOrientRotationToMovement = !bEnable;
	GetCharacterMovement()->bUseControllerDesiredRotation = bEnable;
}

void ANPCCharacter::ShowStateText(const FString& Text, const FColor& Color, float Duration) const
{
	ANPCCharacter* MutableThis = const_cast<ANPCCharacter*>(this);
	DrawDebugString(GetWorld(), FVector(0.0f, 0.0f, 130.0f), Text, MutableThis, Color, Duration, true, 1.5f);

	const FString Info = FString::Printf(TEXT("HP %.0f%%  |  Markov: %s"), GetHealthRatio() * 100.0f, *UEnum::GetDisplayValueAsText(CurrentTactic).ToString());
	DrawDebugString(GetWorld(), FVector(0.0f, 0.0f, 110.0f), Info, MutableThis, GetHealthRatio() < 0.3f ? FColor::Red : FColor::White, Duration, true, 1.2f);
}
