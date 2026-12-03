// Fill out your copyright notice in the Description page of Project Settings.

#include "NPCStateTreeUtility.h"
#include "NPCCharacter.h"
#include "NPCAIController.h"
#include "NPCGameplayTags.h"
#include "StateTreeExecutionContext.h"
#include "StateTreeAsyncExecutionContext.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/World.h"
#include "EnvironmentQuery/EnvQuery.h"
#include "EnvironmentQuery/EnvQueryManager.h"
#include "DrawDebugHelpers.h"
#include "IA.h"

namespace NPCStateTree
{
	/** Pawn del jugador 0 */
	static APawn* GetPlayerPawn(const AActor* WorldContext)
	{
		return WorldContext ? UGameplayStatics::GetPlayerPawn(WorldContext, 0) : nullptr;
	}

	/** Objetivo de combate: el enlazado, si no el percibido por el controlador, si no el jugador */
	static AActor* GetCombatTarget(AActor* BoundTarget, const AAIController* Controller, const AActor* WorldContext)
	{
		if (BoundTarget)
		{
			return BoundTarget;
		}

		if (const ANPCAIController* NPCController = Cast<ANPCAIController>(Controller))
		{
			if (AActor* Perceived = NPCController->GetTargetActor())
			{
				return Perceived;
			}
		}

		return GetPlayerPawn(WorldContext);
	}

	static const TCHAR* GetTacticLabel(ETacticalState Tactic)
	{
		switch (Tactic)
		{
		case ETacticalState::Flank:		return TEXT("FLANQUEO");
		case ETacticalState::TakeCover:	return TEXT("COBERTURA");
		case ETacticalState::Pressure:	return TEXT("PRESION");
		default:						return TEXT("TACTICO");
		}
	}
}

////////////////////////////////////////////////////////////////////
// NPC: Player In Range

bool FNPCPlayerInRangeCondition::TestCondition(FStateTreeExecutionContext& Context) const
{
	const FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	bool bInRange = false;

	if (const APawn* Player = NPCStateTree::GetPlayerPawn(InstanceData.Actor))
	{
		bInRange = FVector::Dist(Player->GetActorLocation(), InstanceData.Actor->GetActorLocation()) <= InstanceData.Radius;
	}

	return InstanceData.bInvert ? !bInRange : bInRange;
}

#if WITH_EDITOR
FText FNPCPlayerInRangeCondition::GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting) const
{
	const FInstanceDataType* InstanceData = InstanceDataView.GetPtr<FInstanceDataType>();
	const float Radius = InstanceData ? InstanceData->Radius : 0.0f;
	const bool bInvert = InstanceData && InstanceData->bInvert;

	return FText::FromString(FString::Printf(TEXT("<b>Player %s</b> %.0f cm"), bInvert ? TEXT("farther than") : TEXT("within"), Radius));
}
#endif

////////////////////////////////////////////////////////////////////
// NPC: Perception Target (tarea global)

EStateTreeRunStatus FNPCPerceptionTargetTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	ANPCAIController* NPCController = Cast<ANPCAIController>(InstanceData.AIController);
	if (!NPCController)
	{
		UE_LOG(LogIA, Warning, TEXT("NPC: Perception Target requiere un ANPCAIController"));
		return EStateTreeRunStatus::Failed;
	}

	// valor inicial
	InstanceData.TargetActor = NPCController->GetTargetActor();
	InstanceData.bHasTarget = NPCController->HasTarget();

	// a partir de aquí sólo se actualiza cuando la percepción cambia (sin Tick, sin polling)
	InstanceData.TargetChangedHandle = NPCController->OnTargetChanged.AddLambda(
		[WeakContext = Context.MakeWeakExecutionContext()](AActor* NewTarget, bool bNewHasTarget)
		{
			FStateTreeStrongExecutionContext StrongContext = WeakContext.MakeStrongExecutionContext();
			if (FNPCPerceptionTargetTaskInstanceData* Data = StrongContext.GetInstanceDataPtr<FNPCPerceptionTargetTaskInstanceData>())
			{
				Data->TargetActor = NewTarget;
				Data->bHasTarget = bNewHasTarget;
			}
		});

	return EStateTreeRunStatus::Running;
}

void FNPCPerceptionTargetTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (ANPCAIController* NPCController = Cast<ANPCAIController>(InstanceData.AIController))
	{
		NPCController->OnTargetChanged.Remove(InstanceData.TargetChangedHandle);
	}

	InstanceData.TargetChangedHandle.Reset();
}

#if WITH_EDITOR
FText FNPCPerceptionTargetTask::GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting) const
{
	return FText::FromString(TEXT("<b>Perception Target</b> (TargetActor, bHasTarget)"));
}
#endif

////////////////////////////////////////////////////////////////////
// NPC: Markov Tactic Selector

EStateTreeRunStatus FNPCMarkovTacticTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor);
	if (!NPC)
	{
		return EStateTreeRunStatus::Failed;
	}

	// 1) fila de la matriz según el estado ACTUAL (primer orden: sólo depende del estado anterior)
	InstanceData.PreviousState = NPC->CurrentTactic;

	FNPCTacticProbabilities Row;
	switch (InstanceData.PreviousState)
	{
	case ETacticalState::Flank:		Row = InstanceData.FromFlank; break;
	case ETacticalState::TakeCover:	Row = InstanceData.FromTakeCover; break;
	case ETacticalState::Pressure:	Row = InstanceData.FromPressure; break;
	default:						Row = InstanceData.FromNone; break;
	}
	Row = Row.GetNormalized();

	// 2) mutación dinámica con salud baja: P(Cobertura) >= 0.80
	InstanceData.bLowHealthMutation = NPC->GetHealthRatio() < InstanceData.LowHealthThreshold;
	if (InstanceData.bLowHealthMutation)
	{
		Row = Row.WithMinCover(InstanceData.LowHealthMinCover);
	}
	InstanceData.EffectiveRow = Row;

	const float P_Flanquear = Row.P_Flanquear;
	const float P_Cobertura = Row.P_Cobertura;

	// 3) muestreo estocástico
	ETacticalState NextState;
	const float RandomVal = FMath::FRandRange(0.0f, 1.0f);
	if (RandomVal < P_Flanquear)
	{
		NextState = ETacticalState::Flank;
	}
	else if (RandomVal < (P_Flanquear + P_Cobertura))
	{
		NextState = ETacticalState::TakeCover;
	}
	else
	{
		NextState = ETacticalState::Pressure;
	}

	InstanceData.RandomVal = RandomVal;
	InstanceData.NextState = NextState;
	NPC->CurrentTactic = NextState;

	const FString Message = FString::Printf(TEXT("Markov: %s -> %s | rand=%.2f | P=[F %.2f, C %.2f, P %.2f] | HP %.0f%%%s"),
		*UEnum::GetDisplayValueAsText(InstanceData.PreviousState).ToString(),
		*UEnum::GetDisplayValueAsText(NextState).ToString(),
		RandomVal, Row.P_Flanquear, Row.P_Cobertura, Row.P_Presion,
		NPC->GetHealthRatio() * 100.0f,
		InstanceData.bLowHealthMutation ? TEXT(" (SALUD BAJA: matriz mutada)") : TEXT(""));

	UE_LOG(LogIA, Log, TEXT("%s"), *Message);
	if (GEngine)
	{
		GEngine->AddOnScreenDebugMessage(-1, 4.0f, InstanceData.bLowHealthMutation ? FColor::Red : FColor::Cyan, Message);
	}

	// 4) avisar al StateTree: las transiciones On Event llevan al estado táctico elegido
	switch (NextState)
	{
	case ETacticalState::Flank:		Context.SendEvent(TAG_NPC_Tactic_Flank); break;
	case ETacticalState::TakeCover:	Context.SendEvent(TAG_NPC_Tactic_TakeCover); break;
	default:						Context.SendEvent(TAG_NPC_Tactic_Pressure); break;
	}

	return EStateTreeRunStatus::Running;
}

