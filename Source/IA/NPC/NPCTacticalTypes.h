// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "NPCTacticalTypes.generated.h"

/** Estados tácticos de la Cadena de Markov */
UENUM(BlueprintType)
enum class ETacticalState : uint8
{
	None		UMETA(DisplayName = "None"),
	Flank		UMETA(DisplayName = "Flank (Flanquear)"),
	TakeCover	UMETA(DisplayName = "Take Cover (Cobertura)"),
	Pressure	UMETA(DisplayName = "Pressure (Presion)")
};

/**
 *  Una fila de la matriz de transición de la Cadena de Markov:
 *  P(siguiente táctica | táctica actual). Se normaliza para que sume 1.
 */
USTRUCT(BlueprintType)
struct FNPCTacticProbabilities
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markov", meta = (ClampMin = 0, ClampMax = 1))
	float P_Flanquear = 0.34f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markov", meta = (ClampMin = 0, ClampMax = 1))
	float P_Cobertura = 0.33f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Markov", meta = (ClampMin = 0, ClampMax = 1))
	float P_Presion = 0.33f;

	FNPCTacticProbabilities() = default;
	FNPCTacticProbabilities(float InFlank, float InCover, float InPressure)
		: P_Flanquear(InFlank), P_Cobertura(InCover), P_Presion(InPressure) {}

	/** Devuelve la fila normalizada (suma = 1) */
	FNPCTacticProbabilities GetNormalized() const
	{
		const float Sum = P_Flanquear + P_Cobertura + P_Presion;
		if (Sum <= KINDA_SMALL_NUMBER)
		{
			return FNPCTacticProbabilities(1.0f / 3.0f, 1.0f / 3.0f, 1.0f / 3.0f);
		}
		return FNPCTacticProbabilities(P_Flanquear / Sum, P_Cobertura / Sum, P_Presion / Sum);
	}

	/**
	 *  Mutación por salud baja: eleva P(Cobertura) a por lo menos MinCover y reparte
	 *  el resto entre Flanquear y Presión manteniendo su proporción original.
	 */
	FNPCTacticProbabilities WithMinCover(float MinCover) const
	{
		FNPCTacticProbabilities Row = GetNormalized();
		if (Row.P_Cobertura >= MinCover)
		{
			return Row;
		}

		const float Remaining = 1.0f - MinCover;
		const float Others = Row.P_Flanquear + Row.P_Presion;
		Row.P_Cobertura = MinCover;
		Row.P_Flanquear = Others > KINDA_SMALL_NUMBER ? Row.P_Flanquear / Others * Remaining : Remaining * 0.5f;
		Row.P_Presion = Others > KINDA_SMALL_NUMBER ? Row.P_Presion / Others * Remaining : Remaining * 0.5f;
		return Row;
	}
};
