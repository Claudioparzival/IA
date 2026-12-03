// Copyright Epic Games, Inc. All Rights Reserved.

#include "IACharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Perception/AIPerceptionStimuliSourceComponent.h"
#include "Perception/AISense_Sight.h"
#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "GameplayTagsManager.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "GameFramework/PlayerController.h"
#include "BasicAttributeSet.h"
#include "GE_BaseDamage.h"
#include "DamageDummy.h"
#include "AbilitySystemGlobals.h"
#include "NativeGameplayTags.h"
#include "DrawDebugHelpers.h"
#include "EngineUtils.h"
#include "Engine/Engine.h"
#include "GASCues.h"
#include "GASHUDWidget.h"
#include "GA_Sprint.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "IA.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_Char_Data_Damage, "Data.Damage");

AIACharacter::AIACharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Make the player visible to the NPC sight sense
	StimuliSource = CreateDefaultSubobject<UAIPerceptionStimuliSourceComponent>(TEXT("StimuliSource"));

	// Get the saved tag in DefaultGameplayTags.ini
	SprintingTag = UGameplayTagsManager::Get().RequestGameplayTag(FName("State.Movement.Sprinting"));
	StunnedTag = UGameplayTagsManager::Get().RequestGameplayTag(FName("State.Debuff.Stunned")); // the new tag to save from DefaultGameplayTags.ini
	SprintAbilityTag = UGameplayTagsManager::Get().RequestGameplayTag(FName("Ability.Action.Sprint"));
	DeadTag = UGameplayTagsManager::Get().RequestGameplayTag(FName("State.Dead"));

	// GA_Sprint por defecto (el Blueprint puede sobrescribir la lista)
	DefaultAbilities.Add(UGA_Sprint::StaticClass());

	// Ability System Component propio (replicado, modo Mixed) + AttributeSet
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	BasicAttributeSet = CreateDefaultSubobject<UBasicAttributeSet>(TEXT("BasicAttributeSet"));

	// Velocidad de caminar que GA_Sprint restaura al terminar
	GetCharacterMovement()->MaxWalkSpeed = 600.f;

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

void AIACharacter::BeginPlay()
{
	Super::BeginPlay();

	StimuliSource->RegisterForSense(UAISense_Sight::StaticClass());
	StimuliSource->RegisterWithPerceptionSystem();
}

void AIACharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AIACharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AIACharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AIACharacter::Look);

		// Sprinting (Shift izquierdo si no hay IA_Sprint asignado en el Blueprint)
		SprintAction = GetOrCreateRuntimeAction(SprintAction, TEXT("IA_Sprint_Runtime"), EKeys::LeftShift);
		EnhancedInputComponent->BindAction(SprintAction,ETriggerEvent::Started, this, &AIACharacter::StartSprinting);
		EnhancedInputComponent->BindAction(SprintAction, ETriggerEvent::Completed, this, &AIACharacter::StopSprinting);

		// Pruebas de la Sesion 09: F = dano, G = escudo del dummy
		DamageTestAction = GetOrCreateRuntimeAction(DamageTestAction, TEXT("IA_DamageTest_Runtime"), EKeys::F);
		ShieldTestAction = GetOrCreateRuntimeAction(ShieldTestAction, TEXT("IA_ShieldTest_Runtime"), EKeys::G);
		EnhancedInputComponent->BindAction(DamageTestAction, ETriggerEvent::Started, this, &AIACharacter::FireDamageTest);
		EnhancedInputComponent->BindAction(ShieldTestAction, ETriggerEvent::Started, this, &AIACharacter::ToggleDummyShield);
	}
	else
	{
		UE_LOG(LogIA, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AIACharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AIACharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AIACharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AIACharacter::DoLook(float Yaw, float Pitch)
{
	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AIACharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void AIACharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}

UAbilitySystemComponent* AIACharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AIACharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	// Servidor
	InitAbilityActorInfo();
	GiveDefaultAbilities();
	InitHUD();
}

void AIACharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	// Cliente
	InitAbilityActorInfo();
	InitHUD();
}