#if WITH_EDITOR
FText FNPCMarkovTacticTask::GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting) const
{
	return FText::FromString(TEXT("<b>Markov</b> sample next tactic"));
}
#endif

////////////////////////////////////////////////////////////////////
// NPC: Patrol

EStateTreeRunStatus FNPCPatrolTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor);
	if (!NPC || !InstanceData.AIController)
	{
		return EStateTreeRunStatus::Failed;
	}

	NPC->SetMoveSpeed(NPC->PatrolSpeed);

	// al volver a patrullar, la cadena de Markov empieza de nuevo en el próximo encuentro
	NPC->CurrentTactic = ETacticalState::None;

	// empezamos caminando hacia el punto actual
	InstanceData.bMoving = false;
	InstanceData.WaitRemaining = 0.0f;

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FNPCPatrolTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor);
	AAIController* Controller = InstanceData.AIController;
	if (!NPC || !Controller)
	{
		return EStateTreeRunStatus::Failed;
	}

	TArray<FVector> Points;
	NPC->GetPatrolLocations(Points);
	NPC->CurrentPatrolIndex %= Points.Num();

	if (InstanceData.bMoving)
	{
		// ¿llegó al punto?
		if (Controller->GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			InstanceData.bMoving = false;
			InstanceData.WaitRemaining = InstanceData.WaitTime;
			NPC->CurrentPatrolIndex = (NPC->CurrentPatrolIndex + 1) % Points.Num();
		}

		NPC->ShowStateText(FString::Printf(TEXT("PATRULLA -> punto %d"), NPC->CurrentPatrolIndex), FColor::Green);
	}
	else if (InstanceData.WaitRemaining > 0.0f)
	{
		// esperando en el punto
		InstanceData.WaitRemaining -= DeltaTime;
		NPC->ShowStateText(FString::Printf(TEXT("PATRULLA (esperando %.1fs)"), FMath::Max(InstanceData.WaitRemaining, 0.0f)), FColor::Green);
	}
	else
	{
		// ir al siguiente punto
		const EPathFollowingRequestResult::Type Result = Controller->MoveToLocation(Points[NPC->CurrentPatrolIndex], InstanceData.AcceptanceRadius);

		if (Result == EPathFollowingRequestResult::Failed)
		{
			// sin camino (¿falta NavMesh?): saltamos el punto y esperamos
			NPC->CurrentPatrolIndex = (NPC->CurrentPatrolIndex + 1) % Points.Num();
			InstanceData.WaitRemaining = InstanceData.WaitTime;
			NPC->ShowStateText(TEXT("PATRULLA: sin camino (falta NavMesh?)"), FColor::Red, 1.0f);
		}
		else
		{
			InstanceData.bMoving = Result == EPathFollowingRequestResult::RequestSuccessful;
			if (!InstanceData.bMoving)
			{
				// AlreadyAtGoal
				InstanceData.WaitRemaining = InstanceData.WaitTime;
				NPC->CurrentPatrolIndex = (NPC->CurrentPatrolIndex + 1) % Points.Num();
			}
		}
	}

	// la patrulla nunca termina sola: se sale por transición
	return EStateTreeRunStatus::Running;
}

void FNPCPatrolTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (InstanceData.AIController)
	{
		InstanceData.AIController->StopMovement();
	}
}

#if WITH_EDITOR
FText FNPCPatrolTask::GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting) const
{
	return FText::FromString(TEXT("<b>Patrol</b> between points"));
}
#endif

////////////////////////////////////////////////////////////////////
// NPC: Chase Player

