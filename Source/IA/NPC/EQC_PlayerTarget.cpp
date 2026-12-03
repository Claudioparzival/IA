// Fill out your copyright notice in the Description page of Project Settings.


#include "NPC/EQC_PlayerTarget.h"
#include "NPC/NPCAIController.h"
#include "EnvironmentQuery/EnvQueryTypes.h"
#include "EnvironmentQuery/Items/EnvQueryItemType_Actor.h"
#include "GameFramework/Pawn.h"

void UEQC_PlayerTarget::ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const
{
	const APawn* QuerierPawn = Cast<APawn>(QueryInstance.Owner.Get());
	const ANPCAIController* AIController = QuerierPawn ? Cast<ANPCAIController>(QuerierPawn->GetController()) : nullptr;

	if (AIController && AIController->GetTargetActor())
	{
		UEnvQueryItemType_Actor::SetContextHelper(ContextData, AIController->GetTargetActor());
	}
}