void AIACharacter::InitAbilityActorInfo()
{
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);

		if (!bHealthBound)
		{
			AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetHealthAttribute())
				.AddUObject(this, &AIACharacter::OnHealthChanged);
			bHealthBound = true;
		}
	}
}

void AIACharacter::HandleGameplayCue(AActor* Self, FGameplayTag GameplayCueTag, EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters)
{
	GASCues::Route(Self, GameplayCueTag, EventType, Parameters);
	IGameplayCueInterface::HandleGameplayCue(Self, GameplayCueTag, EventType, Parameters);
}

void AIACharacter::InitHUD()
{
	if (HUDWidget || !IsLocallyControlled())
	{
		return;
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		HUDWidget = CreateWidget<UGASHUDWidget>(PC, UGASHUDWidget::StaticClass());
		if (HUDWidget)
		{
			HUDWidget->AddToViewport();
			HUDWidget->BindToASC(AbilitySystemComponent);
		}
	}
}

void AIACharacter::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HUDWidget)
	{
		HUDWidget->RemoveFromParent();
		HUDWidget = nullptr;
	}
	GetWorldTimerManager().ClearTimer(RespawnTimer);

	Super::EndPlay(EndPlayReason);
}

void AIACharacter::OnHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue <= 0.f && !bIsDead)
	{
		Die();
	}
}

void AIACharacter::Die()
{
	bIsDead = true;

	if (AbilitySystemComponent)
	{
		// Estado de muerte + cancelar todo (GA_Sprint termina y regresa la velocidad)
		AbilitySystemComponent->AddLooseGameplayTag(DeadTag);
		AbilitySystemComponent->CancelAllAbilities();

		// GameplayCue de muerte
		FGameplayCueParameters CueParams;
		CueParams.Location = GetActorLocation();
		AbilitySystemComponent->ExecuteGameplayCue(FGameplayTag::RequestGameplayTag(FName("GameplayCue.Character.Death")), CueParams);
	}

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		DisableInput(PC);
	}

	// Ragdoll
	GetCharacterMovement()->DisableMovement();
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetMesh()->SetCollisionProfileName(TEXT("Ragdoll"));
	GetMesh()->SetSimulatePhysics(true);

	if (HUDWidget)
	{
		HUDWidget->ShowDeath(RespawnDelay);
	}

	UE_LOG(LogIA, Log, TEXT("%s murio. Respawn en %.1f s"), *GetName(), RespawnDelay);

	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &AIACharacter::Respawn, RespawnDelay, false);
	}
}

void AIACharacter::Respawn()
{
	AController* OldController = GetController();
	AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
	if (!OldController || !GameMode)
	{
		return;
	}

	// Personaje nuevo = ASC y atributos nuevos (Health 100)
	DetachFromControllerPendingDestroy();
	Destroy();
	GameMode->RestartPlayer(OldController);
}

void AIACharacter::GiveDefaultAbilities()
{
	if (!HasAuthority() || !AbilitySystemComponent || bAbilitiesGiven)
	{
		return;
	}

	for (const TSubclassOf<UGameplayAbility>& AbilityClass : DefaultAbilities)
	{
		if (AbilityClass)
		{
			AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
		}
	}

	bAbilitiesGiven = true;
}

UInputAction* AIACharacter::GetOrCreateRuntimeAction(UInputAction* Existing, FName ActionName, const FKey& Key)
{
	if (Existing)
	{
		return Existing;
	}

	APlayerController* PC = Cast<APlayerController>(GetController());
	UEnhancedInputLocalPlayerSubsystem* Subsystem = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (!Subsystem)
	{
		return nullptr;
	}

	if (!RuntimeMappingContext)
	{
		RuntimeMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Runtime"));
		Subsystem->AddMappingContext(RuntimeMappingContext, 1);
	}

	UInputAction* NewAction = NewObject<UInputAction>(this, ActionName);
	NewAction->ValueType = EInputActionValueType::Boolean;
	RuntimeMappingContext->MapKey(NewAction, Key);

	// Reconstruye los mappings para que la nueva tecla tome efecto
	Subsystem->RequestRebuildControlMappings();

	UE_LOG(LogIA, Log, TEXT("Accion de input creada en runtime: %s -> %s"), *ActionName.ToString(), *Key.ToString());
	return NewAction;
}