EStateTreeRunStatus FNPCChasePlayerTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (!InstanceData.Actor || !InstanceData.AIController)
	{
		return EStateTreeRunStatus::Failed;
	}

	if (ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor))
	{
		NPC->SetMoveSpeed(NPC->ChaseSpeed);
	}

	// forzar el cálculo de camino en el primer Tick
	InstanceData.RepathRemaining = 0.0f;
	InstanceData.TimeRemaining = InstanceData.Duration;

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FNPCChasePlayerTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	AActor* Target = NPCStateTree::GetCombatTarget(InstanceData.TargetActor, InstanceData.AIController, InstanceData.Actor);
	if (!Target || !InstanceData.AIController)
	{
		return EStateTreeRunStatus::Failed;
	}

	InstanceData.RepathRemaining -= DeltaTime;
	if (InstanceData.RepathRemaining <= 0.0f)
	{
		InstanceData.RepathRemaining = InstanceData.RepathInterval;
		InstanceData.AIController->MoveToActor(Target, InstanceData.AcceptanceRadius);
	}

	if (const ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor))
	{
		NPC->ShowStateText(FString::Printf(TEXT("%s: avanzando al objetivo"), NPCStateTree::GetTacticLabel(NPC->CurrentTactic)), FColor::Orange);
	}

	if (InstanceData.Duration > 0.0f)
	{
		InstanceData.TimeRemaining -= DeltaTime;
		if (InstanceData.TimeRemaining <= 0.0f)
		{
			return EStateTreeRunStatus::Succeeded;
		}
	}

	return EStateTreeRunStatus::Running;
}

void FNPCChasePlayerTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (InstanceData.AIController)
	{
		InstanceData.AIController->StopMovement();
	}

	if (ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor))
	{
		NPC->SetMoveSpeed(NPC->PatrolSpeed);
	}
}

#if WITH_EDITOR
FText FNPCChasePlayerTask::GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting) const
{
	return FText::FromString(TEXT("<b>Chase</b> the target"));
}
#endif

////////////////////////////////////////////////////////////////////
// NPC: Greet Player

EStateTreeRunStatus FNPCGreetPlayerTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (!InstanceData.Actor || !InstanceData.AIController)
	{
		return EStateTreeRunStatus::Failed;
	}

	InstanceData.TimeRemaining = InstanceData.Duration;

	// detenerse para interactuar
	InstanceData.AIController->StopMovement();

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FNPCGreetPlayerTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (const ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor))
	{
		NPC->ShowStateText(InstanceData.Message, FColor::Cyan);
	}

	// girar suavemente hacia el jugador
	if (const APawn* Player = NPCStateTree::GetPlayerPawn(InstanceData.Actor))
	{
		const FRotator Current = InstanceData.Actor->GetActorRotation();
		const FRotator Target = (Player->GetActorLocation() - InstanceData.Actor->GetActorLocation()).GetSafeNormal2D().Rotation();
		InstanceData.Actor->SetActorRotation(FMath::RInterpTo(Current, FRotator(0.0f, Target.Yaw, 0.0f), DeltaTime, 8.0f));
	}

	InstanceData.TimeRemaining -= DeltaTime;

	return InstanceData.TimeRemaining > 0.0f ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
}

#if WITH_EDITOR
FText FNPCGreetPlayerTask::GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting) const
{
	return FText::FromString(TEXT("<b>Greet</b> the player"));
}
#endif

////////////////////////////////////////////////////////////////////
// NPC: Run EQS Query (Best Location)

