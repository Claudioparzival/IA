// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "Perception/AIPerceptionTypes.h"
#include "NPCAIController.generated.h"

class UStateTreeAIComponent;
class UStateTree;
class UAIPerceptionComponent;
class UAISenseConfig_Sight;

/** Se dispara sólo cuando cambia el objetivo percibido (entra o sale de la vista) */
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnNPCTargetChanged, AActor* /*TargetActor*/, bool /*bHasTarget*/);

/**
 *  AI Controller del NPC.
 *  Contiene el StateTreeAIComponent (schema "StateTree AI Component") y arranca
 *  la lógica cuando posee al Pawn.
 *  La percepción (vista) es 100% por eventos: no hay cálculos de distancia en Tick.
 *  Al cambiar el estímulo actualiza TargetActor / bHasTarget en el StateTree
 *  (tarea global "NPC: Perception Target") y le envía un evento.
 */
UCLASS()
class ANPCAIController : public AAIController
{
	GENERATED_BODY()

	/** Componente que ejecuta el StateTree */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UStateTreeAIComponent> StateTreeAI;

	/** Componente de percepción (sentido de vista) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAIPerceptionComponent> AIPerception;

	/** Configuración del sentido de vista */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAISenseConfig_Sight> SightConfig;

protected:

	/** StateTree que ejecutará el componente (por defecto /Game/IA_NPC/ST_NPC) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI")
	TSoftObjectPtr<UStateTree> DefaultStateTree;

	/** Objetivo actualmente percibido (nullptr si no hay) */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "AI|Perception")
	TObjectPtr<AActor> TargetActor;

	/** true mientras el jugador está dentro del cono de visión */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "AI|Perception")
	bool bHasTarget = false;

	/** Última posición donde se vio al jugador */
	UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "AI|Perception")
	FVector LastKnownPlayerLocation = FVector::ZeroVector;

	/** Segundos sin ver al jugador antes de darlo por perdido (memoria corta; evita parpadeos). 0 = inmediato */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "AI|Perception", meta = (Units = "s", ClampMin = 0))
	float LoseSightDelay = 1.0f;

	/** Estado crudo de la percepción en este momento */
	bool bPlayerSensed = false;

	/** Timer para confirmar que el jugador se perdió */
	FTimerHandle LoseSightTimer;

public:

	/** Notifica cambios de objetivo (lo usa la tarea global del StateTree) */
	FOnNPCTargetChanged OnTargetChanged;

	ANPCAIController();

	UStateTreeAIComponent* GetStateTreeAI() const { return StateTreeAI; }

	/** Objetivo percibido. Lo usa el contexto EQS EQC_PlayerTarget */
	UFUNCTION(BlueprintPure, Category = "AI|Perception")
	AActor* GetTargetActor() const { return TargetActor; }

	UFUNCTION(BlueprintPure, Category = "AI|Perception")
	bool HasTarget() const { return bHasTarget; }

	const FVector& GetLastKnownPlayerLocation() const { return LastKnownPlayerLocation; }

protected:

	virtual void OnPossess(APawn* InPawn) override;

	/** Llamado por la percepción cuando un estímulo cambia (entra/sale de la vista) */
	UFUNCTION()
	void OnTargetPerceptionUpdated(AActor* Actor, FAIStimulus Stimulus);

	/** Confirma la pérdida del jugador si sigue sin verlo */
	void OnLoseSightTimerExpired();

	/** Actualiza TargetActor/bHasTarget, avisa al StateTree y le envía el evento */
	void SetTarget(AActor* NewTarget, bool bNewHasTarget);
};