void AIACharacter::ToggleStun(bool bIsStunned)
{
	if (!AbilitySystemComponent)
	{
		return;
	}

	if (bIsStunned)
	{
		//Ask if the tag was already added
		if (!AbilitySystemComponent->HasMatchingGameplayTag(StunnedTag))
		{
			AbilitySystemComponent->AddLooseGameplayTag(StunnedTag);
		}
		// Un personaje aturdido no puede seguir corriendo
		StopSprinting();
	}
	else
	{
		AbilitySystemComponent->RemoveLooseGameplayTag(StunnedTag);
	}
}

void AIACharacter::StartSprinting()
{
	if (!AbilitySystemComponent)
	{
		return;
	}

	//Ask if the player is stunned.
	if (AbilitySystemComponent->HasMatchingGameplayTag(StunnedTag))
	{
		return;
	}

	AbilitySystemComponent->TryActivateAbilitiesByTag(FGameplayTagContainer(SprintAbilityTag));
}

void AIACharacter::StopSprinting()
{
	if (!AbilitySystemComponent)
	{
		return;
	}

	FGameplayTagContainer SprintTags(SprintAbilityTag);
	AbilitySystemComponent->CancelAbilities(&SprintTags);
}

bool AIACharacter::HasStateTag(FGameplayTag TagToCheck) const
{
	return AbilitySystemComponent && AbilitySystemComponent->HasMatchingGameplayTag(TagToCheck);
}

bool AIACharacter::TraceForward(FHitResult& OutHit) const
{
	// Vista del personaje: altura de ojos + rotacion del control (camara)
	FVector ViewLocation;
	FRotator ViewRotation;
	GetActorEyesViewPoint(ViewLocation, ViewRotation);

	const FVector Start = ViewLocation;
	const FVector End = Start + ViewRotation.Vector() * TestTraceDistance;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(GASDamageTest), false, this);
	const bool bHit = GetWorld()->LineTraceSingleByChannel(OutHit, Start, End, ECC_Visibility, Params);

	DrawDebugLine(GetWorld(), Start, bHit ? OutHit.ImpactPoint : End, bHit ? FColor::Red : FColor::White, false, 2.f, 0, 2.f);
	if (bHit)
	{
		DrawDebugSphere(GetWorld(), OutHit.ImpactPoint, 12.f, 12, FColor::Red, false, 2.f);
	}

	return bHit;
}

void AIACharacter::FireDamageTest()
{
	FHitResult Hit;
	if (!TraceForward(Hit) || !AbilitySystemComponent)
	{
		return;
	}

	UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Hit.GetActor());
	if (!TargetASC)
	{
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(-1, 2.f, FColor::White, FString::Printf(TEXT("F: %s no tiene ASC"), *GetNameSafe(Hit.GetActor())));
		}
		return;
	}

	FGameplayEffectContextHandle Context = AbilitySystemComponent->MakeEffectContext();
	Context.AddSourceObject(this);
	Context.AddHitResult(Hit);

	FGameplayEffectSpecHandle SpecHandle = AbilitySystemComponent->MakeOutgoingSpec(UGE_BaseDamage::StaticClass(), 1.f, Context);
	if (SpecHandle.IsValid())
	{
		SpecHandle.Data->SetSetByCallerMagnitude(TAG_Char_Data_Damage, TestDamage);
		AbilitySystemComponent->ApplyGameplayEffectSpecToTarget(*SpecHandle.Data.Get(), TargetASC);
	}
}

void AIACharacter::ToggleDummyShield()
{
	FHitResult Hit;
	if (TraceForward(Hit))
	{
		if (ADamageDummy* Dummy = Cast<ADamageDummy>(Hit.GetActor()))
		{
			Dummy->ToggleShield();
			return;
		}
	}

	// No apunta a ningun dummy: alterna el escudo de todos
	for (TActorIterator<ADamageDummy> It(GetWorld()); It; ++It)
	{
		It->ToggleShield();
	}
}