void FNPCFindVantagePointTask::RunQuery(FInstanceDataType& InstanceData) const
{
	FEnvQueryRequest QueryRequest(InstanceData.Query, InstanceData.Actor);

	// el callback sólo captura el resultado compartido, así es seguro aunque el estado ya haya terminado
	TSharedPtr<FNPCVantageQueryResult> SharedResult = InstanceData.Result;

	InstanceData.QueryRequestId = QueryRequest.Execute(InstanceData.RunMode,
		FQueryFinishedSignature::CreateLambda([SharedResult](TSharedPtr<FEnvQueryResult> QueryResult)
		{
			if (QueryResult.IsValid() && QueryResult->IsSuccessful() && QueryResult->Items.Num() > 0)
			{
				SharedResult->Location = QueryResult->GetItemAsLocation(0);
				SharedResult->Version++;
			}
		}));
}

EStateTreeRunStatus FNPCFindVantagePointTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (!InstanceData.Actor || !InstanceData.Query)
	{
		UE_LOG(LogIA, Warning, TEXT("NPC: Run EQS Query: falta asignar el Query en el StateTree"));
		return EStateTreeRunStatus::Failed;
	}

	InstanceData.Result = MakeShared<FNPCVantageQueryResult>();
	InstanceData.LastVersion = 0;
	InstanceData.bHasResult = false;
	InstanceData.BestLocation = FVector::ZeroVector;
	InstanceData.RequeryRemaining = InstanceData.RequeryInterval;

	RunQuery(InstanceData);

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FNPCFindVantagePointTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	// ¿llegó un resultado nuevo? -> publicarlo en la salida (la leen las tareas enlazadas)
	if (InstanceData.Result.IsValid() && InstanceData.Result->Version != InstanceData.LastVersion)
	{
		InstanceData.LastVersion = InstanceData.Result->Version;
		InstanceData.BestLocation = InstanceData.Result->Location;
		InstanceData.bHasResult = true;
	}

	// re-evaluar periódicamente porque el jugador se mueve
	InstanceData.RequeryRemaining -= DeltaTime;
	if (InstanceData.RequeryRemaining <= 0.0f)
	{
		InstanceData.RequeryRemaining = InstanceData.RequeryInterval;
		RunQuery(InstanceData);
	}

	if (InstanceData.bHasResult)
	{
		DrawDebugSphere(InstanceData.Actor->GetWorld(), InstanceData.BestLocation, 30.0f, 12, FColor::Yellow);
	}

	return EStateTreeRunStatus::Running;
}

void FNPCFindVantagePointTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (InstanceData.QueryRequestId != INDEX_NONE && InstanceData.Actor)
	{
		if (UEnvQueryManager* QueryManager = UEnvQueryManager::GetCurrent(InstanceData.Actor))
		{
			QueryManager->AbortQuery(InstanceData.QueryRequestId);
		}
	}

	InstanceData.QueryRequestId = INDEX_NONE;
	InstanceData.Result.Reset();
}

#if WITH_EDITOR
FText FNPCFindVantagePointTask::GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting) const
{
	const FInstanceDataType* InstanceData = InstanceDataView.GetPtr<FInstanceDataType>();
	return FText::FromString(FString::Printf(TEXT("<b>Run EQS</b> %s"), *GetNameSafe(InstanceData ? InstanceData->Query.Get() : nullptr)));
}
#endif

////////////////////////////////////////////////////////////////////
// NPC: Move To Point

EStateTreeRunStatus FNPCMoveToPointTask::EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (!InstanceData.Actor || !InstanceData.AIController)
	{
		return EStateTreeRunStatus::Failed;
	}

	ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor);
	if (NPC)
	{
		NPC->SetMoveSpeed(NPC->ChaseSpeed);
	}

	// mirar al objetivo: la vista de la percepción sigue la rotación de control, así no lo pierde al reposicionarse
	if (InstanceData.bFacePlayer)
	{
		InstanceData.AIController->SetFocus(NPCStateTree::GetCombatTarget(InstanceData.FocusTarget, InstanceData.AIController, InstanceData.Actor), EAIFocusPriority::Gameplay);
		if (NPC)
		{
			NPC->SetFaceFocusMode(true);
		}
	}

	InstanceData.bHasRequested = false;
	InstanceData.bArrived = false;
	InstanceData.WaitElapsed = 0.0f;
	InstanceData.HoldRemaining = InstanceData.HoldTime;

	return EStateTreeRunStatus::Running;
}

