// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DamageZone.generated.h"

class UBoxComponent;
class UNiagaraComponent;

/**
 *  Zona de fuego: cada DamageInterval segundos aplica UGE_BaseDamage (SetByCaller Data.Damage)
 *  a los Pawns con ASC que esten dentro. El dano pasa por UExecCalc_Damage (Armor).
 */
UCLASS()
class IA_API ADamageZone : public AActor
{
	GENERATED_BODY()

public:

	ADamageZone();

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void OnZoneBeginOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	void DamageTick();

	void ApplyDamageTo(AActor* Target);

	UPROPERTY(VisibleAnywhere, Category="Components")
	UBoxComponent* Box;

	UPROPERTY(VisibleAnywhere, Category="Components")
	UNiagaraComponent* FireFX;

	/** Dano base por tick (antes de la armadura). 40 con Armor 50 = 26.7 */
	UPROPERTY(EditAnywhere, Category="Damage")
	float DamagePerTick = 40.f;

	UPROPERTY(EditAnywhere, Category="Damage")
	float DamageInterval = 1.f;

	FTimerHandle DamageTimer;
};
