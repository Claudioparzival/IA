// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "IAGameMode.generated.h"

/**
 *  Simple GameMode for a third person game
 */
UCLASS(abstract)
class AIAGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	
	/** Constructor */
	AIAGameMode();

protected:

	/** Si el nivel no tiene ADamageZone, crea una junto al PlayerStart para probar muerte/respawn */
	virtual void BeginPlay() override;

	UPROPERTY(EditDefaultsOnly, Category="GAS Test")
	bool bSpawnDamageZoneIfMissing = true;

	/** Distancia a la derecha del PlayerStart donde aparece la zona */
	UPROPERTY(EditDefaultsOnly, Category="GAS Test")
	float DamageZoneOffset = 800.f;
};
