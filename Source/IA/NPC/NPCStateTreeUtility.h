// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "StateTreeTaskBase.h"
#include "StateTreeConditionBase.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "NPCTacticalTypes.h"

#include "NPCStateTreeUtility.generated.h"

class AAIController;
class UEnvQuery;

/**
 *  Las propiedades con Category = "Context" se enlazan (Property Binding) automáticamente
 *  con el Context Data del schema "StateTree AI Component":
 *    - Actor        -> el Pawn controlado (NPC)
 *    - AIController -> el ANPCAIController
 */

////////////////////////////////////////////////////////////////////
// CONDICIÓN: jugador dentro de un radio

USTRUCT()
struct FNPCPlayerInRangeConditionInstanceData
{
	GENERATED_BODY()

	/** Pawn del NPC (Context Data: Actor) */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	/** Radio de detección */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "cm", ClampMin = 0))
	float Radius = 800.0f;

	/** Si es true la condición pasa cuando el jugador está FUERA del radio */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bInvert = false;
};

USTRUCT(DisplayName = "NPC: Player In Range", meta = (Category = "NPC"))
struct FNPCPlayerInRangeCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FNPCPlayerInRangeConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;

#if WITH_EDITOR
	virtual FText GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting = EStateTreeNodeFormatting::Text) const override;
#endif
};

////////////////////////////////////////////////////////////////////
// TAREA GLOBAL: objetivo percibido (TargetActor / bHasTarget)

USTRUCT()
struct FNPCPerceptionTargetTaskInstanceData
{
	GENERATED_BODY()

	/** Controlador del NPC (Context Data: AIController) */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController;

	/** SALIDA: objetivo percibido por la vista. Enlázalo a las tareas que lo necesiten */
	UPROPERTY(EditAnywhere, Category = "Output")
	TObjectPtr<AActor> TargetActor;

	/** SALIDA: true mientras el objetivo está en el cono de visión */
	UPROPERTY(EditAnywhere, Category = "Output")
	bool bHasTarget = false;

	FDelegateHandle TargetChangedHandle;
};

/**
 *  Tarea GLOBAL (va en "Global Tasks" del StateTree).
 *  No hace Tick: sólo se actualiza cuando el AIController recibe un cambio de estímulo
 *  (OnTargetPerceptionUpdated) y escribe TargetActor/bHasTarget en el StateTree.
 */
USTRUCT(meta = (DisplayName = "NPC: Perception Target", Category = "NPC"))
struct FNPCPerceptionTargetTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	FNPCPerceptionTargetTask()
	{
		bShouldCallTick = false;
	}

	using FInstanceDataType = FNPCPerceptionTargetTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;

#if WITH_EDITOR
	virtual FText GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting = EStateTreeNodeFormatting::Text) const override;
#endif
};

////////////////////////////////////////////////////////////////////
// TAREA: Cadena de Markov (selector táctico estocástico)

USTRUCT()
struct FNPCMarkovTacticTaskInstanceData
{
	GENERATED_BODY()

	/** Pawn del NPC (salud y memoria del estado actual) */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	/** Fila inicial: distribución al entrar en combate desde la patrulla */
	UPROPERTY(EditAnywhere, Category = "Parameter|Matriz de transicion")
	FNPCTacticProbabilities FromNone = FNPCTacticProbabilities(0.40f, 0.30f, 0.30f);

	/** Fila: P(siguiente | actual = Flanquear) */
	UPROPERTY(EditAnywhere, Category = "Parameter|Matriz de transicion")
	FNPCTacticProbabilities FromFlank = FNPCTacticProbabilities(0.20f, 0.40f, 0.40f);

	/** Fila: P(siguiente | actual = Cobertura) */
	UPROPERTY(EditAnywhere, Category = "Parameter|Matriz de transicion")
	FNPCTacticProbabilities FromTakeCover = FNPCTacticProbabilities(0.45f, 0.20f, 0.35f);

	/** Fila: P(siguiente | actual = Presión) */
	UPROPERTY(EditAnywhere, Category = "Parameter|Matriz de transicion")
	FNPCTacticProbabilities FromPressure = FNPCTacticProbabilities(0.40f, 0.40f, 0.20f);

	/** Por debajo de este porcentaje de salud la matriz muta */
	UPROPERTY(EditAnywhere, Category = "Parameter|Salud baja", meta = (ClampMin = 0, ClampMax = 1))
	float LowHealthThreshold = 0.30f;

	/** P(Cobertura) mínima cuando la salud es baja */
	UPROPERTY(EditAnywhere, Category = "Parameter|Salud baja", meta = (ClampMin = 0, ClampMax = 1))
	float LowHealthMinCover = 0.80f;

