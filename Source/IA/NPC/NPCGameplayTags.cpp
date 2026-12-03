// Fill out your copyright notice in the Description page of Project Settings.

#include "NPCGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_COMMENT(TAG_NPC_Perception_PlayerSeen, "NPC.Perception.PlayerSeen", "El jugador entró al cono de visión del NPC");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(TAG_NPC_Perception_PlayerLost, "NPC.Perception.PlayerLost", "El jugador salió del cono de visión del NPC");

UE_DEFINE_GAMEPLAY_TAG_COMMENT(TAG_NPC_Tactic_Flank, "NPC.Tactic.Flank", "La Cadena de Markov eligió Flanquear");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(TAG_NPC_Tactic_TakeCover, "NPC.Tactic.TakeCover", "La Cadena de Markov eligió Cobertura");
UE_DEFINE_GAMEPLAY_TAG_COMMENT(TAG_NPC_Tactic_Pressure, "NPC.Tactic.Pressure", "La Cadena de Markov eligió Presión");
