// Copyright Epic Games, Inc. All Rights Reserved.

#include "IAGameMode.h"
#include "IAPlayerState.h"
#include "DamageZone.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "Engine/World.h"

AIAGameMode::AIAGameMode()
{
	// Use the PlayerState that owns the AbilitySystemComponent
	PlayerStateClass = AIAPlayerState::StaticClass();
}

void AIAGameMode::BeginPlay()
{
	Super::BeginPlay();

	if (!bSpawnDamageZoneIfMissing || TActorIterator<ADamageZone>(GetWorld()))
	{
		return;
	}

	TActorIterator<APlayerStart> StartIt(GetWorld());
	if (!StartIt)
	{
		return;
	}

	const FVector Start = StartIt->GetActorLocation() + StartIt->GetActorRightVector() * DamageZoneOffset;

	// Bajar hasta el piso
	FVector SpawnLocation = Start;
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, Start + FVector(0.f, 0.f, 200.f), Start - FVector(0.f, 0.f, 2000.f), ECC_Visibility))
	{
		SpawnLocation = Hit.ImpactPoint + FVector(0.f, 0.f, 100.f);
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	GetWorld()->SpawnActor<ADamageZone>(ADamageZone::StaticClass(), SpawnLocation, StartIt->GetActorRotation(), Params);
}