	/** SALIDA: estado táctico anterior (estado actual de la cadena antes de muestrear) */
	UPROPERTY(EditAnywhere, Category = "Output")
	ETacticalState PreviousState = ETacticalState::None;

	/** SALIDA: estado táctico elegido */
	UPROPERTY(EditAnywhere, Category = "Output")
	ETacticalState NextState = ETacticalState::None;

	/** SALIDA: número aleatorio usado en el muestreo */
	UPROPERTY(EditAnywhere, Category = "Output")
	float RandomVal = 0.0f;

	/** SALIDA: fila efectiva usada (ya normalizada y mutada si la salud era baja) */
	UPROPERTY(EditAnywhere, Category = "Output")
	FNPCTacticProbabilities EffectiveRow;

	/** SALIDA: true si se aplicó la mutación por salud baja */
	UPROPERTY(EditAnywhere, Category = "Output")
	bool bLowHealthMutation = false;
};

/**
 *  Muestrea el siguiente estado táctico con una Cadena de Markov de primer orden.
 *  Envía el evento NPC.Tactic.Flank / TakeCover / Pressure para que las transiciones
 *  del estado lleven al estado táctico elegido.
 */
USTRUCT(meta = (DisplayName = "NPC: Markov Tactic Selector", Category = "NPC"))
struct FNPCMarkovTacticTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	FNPCMarkovTacticTask()
	{
		bShouldCallTick = false;
	}

	using FInstanceDataType = FNPCMarkovTacticTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;

#if WITH_EDITOR
	virtual FText GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting = EStateTreeNodeFormatting::Text) const override;
#endif
};

////////////////////////////////////////////////////////////////////
// TAREA: Patrullar

USTRUCT()
struct FNPCPatrolTaskInstanceData
{
	GENERATED_BODY()

	/** Pawn del NPC (Context Data: Actor) */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	/** Controlador del NPC (Context Data: AIController) */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController;

	/** Segundos de espera en cada punto */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "s", ClampMin = 0))
	float WaitTime = 2.0f;

	/** Distancia para considerar que llegó al punto */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "cm", ClampMin = 0))
	float AcceptanceRadius = 50.0f;

	/** Tiempo de espera restante */
	float WaitRemaining = 0.0f;

	/** true mientras camina hacia un punto */
	bool bMoving = false;
};

USTRUCT(meta = (DisplayName = "NPC: Patrol", Category = "NPC"))
struct FNPCPatrolTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FNPCPatrolTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;

#if WITH_EDITOR
	virtual FText GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting = EStateTreeNodeFormatting::Text) const override;
#endif
};

////////////////////////////////////////////////////////////////////
// TAREA: Perseguir al objetivo (táctica Presión)

USTRUCT()
struct FNPCChasePlayerTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController;

	/** Objetivo a perseguir (opcional). Enlázalo a TargetActor de "NPC: Perception Target"; si está vacío usa al jugador */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<AActor> TargetActor;

	/** Distancia a la que se detiene del objetivo */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "cm", ClampMin = 0))
	float AcceptanceRadius = 150.0f;

	/** Cada cuánto se recalcula el camino */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "s", ClampMin = 0.05))
	float RepathInterval = 0.25f;

	/** Segundos que dura la persecución antes de terminar con Succeeded (0 = sin límite) */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "s", ClampMin = 0))
	float Duration = 0.0f;

	float RepathRemaining = 0.0f;
	float TimeRemaining = 0.0f;
};

USTRUCT(meta = (DisplayName = "NPC: Chase Player", Category = "NPC"))
struct FNPCChasePlayerTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FNPCChasePlayerTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;

#if WITH_EDITOR
	virtual FText GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting = EStateTreeNodeFormatting::Text) const override;
#endif
};

////////////////////////////////////////////////////////////////////
// TAREA: Saludar / interactuar con el jugador

USTRUCT()
struct FNPCGreetPlayerTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController;

	/** Texto que dice el NPC */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	FString Message = TEXT("Hola, jugador!");

	/** Duración de la interacción; al terminar la tarea devuelve Succeeded */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "s", ClampMin = 0))
	float Duration = 3.0f;

	float TimeRemaining = 0.0f;
};

USTRUCT(meta = (DisplayName = "NPC: Greet Player", Category = "NPC"))
struct FNPCGreetPlayerTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FNPCGreetPlayerTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;

#if WITH_EDITOR
	virtual FText GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting = EStateTreeNodeFormatting::Text) const override;
