// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "EnvironmentQuery/EnvQueryContext.h"
#include "EQC_PlayerTarget.generated.h"

/**
 *  Contexto EQS: devuelve el objetivo percibido por el NPCAIController.
 *  (UEnvQueryContext_BlueprintBase es MinimalAPI y no se puede heredar en C++)
 */
UCLASS()
class IA_API UEQC_PlayerTarget : public UEnvQueryContext
{
	GENERATED_BODY()

public:
	virtual void ProvideContext(FEnvQueryInstance& QueryInstance, FEnvQueryContextData& ContextData) const override;
};