EStateTreeRunStatus FNPCMoveToPointTask::Tick(FStateTreeExecutionContext& Context, const float DeltaTime) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor);
	AAIController* Controller = InstanceData.AIController;
	if (!NPC || !Controller)
	{
		return EStateTreeRunStatus::Failed;
	}

	const TCHAR* Label = NPCStateTree::GetTacticLabel(NPC->CurrentTactic);

	// Destination llega por Property Binding desde la tarea EQS; ZeroVector = todavía sin resultado
	const bool bValid = InstanceData.bDestinationValid && !InstanceData.Destination.IsNearlyZero();

	if (!bValid)
	{
		InstanceData.WaitElapsed += DeltaTime;
		if (InstanceData.MaxWaitForDestination > 0.0f && InstanceData.WaitElapsed > InstanceData.MaxWaitForDestination)
		{
			UE_LOG(LogIA, Log, TEXT("%s: el EQS no encontró puntos, se vuelve a decidir"), Label);
			return EStateTreeRunStatus::Failed;
		}

		NPC->ShowStateText(FString::Printf(TEXT("%s: buscando punto (EQS)..."), Label), FColor::Yellow);
		return EStateTreeRunStatus::Running;
	}

	const bool bDestinationChanged = !InstanceData.bHasRequested
		|| FVector::Dist(InstanceData.Destination, InstanceData.LastRequestedDestination) > InstanceData.RepathDistance;

	if (bDestinationChanged)
	{
		const EPathFollowingRequestResult::Type Result = Controller->MoveToLocation(InstanceData.Destination, InstanceData.AcceptanceRadius);
		if (Result == EPathFollowingRequestResult::Failed)
		{
			UE_LOG(LogIA, Log, TEXT("%s: no hay camino al punto EQS, se vuelve a decidir"), Label);
			return EStateTreeRunStatus::Failed;
		}

		InstanceData.bHasRequested = true;
		InstanceData.bArrived = false;
		InstanceData.HoldRemaining = InstanceData.HoldTime;
		InstanceData.LastRequestedDestination = InstanceData.Destination;
	}

	if (Controller->GetMoveStatus() == EPathFollowingStatus::Moving)
	{
		NPC->ShowStateText(FString::Printf(TEXT("%s: moviendo a punto EQS"), Label), FColor::Yellow);
		return EStateTreeRunStatus::Running;
	}

	// llegó
	InstanceData.bArrived = true;
	NPC->ShowStateText(FString::Printf(TEXT("%s: en posicion"), Label), FColor::Yellow);

	if (InstanceData.bFinishOnArrival)
	{
		InstanceData.HoldRemaining -= DeltaTime;
		if (InstanceData.HoldRemaining <= 0.0f)
		{
			return EStateTreeRunStatus::Succeeded;
		}
	}

	return EStateTreeRunStatus::Running;
}

void FNPCMoveToPointTask::ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const
{
	FInstanceDataType& InstanceData = Context.GetInstanceData(*this);

	if (InstanceData.AIController)
	{
		InstanceData.AIController->StopMovement();
		InstanceData.AIController->ClearFocus(EAIFocusPriority::Gameplay);
	}

	if (ANPCCharacter* NPC = Cast<ANPCCharacter>(InstanceData.Actor))
	{
		NPC->SetMoveSpeed(NPC->PatrolSpeed);
		NPC->SetFaceFocusMode(false);
	}
}

#if WITH_EDITOR
FText FNPCMoveToPointTask::GetDescription(const FGuid& ID, FStateTreeDataView InstanceDataView, const IStateTreeBindingLookup& BindingLookup, EStateTreeNodeFormatting Formatting) const
{
	return FText::FromString(TEXT("<b>Move To</b> bound point"));
}
#endif