#endif
};

////////////////////////////////////////////////////////////////////
// TAREA: Ejecutar un EQS y publicar el mejor punto (Best Location)

/** Resultado compartido entre la tarea y el callback asíncrono del EQS */
struct FNPCVantageQueryResult
{
	/** Se incrementa cada vez que llega un resultado válido */
	int32 Version = 0;
	FVector Location = FVector::ZeroVector;
};

USTRUCT()
struct FNPCFindVantagePointTaskInstanceData
{
	GENERATED_BODY()

	/** Pawn del NPC: es el Querier del EQS */
	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	/** EQS Query a ejecutar (EQS_FindCover o EQS_FlankPosition) */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<UEnvQuery> Query;

	/** Modo de ejecución: mejor punto, o aleatorio entre los mejores */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	TEnumAsByte<EEnvQueryRunMode::Type> RunMode = EEnvQueryRunMode::SingleResult;

	/** Cada cuánto se vuelve a ejecutar la consulta (el jugador se mueve) */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "s", ClampMin = 0.1))
	float RequeryInterval = 1.0f;

	/** SALIDA: mejor punto encontrado por el EQS. Enlázalo (Property Binding) al Destination de "NPC: Move To Point" */
	UPROPERTY(EditAnywhere, Category = "Output")
	FVector BestLocation = FVector::ZeroVector;

	/** SALIDA: true cuando ya hay al menos un resultado válido */
	UPROPERTY(EditAnywhere, Category = "Output")
	bool bHasResult = false;

	float RequeryRemaining = 0.0f;
	int32 QueryRequestId = INDEX_NONE;
	int32 LastVersion = 0;
	TSharedPtr<FNPCVantageQueryResult> Result;
};

USTRUCT(meta = (DisplayName = "NPC: Run EQS Query (Best Location)", Category = "NPC"))
struct FNPCFindVantagePointTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FNPCFindVantagePointTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;

#if WITH_EDITOR
	virtual FText GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting = EStateTreeNodeFormatting::Text) const override;
#endif

private:

	/** Lanza la consulta EQS asíncrona */
	void RunQuery(FInstanceDataType& InstanceData) const;
};

////////////////////////////////////////////////////////////////////
// TAREA: Moverse a un punto (recibido por Property Binding)

USTRUCT()
struct FNPCMoveToPointTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AActor> Actor;

	UPROPERTY(EditAnywhere, Category = "Context")
	TObjectPtr<AAIController> AIController;

	/** ENTRADA: destino. Debe enlazarse a "BestLocation" de la tarea EQS */
	UPROPERTY(EditAnywhere, Category = "Input")
	FVector Destination = FVector::ZeroVector;

	/** Enlázalo a "bHasResult" de la tarea EQS: no se mueve hasta que el EQS responda */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bDestinationValid = true;

	/** Objetivo a mirar mientras se mueve (opcional). Enlázalo a TargetActor; si está vacío usa al jugador */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	TObjectPtr<AActor> FocusTarget;

	/** Distancia para considerar que llegó */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "cm", ClampMin = 0))
	float AcceptanceRadius = 50.0f;

	/** Mantener la mirada (y la vista de la percepción) en el objetivo mientras se reposiciona */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bFacePlayer = true;

	/** Sólo se pide un camino nuevo si el destino cambió más que esto */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "cm", ClampMin = 0))
	float RepathDistance = 100.0f;

	/** Al llegar, esperar HoldTime y terminar con Succeeded (para que la Cadena de Markov vuelva a decidir) */
	UPROPERTY(EditAnywhere, Category = "Parameter")
	bool bFinishOnArrival = true;

	/** Segundos que se queda en la posición antes de terminar */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "s", ClampMin = 0))
	float HoldTime = 1.5f;

	/** Si el EQS no da un punto en este tiempo la tarea falla (0 = esperar siempre) */
	UPROPERTY(EditAnywhere, Category = "Parameter", meta = (Units = "s", ClampMin = 0))
	float MaxWaitForDestination = 4.0f;

	FVector LastRequestedDestination = FVector::ZeroVector;
	bool bHasRequested = false;
	bool bArrived = false;
	float WaitElapsed = 0.0f;
	float HoldRemaining = 0.0f;
};

USTRUCT(meta = (DisplayName = "NPC: Move To Point", Category = "NPC"))
struct FNPCMoveToPointTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()

	using FInstanceDataType = FNPCMoveToPointTaskInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override;

#if WITH_EDITOR
	virtual FText GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting = EStateTreeNodeFormatting::Text) const override;
#endif
};
