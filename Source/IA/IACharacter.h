// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "GameplayTagContainer.h"
#include "AbilitySystemInterface.h"
#include "GameplayCueInterface.h"
#include "InputCoreTypes.h"
#include "IACharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
class UInputMappingContext;
class UAIPerceptionStimuliSourceComponent;
class UAbilitySystemComponent;
class UBasicAttributeSet;
class UGameplayAbility;
class UGASHUDWidget;
struct FOnAttributeChangeData;
struct FInputActionValue;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 *  Owns its own AbilitySystemComponent + UBasicAttributeSet (Sesion 09)
 */
UCLASS(abstract)
class AIACharacter : public ACharacter, public IAbilitySystemInterface, public IGameplayCueInterface
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

	/** Makes the player perceivable by the NPC sight sense */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UAIPerceptionStimuliSourceComponent* StimuliSource;

	/** Ability System Component propio del personaje (replicado, modo Mixed) */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities", meta = (AllowPrivateAccess = "true"))
	UAbilitySystemComponent* AbilitySystemComponent;

	/** Atributos: Health, MaxHealth, Armor */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities", meta = (AllowPrivateAccess = "true"))
	UBasicAttributeSet* BasicAttributeSet;

protected:

	/** Habilidades que se otorgan al iniciar (asignar GA_Sprint aqui) */
	UPROPERTY(EditDefaultsOnly, Category="Abilities")
	TArray<TSubclassOf<UGameplayAbility>> DefaultAbilities;

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

	/** Sprint Input Action (IA_Sprint). Si esta vacio se crea uno en runtime mapeado a Shift izquierdo */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* SprintAction;

	/** Prueba de dano (F). Si esta vacio se crea en runtime */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* DamageTestAction;

	/** Prueba de escudo (G). Si esta vacio se crea en runtime */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* ShieldTestAction;

	/** Dano base que se manda por SetByCaller (Data.Damage) */
	UPROPERTY(EditDefaultsOnly, Category="Abilities|Test")
	float TestDamage = 40.f;

	/** Distancia del line trace de prueba */
	UPROPERTY(EditDefaultsOnly, Category="Abilities|Test")
	float TestTraceDistance = 3000.f;

	/** Segundos entre la muerte y el respawn */
	UPROPERTY(EditDefaultsOnly, Category="Abilities|Death")
	float RespawnDelay = 3.f;

	/** HUD responsivo (solo jugador local) */
	UPROPERTY(Transient)
	UGASHUDWidget* HUDWidget;

	/** Mapping context creado en runtime para las acciones de respaldo */
	UPROPERTY(Transient)
	UInputMappingContext* RuntimeMappingContext;

public:

	/** Constructor */
	AIACharacter();

	/** IAbilitySystemInterface */
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	/** IGameplayCueInterface: enruta los Cues al Cue nativo (GASCues) */
	virtual void HandleGameplayCue(AActor* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters) override;

	/** True despues de llegar a 0 de Health */
	UFUNCTION(BlueprintPure, Category="Abilities")
	bool IsDead() const { return bIsDead; }

protected:

	/** Quita el HUD al destruirse */
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	/** Registers the stimuli source for AI perception */
	virtual void BeginPlay() override;

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

	/** Activa GA_Sprint por tag (Ability.Action.Sprint), salvo que este aturdido */
	UFUNCTION(BlueprintCallable, Category="Abilities")
	void StartSprinting();

	/** Cancela GA_Sprint (Ability.Action.Sprint) */
	UFUNCTION(BlueprintCallable, Category="Abilities")
	void StopSprinting();

	/** Returns true if the ASC owns the given tag */
	UFUNCTION(BlueprintCallable, Category="Abilities")
	bool HasStateTag(FGameplayTag TagToCheck) const;

	/** (F) Line trace hacia adelante: aplica UGE_BaseDamage (Data.Damage = TestDamage) al ASC golpeado */
	UFUNCTION(BlueprintCallable, Category="Abilities|Test")
	void FireDamageTest();

	/** (G) Agrega/quita State.Buff.Shield al dummy apuntado (o a todos si no apunta a ninguno) */
	UFUNCTION(BlueprintCallable, Category="Abilities|Test")
	void ToggleDummyShield();

	/** Adds the State.Debuff.Stunned tag if bIsStunned is true, removes it otherwise */
	UFUNCTION(BlueprintCallable, Category="State")
	void ToggleStun(bool bIsStunned);

protected:

	/** Server: initializes the ASC actor info */
	virtual void PossessedBy(AController* NewController) override;

	/** Client: initializes the ASC actor info */
	virtual void OnRep_PlayerState() override;

	/** Inicializa el ASC con este personaje como Owner y Avatar */
	void InitAbilityActorInfo();

	/** Otorga DefaultAbilities (solo servidor) */
	void GiveDefaultAbilities();

	/** Devuelve Existing o crea una accion en runtime mapeada a Key */
	UInputAction* GetOrCreateRuntimeAction(UInputAction* Existing, FName ActionName, const FKey& Key);

	/** Line trace desde la vista del personaje. Devuelve true si golpea algo */
	bool TraceForward(FHitResult& OutHit) const;

	/** Crea el HUD si este personaje es del jugador local */
	void InitHUD();

	/** Escucha Health: al llegar a 0 llama a Die() */
	void OnHealthChanged(const FOnAttributeChangeData& Data);

	/** Muerte: tag State.Dead, cancela habilidades, Cue de muerte, ragdoll y programa el respawn */
	void Die();

	/** Destruye este personaje y le pide al GameMode un personaje nuevo */
	void Respawn();

private:

	//Tag Cache
	FGameplayTag SprintingTag;

	FGameplayTag StunnedTag; //new tag for the stunned debuff.

	FGameplayTag SprintAbilityTag;

	bool bAbilitiesGiven = false;

	bool bIsDead = false;

	bool bHealthBound = false;

	FGameplayTag DeadTag;

	FTimerHandle RespawnTimer;

public:

	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};
