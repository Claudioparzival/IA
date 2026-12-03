// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "NPCTacticalTypes.h"
#include "NPCCharacter.generated.h"

/**
 *  NPC controlado por ANPCAIController + StateTree.
 *  Patrulla entre puntos y, al ver al jugador, elige tácticas con una Cadena de Markov.
 */
UCLASS()
class ANPCCharacter : public ACharacter
{
	GENERATED_BODY()

public:

	/** Puntos de patrulla (opcional). Si está vacío se patrulla entre dos puntos generados alrededor del spawn. */
	UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "NPC|Patrol")
	TArray<TObjectPtr<AActor>> PatrolPoints;

	/** Distancia a cada lado del spawn para la patrulla automática */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Patrol", meta = (Units = "cm"))
	float AutoPatrolDistance = 600.0f;

	/** Velocidad al patrullar */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Movement", meta = (Units = "cm/s"))
	float PatrolSpeed = 200.0f;

	/** Velocidad al perseguir */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Movement", meta = (Units = "cm/s"))
	float ChaseSpeed = 450.0f;

	/** Salud máxima */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NPC|Health", meta = (ClampMin = 1))
	float MaxHealth = 100.0f;

	/** Salud actual */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "NPC|Health")
	float CurrentHealth = 100.0f;

	/** Estado actual de la Cadena de Markov (memoria de primer orden) */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "NPC|Markov")
	ETacticalState CurrentTactic = ETacticalState::None;

	/** Índice del punto de patrulla actual (persiste entre entradas al estado) */
	int32 CurrentPatrolIndex = 0;

public:

	ANPCCharacter();

	virtual void BeginPlay() override;

	virtual float TakeDamage(float DamageAmount, struct FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser) override;

	/** Salud actual en rango 0..1 */
	UFUNCTION(BlueprintPure, Category = "NPC|Health")
	float GetHealthRatio() const { return MaxHealth > 0.0f ? CurrentHealth / MaxHealth : 0.0f; }

	/** Cambia la salud directamente (para pruebas) */
	UFUNCTION(BlueprintCallable, Category = "NPC|Health")
	void SetHealth(float NewHealth);

	/** Devuelve la lista de puntos de patrulla a usar */
	void GetPatrolLocations(TArray<FVector>& OutLocations) const;

	/** Cambia la velocidad de movimiento */
	void SetMoveSpeed(float Speed);

	/** true: el cuerpo gira hacia el foco del controlador (ej. el jugador) en vez de hacia donde camina */
	void SetFaceFocusMode(bool bEnable);

	/** Muestra un texto de debug sobre la cabeza del NPC (visible en el juego), junto con su salud y táctica */
	void ShowStateText(const FString& Text, const FColor& Color, float Duration = 0.0f) const;

protected:

	/** Ubicación y orientación de spawn usadas para la patrulla automática */
	FVector SpawnLocation;
	FVector SpawnRight;
};
